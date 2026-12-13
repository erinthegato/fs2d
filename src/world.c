/* world.c - endless terrain made from noise, with continents, oceans, islands and airports.
 * Nothing is stored: every height and airport is worked out from the world seed when needed,
 * so the world never ends and is the same every time you fly over it. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "noise.h"

static uint32_t g_seed = 1234567u;

typedef struct { int64_t cell; int filled; Airport ap; } CacheSlot;
static CacheSlot g_cache[128];

void world_set_seed(uint32_t seed)
{
    g_seed = seed;
    memset(g_cache, 0, sizeof g_cache);
}

uint32_t world_seed(void) { return g_seed; }

static double continent_base(double x)
{
    return fbm(x / 260000.0, g_seed ^ 0x51u, 5) * 1.2 + 0.06;
}

double world_continent(double x)
{
    double c = continent_base(x);
    /* now and then a small island rises out of the open ocean */
    double n = vnoise(x / 9000.0, g_seed ^ 0x777u);
    double s = (n - 0.70) / 0.2;
    if (s < 0) s = 0;
    if (s > 1) s = 1;
    double w = 1.0 - smoothstep(-0.30, -0.04, c);
    return c + w * s * (0.10 - c);
}

static double height_raw(double x)
{
    double c = world_continent(x);
    if (c < 0) {
        double depth = 8 + 2600 * smoothstep(0, 0.25, -c);
        return -depth + 15 * vnoise(x / 700.0, g_seed ^ 9u) * smoothstep(0, 0.05, -c);
    }
    double coast = smoothstep(0, 0.06, c);
    double inland = smoothstep(0.03, 0.18, c);
    double hills = 25 + 230 * (0.5 + 0.5 * fbm(x / 3000.0, g_seed ^ 0x11u, 4));
    double plateau = 450 * smoothstep(-0.1, 0.7, vnoise(x / 32000.0, g_seed ^ 0x22u)) * inland;
    double mfac = smoothstep(0.05, 0.6, vnoise(x / 70000.0, g_seed ^ 0x33u)) * inland;
    double mount = 3300 * pow(ridge(x / 11000.0, g_seed ^ 0x44u, 4), 2.2) * mfac;
    double land = hills + plateau + mount;
    return -8 + coast * (land + 8);
}

int64_t world_cell(double x) { return (int64_t)floor(x / AIRPORT_CELL); }

static const char *SYL1[] = {"Kel", "Mar", "Ost", "Vel", "Bran", "Tor", "Ash", "Lun", "Cor", "Dra",
                             "Fen", "Hal", "Ira", "Jun", "Kas", "Lor", "Nor", "Pel", "Ros", "Sel",
                             "Tam", "Ul", "Vor", "Wyn", "Zan", "Bel", "Cal", "Dun", "Eld", "Gar",
                             "Mon", "Riv", "Sum", "Thal", "Bry", "Kin"};
static const char *SYL2[] = {"ford", "ton", "haven", "mere", "dale", "ridge", "port", "by", "wick",
                             "holm", "stead", "field", "crest", "moor", "vale", "burg", "lake",
                             "wood", "bay", "cliff"};

static void make_name(Airport *a)
{
    uint32_t h = hash2((uint32_t)a->cell, g_seed ^ 0xD4u);
    const char *s1 = SYL1[h % (sizeof SYL1 / sizeof SYL1[0])];
    const char *s2 = SYL2[(h >> 8) % (sizeof SYL2 / sizeof SYL2[0])];
    const char *kind = a->size == AP_STRIP ? (a->island ? "Isle Strip" : "Field")
                     : a->size == AP_REGIONAL ? "Regional" : "Intl";
    snprintf(a->name, sizeof a->name, "%s%s %s", s1, s2, kind);
    uint32_t c = hash32(h + 99u);
    a->code[0] = (char)('A' + (s1[0] - 'A') % 26);
    a->code[1] = (char)('A' + c % 26);
    a->code[2] = (char)('A' + (c >> 5) % 26);
    a->code[3] = (char)('A' + (c >> 10) % 26);
    a->code[4] = 0;
}

