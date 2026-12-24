/* Host-only CI stub for <resona/math.h> (not shipped in device packages). */
#ifndef RESONA_MATH_H
#define RESONA_MATH_H

#include <cmath>
#include <cstdint>

#define RESONA_PI 3.14159265358979f

static inline float resona_fabsf(float x) { return std::fabs(x); }
static inline float resona_sqrtf(float x) { return x > 0.0f ? std::sqrt(x) : 0.0f; }
static inline float resona_exp2f(float x) {
    if (x < -126.0f) return 0.0f;
    if (x > 126.0f) x = 126.0f;
    return std::exp2(x);
}
static inline float resona_log2f(float x) { return x > 0.0f ? std::log2(x) : -126.0f; }
static inline float resona_expf(float x) { return std::exp(x); }
static inline float resona_logf(float x) { return x > 0.0f ? std::log(x) : -87.3f; }
static inline float resona_powf(float a, float b) { return a > 0.0f ? std::pow(a, b) : 0.0f; }
static inline float resona_db_to_lin(float db) { return std::exp2(db * 0.166096405f); }
static inline float resona_lin_to_db(float lin) { return lin > 1.0e-10f ? 6.02059991f * std::log2(lin) : -200.0f; }
static inline float resona_sinf(float x) { return std::sin(x); }
static inline float resona_cosf(float x) { return std::cos(x); }
static inline float resona_tanhf(float x) { return std::tanh(x); }

#endif /* RESONA_MATH_H */
