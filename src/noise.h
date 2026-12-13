/* noise.h - repeatable "random" numbers so the endless world looks the same every visit */
#ifndef NOISE_H
#define NOISE_H

#include <math.h>
#include <stdint.h>

static inline uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static inline uint32_t hash2(uint32_t a, uint32_t b) { return hash32(a ^ hash32(b + 0x9e3779b9U)); }

/* 0..1 from a 64-bit cell number, a seed and a "salt" */
static inline float hashf(int64_t cell, uint32_t salt)
{
    uint32_t h = hash2((uint32_t)cell ^ hash32((uint32_t)(cell >> 32) + 77u), salt);
    return (h >> 8) * (1.0f / 16777216.0f);
}

static inline double smooth01(double t) { return t * t * (3 - 2 * t); }

static inline double smoothstep(double e0, double e1, double x)
{
    double t = (x - e0) / (e1 - e0);
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return t * t * (3 - 2 * t);
}

/* smooth value noise, about -1..1 */
static inline double vnoise(double x, uint32_t seed)
{
    double fl = floor(x);
    int64_t i = (int64_t)fl;
    double f = x - fl;
    double a = hashf(i, seed) * 2.0 - 1.0;
    double b = hashf(i + 1, seed) * 2.0 - 1.0;
    return a + (b - a) * smooth01(f);
}

/* several layers of noise added together: big shapes plus small detail */
static inline double fbm(double x, uint32_t seed, int octaves)
{
    double sum = 0, amp = 0.5, norm = 0;
    for (int o = 0; o < octaves; o++) {
        sum += vnoise(x, seed + (uint32_t)o * 1013u) * amp;
        norm += amp;
        x = x * 2.03 + 17.17;
        amp *= 0.5;
    }
    return sum / norm;
}

/* sharp mountain ridges, 0..1 */
static inline double ridge(double x, uint32_t seed, int octaves)
{
    double sum = 0, amp = 0.5, norm = 0;
    for (int o = 0; o < octaves; o++) {
        double n = 1.0 - fabs(vnoise(x, seed + (uint32_t)o * 7919u));
        sum += n * n * amp;
        norm += amp;
        x = x * 2.11 + 3.3;
        amp *= 0.5;
    }
    return sum / norm;
}

#endif