static int airport_compute(int64_t cell, Airport *a)
{
    memset(a, 0, sizeof *a);
    a->cell = cell;
    if (hashf(cell, g_seed ^ 0xA1u) > 0.75f) return 0;
    float r = hashf(cell, g_seed ^ 0xB2u);
    a->size = r < 0.45f ? AP_STRIP : r < 0.82f ? AP_REGIONAL : AP_INTERNATIONAL;
    a->len = a->size == AP_STRIP ? 700 : a->size == AP_REGIONAL ? 1800 : 3300;
    a->x = (cell + 0.5) * AIRPORT_CELL + (hashf(cell, g_seed ^ 0xC3u) - 0.5) * AIRPORT_CELL * 0.4;
    double L = a->x - a->len / 2 - 450, R = a->x + a->len / 2 + 150;
    double lo = 1e9, hi = -1e9, sum = 0;
    int n = 9;
    for (int i = 0; i < n; i++) {
        double sx = L - 200 + (R - L + 400) * i / (n - 1);
        if (world_continent(sx) <= 0.004) return 0;
        double h = height_raw(sx);
        if (h < 3) return 0;
        if (h < lo) lo = h;
        if (h > hi) hi = h;
        sum += h;
    }
    if (hi - lo > 900) return 0;
    a->elev = floor(sum / n);
    if (a->elev > 2600) return 0;
    if (a->elev < 4) a->elev = 4;
    a->island = continent_base(a->x) < 0;
    if (a->island && a->size == AP_INTERNATIONAL) a->size = AP_REGIONAL, a->len = 1800;
    make_name(a);
    a->valid = 1;
    return 1;
}

int airport_in_cell(int64_t cell, Airport *out)
{
    CacheSlot *s = &g_cache[(uint32_t)cell & 127u];
    if (!s->filled || s->cell != cell) {
        s->cell = cell;
        s->filled = 1;
        airport_compute(cell, &s->ap);
    }
    *out = s->ap;
    return out->valid;
}

double airport_runway_left(const Airport *a) { return a->x - a->len / 2; }
double airport_runway_right(const Airport *a) { return a->x + a->len / 2; }
double airport_zone_left(const Airport *a) { return a->x - a->len / 2 - 450; }
double airport_zone_right(const Airport *a) { return a->x + a->len / 2 + 150; }
double airport_hangar_x(const Airport *a) { return airport_runway_left(a) - 235; }
double airport_terminal_x(const Airport *a) { return airport_runway_left(a) - 165; }
double airport_fuel_x(const Airport *a) { return airport_runway_left(a) - 110; }
double airport_parking_x(const Airport *a) { return airport_runway_left(a) - 60; }

const char *airport_size_name(int size)
{
    return size == AP_STRIP ? "Grass strip" : size == AP_REGIONAL ? "Regional" : "International";
}

double world_height(double x)
{
    double raw = height_raw(x);
    int64_t k = world_cell(x);
    for (int64_t kk = k - 1; kk <= k + 1; kk++) {
        Airport a;
        if (!airport_in_cell(kk, &a)) continue;
        double L = airport_zone_left(&a), R = airport_zone_right(&a);
        if (x >= L && x <= R) return a.elev;
        double d = x < L ? L - x : x - R;
        if (d < 9000) {
            /* blend into the land around, but keep hills under a gentle slope so planes can climb out */
            double t = smoothstep(0, 2500, d);
            double h = a.elev + (raw - a.elev) * t;
            double cap = 10 + d * 0.04;
            if (h > a.elev + cap) h = a.elev + cap;
            if (h < a.elev - cap && raw > 0) h = a.elev - cap;
            if (raw <= 0 && h > raw && d > 2500) h = raw;
            return h;
        }
    }
    return raw;
}

double world_surface(double x)
{
    double h = world_height(x);
    return h > 0 ? h : 0;
}

int world_is_water(double x) { return world_height(x) < 0; }

int airport_at(double x, Airport *out)
{
    int64_t k = world_cell(x);
    for (int64_t kk = k - 1; kk <= k + 1; kk++) {
        Airport a;
        if (!airport_in_cell(kk, &a)) continue;
        if (x >= airport_zone_left(&a) - 50 && x <= airport_zone_right(&a) + 50) {
            *out = a;
            return 1;
        }
    }
    return 0;
}

int airport_next(double x, int dir, int max_cells, Airport *out)
{
    int64_t k = world_cell(x);
    for (int i = 0; i <= max_cells; i++) {
        Airport a;
        if (!airport_in_cell(k + (int64_t)i * dir, &a)) continue;
        if ((a.x - x) * dir > 50) {
            *out = a;
            return 1;
        }
    }
    return 0;
}

int airport_nearest(double x, int max_cells, Airport *out)
{
    Airport a, b;
    int ha = airport_at(x, &a);
    if (ha) { *out = a; return 1; }
    ha = airport_next(x, 1, max_cells, &a);
    int hb = airport_next(x, -1, max_cells, &b);
    if (ha && hb) { *out = fabs(a.x - x) < fabs(b.x - x) ? a : b; return 1; }
    if (ha) { *out = a; return 1; }
    if (hb) { *out = b; return 1; }
    return 0;
}

int world_start_airport(Airport *out)
{
    for (int i = 0; i < 400; i++) {
        int64_t k = (i & 1) ? -(int64_t)(i / 2) - 1 : (int64_t)(i / 2);
        Airport a;
        if (airport_in_cell(k, &a) && a.size != AP_INTERNATIONAL && !a.island) {
            *out = a;
            return 1;
        }
    }
    return airport_nearest(0, 400, out);
}
