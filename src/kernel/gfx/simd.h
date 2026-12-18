#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef float f32x4 __attribute__((vector_size(16)));
typedef int32_t i32x4 __attribute__((vector_size(16)));

static inline f32x4 f32x4_splat(float v) { return (f32x4){v, v, v, v}; }
static inline i32x4 i32x4_splat(int32_t v) { return (i32x4){v, v, v, v}; }

static inline f32x4 f32x4_select(i32x4 mask, f32x4 a, f32x4 b) {
    return (f32x4)((mask & (i32x4)a) | (~mask & (i32x4)b));
}

static inline i32x4 i32x4_select(i32x4 mask, i32x4 a, i32x4 b) { return (mask & a) | (~mask & b); }

static inline f32x4 f32x4_min(f32x4 a, f32x4 b) { return f32x4_select(a < b, a, b); }
static inline f32x4 f32x4_max(f32x4 a, f32x4 b) { return f32x4_select(a > b, a, b); }

static inline f32x4 f32x4_clamp01(f32x4 v) {
    return f32x4_min(f32x4_max(v, f32x4_splat(0.0f)), f32x4_splat(1.0f));
}

static inline i32x4 f32x4_to_i32x4(f32x4 v) { return __builtin_convertvector(v, i32x4); }

#if defined(__SSE__)
static inline f32x4 f32x4_sqrt(f32x4 v) { return __builtin_ia32_sqrtps(v); }
static inline bool i32x4_any(i32x4 mask) { return __builtin_ia32_movmskps((f32x4)mask) != 0; }
#elif defined(__ARM_NEON)
#include <arm_neon.h>
static inline f32x4 f32x4_sqrt(f32x4 v) { return (f32x4)vsqrtq_f32((float32x4_t)v); }
static inline bool i32x4_any(i32x4 mask) { return vmaxvq_u32((uint32x4_t)mask) != 0; }
#endif
