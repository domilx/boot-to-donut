#include "donut.h"
#include <stdint.h>
#include <stdbool.h>
#include <gfx/fmath.h>
#include <gfx/gfx.h>
#include <platform.h>
#include <console/stdio.h>
#include <sync.h>

#define RING_SEGMENTS 144
#define TUBE_SEGMENTS 48
#define DETAIL 16
#define RING_DETAIL (RING_SEGMENTS * DETAIL)
#define TUBE_DETAIL (TUBE_SEGMENTS * DETAIL)
#define SPRINKLE_CELL 24

#define R1 1.0f
#define R2 2.0f
#define K2 10.0f
#define K1 (GFX_HEIGHT * K2 * 3.0f / (8.0f * (R1 + R2)))

#define SPIN_A_PER_SECOND 1.8f
#define SPIN_B_PER_SECOND 0.9f
#define FRAME_RATE_LIMIT 60
#define WAKE_LEAD_US 3000

enum { VARYING_NX, VARYING_NY, VARYING_NZ, VARYING_U, VARYING_V };

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    float r, g, b, gloss;
} Material;

static const Vec3 g_Light = {-0.577f, 0.577f, -0.577f};
static const Vec3 g_Half = {-0.312f, 0.312f, -0.897f};

static const Material g_Dough = {0.82f, 0.56f, 0.30f, 0.2f};
static const Material g_Frosting = {0.96f, 0.42f, 0.68f, 0.75f};
static const Material g_Sprinkles[] = {
    {1.00f, 1.00f, 1.00f, 0.75f}, {1.00f, 0.86f, 0.20f, 0.75f}, {0.30f, 0.80f, 1.00f, 0.75f},
    {0.40f, 0.90f, 0.40f, 0.75f}, {0.65f, 0.35f, 0.95f, 0.75f},
};

static float g_RingCos[RING_SEGMENTS + 1], g_RingSin[RING_SEGMENTS + 1];
static float g_TubeCos[TUBE_SEGMENTS + 1], g_TubeSin[TUBE_SEGMENTS + 1];
static float g_FrostingEdge[RING_DETAIL + 1];
static float g_TubeHeight[TUBE_DETAIL + 1];
static uint32_t g_Sky[GFX_HEIGHT];
static GfxVertex g_Mesh[(RING_SEGMENTS + 1) * (TUBE_SEGMENTS + 1)];

static uint32_t Hash(uint32_t a, uint32_t b) {
    uint32_t h = a * 73856093u ^ b * 19349663u;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    return h ^ (h >> 15);
}

static void BuildTables() {
    for (int i = 0; i <= RING_SEGMENTS; i++) {
        float phi = TAU * i / RING_SEGMENTS;
        g_RingCos[i] = cosf(phi);
        g_RingSin[i] = sinf(phi);
    }
    for (int j = 0; j <= TUBE_SEGMENTS; j++) {
        float theta = TAU * j / TUBE_SEGMENTS;
        g_TubeCos[j] = cosf(theta);
        g_TubeSin[j] = sinf(theta);
    }
    // the frosting needs a wobbly edge or it looks painted on
    for (int k = 0; k <= RING_DETAIL; k++) {
        float phi = TAU * k / RING_DETAIL;
        g_FrostingEdge[k] = -0.25f + 0.12f * sinf(7.0f * phi) + 0.05f * sinf(19.0f * phi);
    }
    for (int k = 0; k <= TUBE_DETAIL; k++)
        g_TubeHeight[k] = sinf(TAU * k / TUBE_DETAIL);
    for (int y = 0; y < GFX_HEIGHT; y++) {
        float t = (float)y / GFX_HEIGHT;
        g_Sky[y] = Gfx_Rgb(0.06f + 0.14f * t, 0.05f + 0.06f * t, 0.14f + 0.12f * t);
    }
}

