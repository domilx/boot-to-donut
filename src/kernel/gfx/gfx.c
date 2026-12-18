#include "gfx.h"
#include <gfx/fmath.h>
#include <platform.h>
#include <stddef.h>

#define SUBPIXEL_BITS 4
#define SUBPIXEL (1 << SUBPIXEL_BITS)
#define ATTRIBUTES (1 + GFX_VARYINGS)

#define LANES 4

static uint32_t *g_Framebuffer;

_Static_assert(GFX_WIDTH % LANES == 0, "rows must be a whole number of SIMD groups");

static uint32_t g_ColorBuffer[GFX_WIDTH * GFX_HEIGHT] __attribute__((aligned(16)));
static float g_DepthBuffer[GFX_WIDTH * GFX_HEIGHT] __attribute__((aligned(16)));

static const i32x4 g_LaneIndex = {0, 1, 2, 3};
static const f32x4 g_LaneOffset = {0.0f, 1.0f, 2.0f, 3.0f};

bool Gfx_Initialize() {
    g_Framebuffer = Platform_SetVideoMode(GFX_WIDTH, GFX_HEIGHT);
    return g_Framebuffer != NULL;
}

void Gfx_Clear(const uint32_t *rowColors, GfxStripe stripe) {
    for (int y = 0; y < GFX_HEIGHT; y++) {
        if (!Gfx_StripeOwnsRow(stripe, y))
            continue;
        uint32_t *color = &g_ColorBuffer[y * GFX_WIDTH];
        float *depth = &g_DepthBuffer[y * GFX_WIDTH];
        for (int x = 0; x < GFX_WIDTH; x++) {
            color[x] = rowColors[y];
            depth[x] = 0.0f;
        }
    }
}

void Gfx_Present(GfxStripe stripe) {
    for (int y = 0; y < GFX_HEIGHT; y++) {
        if (!Gfx_StripeOwnsRow(stripe, y))
            continue;
        volatile uint32_t *dst = &g_Framebuffer[y * GFX_WIDTH];
        const uint32_t *src = &g_ColorBuffer[y * GFX_WIDTH];
        for (int x = 0; x < GFX_WIDTH; x++)
            dst[x] = src[x];
    }
}

static int Channel(float v) {
    int c = roundf_to_int(v * 255.0f);
    return c < 0 ? 0 : c > 255 ? 255 : c;
}

uint32_t Gfx_Rgb(float r, float g, float b) {
    return (uint32_t)Channel(r) << 16 | (uint32_t)Channel(g) << 8 | (uint32_t)Channel(b);
}

static int Min3(int a, int b, int c) { return a < b ? (a < c ? a : c) : (b < c ? b : c); }
static int Max3(int a, int b, int c) { return a > b ? (a > c ? a : c) : (b > c ? b : c); }

typedef struct {
    int value, stepX, stepY;
} Edge;

typedef struct {
    Edge edges[3];
    float origin[ATTRIBUTES], stepX[ATTRIBUTES], stepY[ATTRIBUTES];
    int minX, maxX, minY;
    GfxFragmentShader shader;
} TriangleSetup;

static Edge EdgeSetup(int ax, int ay, int bx, int by, int px, int py) {
    int dx = bx - ax, dy = by - ay;
    // only one triangle gets a pixel right on a shared edge
    bool topLeft = dy < 0 || (dy == 0 && dx > 0);
    Edge e = {
        .value = dx * (py - ay) - dy * (px - ax) - (topLeft ? 0 : 1),
        .stepX = -dy * SUBPIXEL,
        .stepY = dx * SUBPIXEL,
    };
    return e;
}

