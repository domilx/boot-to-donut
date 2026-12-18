#pragma once

#define PI 3.14159265f
#define TAU 6.28318531f

#if defined(__x86_64__)
static inline int roundf_to_int(float x) {
    int i;
    __asm__("cvtss2si %1, %0" : "=r"(i) : "x"(x));
    return i;
}

static inline float sqrtf(float x) {
    float r;
    __asm__("sqrtss %1, %0" : "=x"(r) : "x"(x));
    return r;
}
#elif defined(__aarch64__)
static inline int roundf_to_int(float x) {
    int i;
    __asm__("fcvtns %w0, %s1" : "=r"(i) : "w"(x));
    return i;
}

static inline float sqrtf(float x) {
    float r;
    __asm__("fsqrt %s0, %s1" : "=w"(r) : "w"(x));
    return r;
}
#endif

static inline float sinf(float x) {
    x -= TAU * (float)roundf_to_int(x * (1.0f / TAU));
    if (x > PI / 2)
        x = PI - x;
    else if (x < -PI / 2)
        x = -PI - x;
    float x2 = x * x;
    return x * (1.0f + x2 * (-1.0f / 6 + x2 * (1.0f / 120 + x2 * (-1.0f / 5040 +
                                                                 x2 * (1.0f / 362880 +
                                                                       x2 * (-1.0f / 39916800))))));
}

static inline float cosf(float x) { return sinf(x + PI / 2); }