static const Material *Surface(int u, int v) {
    u = u < 0 ? 0 : u > RING_DETAIL ? RING_DETAIL : u;
    v = v < 0 ? 0 : v > TUBE_DETAIL ? TUBE_DETAIL : v;

    float height = g_TubeHeight[v], edge = g_FrostingEdge[u];
    if (height < edge)
        return &g_Dough;
    if (height > edge + 0.2f) {
        uint32_t h = Hash(u / SPRINKLE_CELL, v / SPRINKLE_CELL);
        if ((h & 3) == 0) {
            int du = u % SPRINKLE_CELL - (int)((h >> 9) & 7);
            int dv = v % SPRINKLE_CELL - (int)((h >> 12) & 7);
            bool across = h & 0x100;
            int lu = across ? 16 : 5, lv = across ? 5 : 16;
            if (du >= 0 && du < lu && dv >= 0 && dv < lv)
                return &g_Sprinkles[(h >> 4) % (sizeof(g_Sprinkles) / sizeof(g_Sprinkles[0]))];
        }
    }
    return &g_Frosting;
}

static f32x4 Dot4(f32x4 x, f32x4 y, f32x4 z, Vec3 v) { return x * v.x + y * v.y + z * v.z; }

static i32x4 PackRgb(f32x4 r, f32x4 g, f32x4 b) {
    const f32x4 scale = f32x4_splat(255.0f), half = f32x4_splat(0.5f);
    i32x4 ri = f32x4_to_i32x4(f32x4_clamp01(r) * scale + half);
    i32x4 gi = f32x4_to_i32x4(f32x4_clamp01(g) * scale + half);
    i32x4 bi = f32x4_to_i32x4(f32x4_clamp01(b) * scale + half);
    return ri << 16 | gi << 8 | bi;
}

static i32x4 ShadeDonut(const f32x4 *varyings) {
    f32x4 nx = varyings[VARYING_NX], ny = varyings[VARYING_NY], nz = varyings[VARYING_NZ];
    f32x4 invLength = f32x4_splat(1.0f) / f32x4_sqrt(nx * nx + ny * ny + nz * nz);
    nx *= invLength;
    ny *= invLength;
    nz *= invLength;

    i32x4 u = f32x4_to_i32x4(varyings[VARYING_U]), v = f32x4_to_i32x4(varyings[VARYING_V]);
    f32x4 baseR, baseG, baseB, gloss;
    for (int lane = 0; lane < 4; lane++) {
        const Material *m = Surface(u[lane], v[lane]);
        baseR[lane] = m->r;
        baseG[lane] = m->g;
        baseB[lane] = m->b;
        gloss[lane] = m->gloss;
    }

    f32x4 diffuse = f32x4_clamp01(Dot4(nx, ny, nz, g_Light));
    f32x4 spec = f32x4_clamp01(Dot4(nx, ny, nz, g_Half));
    spec *= spec;
    spec *= spec;
    spec *= spec;
    spec *= spec;
    spec *= spec;
    spec *= gloss;
    f32x4 rim = f32x4_clamp01(nz + 1.0f);
    f32x4 shade = 0.18f + 0.82f * diffuse + 0.1f * rim * rim * rim;

    return PackRgb(baseR * shade + spec, baseG * shade + spec, baseB * shade + spec);
}

static void TransformMesh(float a, float b) {
    float cA = cosf(a), sA = sinf(a), cB = cosf(b), sB = sinf(b);
    Vec3 m0 = {cB, sB, 0.0f};
    Vec3 m1 = {-sB * cA, cB * cA, sA};
    Vec3 m2 = {sB * sA, -cB * sA, cA};

    GfxVertex *out = g_Mesh;
    for (int i = 0; i <= RING_SEGMENTS; i++) {
        float rc = g_RingCos[i], rs = g_RingSin[i];
        Vec3 u = {rc * m0.x - rs * m2.x, rc * m0.y - rs * m2.y, rc * m0.z - rs * m2.z};

        for (int j = 0; j <= TUBE_SEGMENTS; j++, out++) {
            float ct = g_TubeCos[j], st = g_TubeSin[j];
            float rho = R2 + R1 * ct;
            Vec3 p = {rho * u.x + R1 * st * m1.x, rho * u.y + R1 * st * m1.y,
                      rho * u.z + R1 * st * m1.z + K2};

            out->invz = 1.0f / p.z;
            out->x = GFX_WIDTH / 2 + K1 * p.x * out->invz;
            out->y = GFX_HEIGHT / 2 - K1 * p.y * out->invz;
            out->varyings[VARYING_NX] = ct * u.x + st * m1.x;
            out->varyings[VARYING_NY] = ct * u.y + st * m1.y;
            out->varyings[VARYING_NZ] = ct * u.z + st * m1.z;
            out->varyings[VARYING_U] = (float)(i * DETAIL);
            out->varyings[VARYING_V] = (float)(j * DETAIL);
        }
    }
}

