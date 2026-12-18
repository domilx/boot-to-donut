#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "simd.h"

#if defined(__aarch64__)
#define GFX_WIDTH 1280
#define GFX_HEIGHT 720
#else
#define GFX_WIDTH 800
#define GFX_HEIGHT 600
#endif
#define GFX_VARYINGS 5
#define GFX_STRIPE_ROWS 8

typedef struct {
    int index, count;
} GfxStripe;

static inline bool Gfx_StripeOwnsRow(GfxStripe stripe, int y) {
    return (y / GFX_STRIPE_ROWS) % stripe.count == stripe.index;
}

typedef struct {
    float x, y;
    float invz;
    float varyings[GFX_VARYINGS];
} GfxVertex;

typedef i32x4 (*GfxFragmentShader)(const f32x4 *varyings);

bool Gfx_Initialize();
void Gfx_Clear(const uint32_t *rowColors, GfxStripe stripe);
void Gfx_DrawTriangle(const GfxVertex *a, const GfxVertex *b, const GfxVertex *c,
                      GfxFragmentShader shader, GfxStripe stripe);
void Gfx_Present(GfxStripe stripe);

uint32_t Gfx_Rgb(float r, float g, float b);