static void RasterizeRow(const TriangleSetup *t, int y) {
    int rows = y - t->minY;
    i32x4 w[3], wStep[3];
    for (int i = 0; i < 3; i++) {
        const Edge *e = &t->edges[i];
        w[i] = i32x4_splat(e->value + e->stepY * rows) + g_LaneIndex * e->stepX;
        wStep[i] = i32x4_splat(e->stepX * LANES);
    }

    float row[ATTRIBUTES];
    for (int k = 0; k < ATTRIBUTES; k++)
        row[k] = t->origin[k] + t->stepY[k] * rows;

    f32x4 dx = g_LaneOffset;
    int o = y * GFX_WIDTH + t->minX;
    for (int x = t->minX; x < t->maxX; x += LANES, o += LANES) {
        i32x4 covered = (w[0] | w[1] | w[2]) >= 0;
        if (i32x4_any(covered)) {
            f32x4 invz = row[0] + t->stepX[0] * dx;
            f32x4 *depth = (f32x4 *)&g_DepthBuffer[o];
            i32x4 visible = covered & (invz > *depth);
            if (i32x4_any(visible)) {
                *depth = f32x4_select(visible, invz, *depth);

                f32x4 z = f32x4_splat(1.0f) / invz;
                f32x4 varyings[GFX_VARYINGS];
                for (int k = 0; k < GFX_VARYINGS; k++)
                    varyings[k] = (row[k + 1] + t->stepX[k + 1] * dx) * z;

                i32x4 *color = (i32x4 *)&g_ColorBuffer[o];
                *color = i32x4_select(visible, t->shader(varyings), *color);
            }
        }
        for (int i = 0; i < 3; i++)
            w[i] += wStep[i];
        dx += (float)LANES;
    }
}

void Gfx_DrawTriangle(const GfxVertex *a, const GfxVertex *b, const GfxVertex *c,
                      GfxFragmentShader shader, GfxStripe stripe) {
    int x0 = roundf_to_int(a->x * SUBPIXEL), y0 = roundf_to_int(a->y * SUBPIXEL);
    int x1 = roundf_to_int(b->x * SUBPIXEL), y1 = roundf_to_int(b->y * SUBPIXEL);
    int x2 = roundf_to_int(c->x * SUBPIXEL), y2 = roundf_to_int(c->y * SUBPIXEL);

    int area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (area <= 0)
        return;

    int minX = (Min3(x0, x1, x2) >> SUBPIXEL_BITS) & ~(LANES - 1);
    int maxX = (Max3(x0, x1, x2) >> SUBPIXEL_BITS) + 1;
    int minY = Min3(y0, y1, y2) >> SUBPIXEL_BITS, maxY = (Max3(y0, y1, y2) >> SUBPIXEL_BITS) + 1;
    if (minX < 0)
        minX = 0;
    if (minY < 0)
        minY = 0;
    if (maxX > GFX_WIDTH)
        maxX = GFX_WIDTH;
    if (maxY > GFX_HEIGHT)
        maxY = GFX_HEIGHT;
    if (minX >= maxX || minY >= maxY)
        return;

    bool owned = false;
    for (int y = minY; y < maxY && !owned; y++)
        owned = Gfx_StripeOwnsRow(stripe, y);
    if (!owned)
        return;

    TriangleSetup t = {.minX = minX, .maxX = maxX, .minY = minY, .shader = shader};
    int px = minX * SUBPIXEL + SUBPIXEL / 2, py = minY * SUBPIXEL + SUBPIXEL / 2;
    t.edges[0] = EdgeSetup(x1, y1, x2, y2, px, py);
    t.edges[1] = EdgeSetup(x2, y2, x0, y0, px, py);
    t.edges[2] = EdgeSetup(x0, y0, x1, y1, px, py);

    float attr[3][ATTRIBUTES];
    const GfxVertex *v[3] = {a, b, c};
    for (int i = 0; i < 3; i++) {
        attr[i][0] = v[i]->invz;
        for (int k = 0; k < GFX_VARYINGS; k++)
            attr[i][k + 1] = v[i]->varyings[k] * v[i]->invz;
    }

    float fx0 = (float)x0 / SUBPIXEL, fy0 = (float)y0 / SUBPIXEL;
    float fx1 = (float)x1 / SUBPIXEL - fx0, fy1 = (float)y1 / SUBPIXEL - fy0;
    float fx2 = (float)x2 / SUBPIXEL - fx0, fy2 = (float)y2 / SUBPIXEL - fy0;
    float invArea = 1.0f / (fx1 * fy2 - fy1 * fx2);
    float startX = minX + 0.5f - fx0, startY = minY + 0.5f - fy0;

    for (int k = 0; k < ATTRIBUTES; k++) {
        float d1 = attr[1][k] - attr[0][k], d2 = attr[2][k] - attr[0][k];
        t.stepX[k] = (d1 * fy2 - d2 * fy1) * invArea;
        t.stepY[k] = (d2 * fx1 - d1 * fx2) * invArea;
        t.origin[k] = attr[0][k] + t.stepX[k] * startX + t.stepY[k] * startY;
    }

    for (int y = minY; y < maxY; y++)
        if (Gfx_StripeOwnsRow(stripe, y))
            RasterizeRow(&t, y);
}