static void DrawMesh(GfxStripe stripe) {
    for (int i = 0; i < RING_SEGMENTS; i++) {
        for (int j = 0; j < TUBE_SEGMENTS; j++) {
            const GfxVertex *v00 = &g_Mesh[i * (TUBE_SEGMENTS + 1) + j];
            const GfxVertex *v01 = v00 + 1;
            const GfxVertex *v10 = v00 + (TUBE_SEGMENTS + 1);
            const GfxVertex *v11 = v10 + 1;
            Gfx_DrawTriangle(v00, v10, v11, ShadeDonut, stripe);
            Gfx_DrawTriangle(v00, v11, v01, ShadeDonut, stripe);
        }
    }
}

static Barrier g_FrameBarrier;
static int g_Started;
static uint64_t g_StartTicks;
static uint64_t g_FrameStart;
static uint64_t g_FrameNumber;
static uint64_t g_WakeNumber;

static void ReportFrameRate(uint64_t now, uint64_t renderTicks) {
    static uint64_t windowStart, windowRenderTicks;
    static uint64_t frames;

    frames++;
    windowRenderTicks += renderTicks;
    uint64_t elapsed = now - windowStart;
    uint64_t ticksPerSecond = Platform_TicksPerSecond();
    if (elapsed >= ticksPerSecond) {
        debugf("fps: %lu  render: %lu us/frame\n", frames * ticksPerSecond / elapsed,
               windowRenderTicks * 1000000 / ticksPerSecond / frames);
        windowStart = now;
        windowRenderTicks = 0;
        frames = 0;
    }
}

static void RenderLoop(int cpu) {
    while (!__atomic_load_n(&g_Started, __ATOMIC_ACQUIRE))
        Platform_WaitForEvent();

    GfxStripe stripe = {cpu, g_FrameBarrier.total};
    uint64_t frameTicks = FRAME_RATE_LIMIT ? Platform_TicksPerSecond() / FRAME_RATE_LIMIT : 0;
    uint64_t wakeLead = Platform_TicksPerSecond() * WAKE_LEAD_US / 1000000;
    uint64_t frame = 0, deadline = Platform_Ticks();
    for (;;) {
        if (cpu == 0) {
            g_FrameStart = Platform_Ticks();
            float seconds = (float)(g_FrameStart - g_StartTicks) / (float)Platform_TicksPerSecond();
            TransformMesh(seconds * SPIN_A_PER_SECOND, seconds * SPIN_B_PER_SECOND);
            __atomic_store_n(&g_FrameNumber, ++frame, __ATOMIC_RELEASE);
            Platform_SignalEvent();
        } else {
            while (frameTicks && __atomic_load_n(&g_WakeNumber, __ATOMIC_ACQUIRE) == frame)
                Platform_IdleUntilWoken();
            while (__atomic_load_n(&g_FrameNumber, __ATOMIC_ACQUIRE) == frame)
                Platform_WaitForEvent();
            frame++;
        }

        Gfx_Clear(g_Sky, stripe);
        DrawMesh(stripe);
        Gfx_Present(stripe);
        Barrier_Wait(&g_FrameBarrier);

        if (cpu == 0) {
            ReportFrameRate(Platform_Ticks(), Platform_Ticks() - g_FrameStart);
            if (frameTicks) {
                deadline += frameTicks;
                if (deadline + frameTicks < Platform_Ticks())
                    deadline = Platform_Ticks();
                // wake the other cores a bit early so qemu has time to schedule them
                Platform_SleepUntil(deadline - wakeLead);
                __atomic_store_n(&g_WakeNumber, frame + 1, __ATOMIC_RELEASE);
                Platform_WakeOtherCpus();
                Platform_SleepUntil(deadline);
            }
        }
    }
}

void Donut_Run() {
    if (!Gfx_Initialize())
        return;

    BuildTables();

    g_FrameBarrier.total = Platform_StartCpus(RenderLoop);
    debugf("render cpus: %d\n", g_FrameBarrier.total);
    g_StartTicks = Platform_Ticks();
    g_WakeNumber = 1;
    __atomic_store_n(&g_Started, 1, __ATOMIC_RELEASE);
    Platform_SignalEvent();
    RenderLoop(0);
}
