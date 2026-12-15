/* world.c - endless terrain made from noise, with continents, oceans, islands and airports.
 * Nothing is stored: every height and airport is worked out from the world seed when needed,
 * so the world never ends and is the same every time you fly over it. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "noise.h"

#define PI 3.14159265358979323846

static uint32_t g_seed = 1234567u;

typedef struct { int64_t cell; int filled; Airport ap; } CacheSlot;
static CacheSlot g_cache[512];

void world_set_seed(uint32_t seed)
{
    g_seed = seed;
    memset(g_cache, 0, sizeof g_cache);
}

uint32_t world_seed(void) { return g_seed; }

static double continent_base(double x, double z)
{
    return fbm2(x / 260000.0, z / 260000.0, g_seed ^ 0x51u, 5) * 1.25 - 0.02;
}

double world_continent(double x, double z)
{
    double c = continent_base(x, z);
    /* now and then a small island rises out of the open ocean */
    double w = 1.0 - smoothstep(-0.30, -0.04, c);
    if (w <= 0) return c;
    double n = vnoise2(x / 9000.0, z / 9000.0, g_seed ^ 0x777u);
    double s = (n - 0.55) / 0.25;
    if (s < 0) s = 0;
    if (s > 1) s = 1;
    return c + w * s * (0.10 - c);
}

static double height_raw(double x, double z)
{
    double c = world_continent(x, z);
    if (c < 0) {
        double depth = 8 + 2600 * smoothstep(0, 0.25, -c);
        return -depth;
    }
    double coast = smoothstep(0, 0.06, c);
    double inland = smoothstep(0.03, 0.18, c);
    double hills = 25 + 230 * (0.5 + 0.5 * fbm2(x / 3000.0, z / 3000.0, g_seed ^ 0x11u, 4));
    double plateau = 450 * smoothstep(-0.1, 0.7, vnoise2(x / 32000.0, z / 32000.0, g_seed ^ 0x22u)) * inland;
    double mfac = smoothstep(0.05, 0.6, vnoise2(x / 70000.0, z / 70000.0, g_seed ^ 0x33u)) * inland;
    double mount = 0;
    if (mfac > 0.001) mount = 3300 * pow(ridge2(x / 11000.0, z / 11000.0, g_seed ^ 0x44u, 4), 2.2) * mfac;
    double land = hills + plateau + mount;
    return -8 + coast * (land + 8);
}

int64_t world_cell_id(int32_t cx, int32_t cz) { return ((int64_t)cx << 32) | (uint32_t)cz; }

void world_cell_of(double x, double z, int32_t *cx, int32_t *cz)
{
    *cx = (int32_t)floor(x / AIRPORT_CELL);
    *cz = (int32_t)floor(z / AIRPORT_CELL);
}

static const char *SYL1[] = {"Kel", "Mar", "Ost", "Vel", "Bran", "Tor", "Ash", "Lun", "Cor", "Dra",
                             "Fen", "Hal", "Ira", "Jun", "Kas", "Lor", "Nor", "Pel", "Ros", "Sel",
                             "Tam", "Ul", "Vor", "Wyn", "Zan", "Bel", "Cal", "Dun", "Eld", "Gar",
                             "Mon", "Riv", "Sum", "Thal", "Bry", "Kin"};
static const char *SYL2[] = {"ford", "ton", "haven", "mere", "dale", "ridge", "port", "by", "wick",
                             "holm", "stead", "field", "crest", "moor", "vale", "burg", "lake",
                             "wood", "bay", "cliff"};

static float cellf(int32_t cx, int32_t cz, uint32_t salt) { return hash2i(cx, cz, g_seed ^ salt); }

static void make_name(Airport *a)
{
    uint32_t h = hash2((uint32_t)a->cx * 73856093u ^ (uint32_t)a->cz * 19349663u, g_seed ^ 0xD4u);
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

void airport_axes(const Airport *a, double *ax, double *az, double *cx, double *cz)
{
    double s = sin(a->hdg), c = cos(a->hdg);
    *ax = s; *az = c;          /* along the runway */
    *cx = c; *cz = -s;         /* across, to the right */
}

void airport_point(const Airport *a, double along, double across, double *x, double *z)
{
    double ax, az, cx, cz;
    airport_axes(a, &ax, &az, &cx, &cz);
    *x = a->x + ax * along + cx * across;
    *z = a->z + az * along + cz * across;
}

void airport_local(const Airport *a, double x, double z, double *along, double *across)
{
    double ax, az, cx, cz;
    airport_axes(a, &ax, &az, &cx, &cz);
    double dx = x - a->x, dz = z - a->z;
    *along = dx * ax + dz * az;
    *across = dx * cx + dz * cz;
}

double airport_apron_far(const Airport *a) { return a->size == AP_STRIP ? 150 : a->size == AP_REGIONAL ? 230 : 300; }
double airport_apron_len(const Airport *a) { return a->size == AP_STRIP ? 260 : a->size == AP_REGIONAL ? 480 : 640; }

AirportSpot airport_spot_fuel(const Airport *a)
{
    AirportSpot s = {-a->len / 2 + 70, a->width / 2 + 26};
    return s;
}
AirportSpot airport_spot_terminal(const Airport *a)
{
    AirportSpot s = {-a->len / 2 + (a->size == AP_STRIP ? 140 : 230), airport_apron_far(a) - (a->size == AP_STRIP ? 35 : 55)};
    return s;
}
AirportSpot airport_spot_hangar(const Airport *a)
{
    AirportSpot s = {-a->len / 2 + airport_apron_len(a) - (a->size == AP_STRIP ? 50 : 80), airport_apron_far(a) - 45};
    return s;
}
AirportSpot airport_spot_tower(const Airport *a)
{
    AirportSpot s = {-a->len / 2 + 30, airport_apron_far(a) - 20};
    return s;
}

/* the flat area: runway with some room at each end, and the apron on the right */
static double zone_dist(const Airport *a, double x, double z)
{
    double al, ac;
    airport_local(a, x, z, &al, &ac);
    double a0 = -a->len / 2 - 260, a1 = a->len / 2 + 260;
    double c0 = -a->width / 2 - 70, c1 = airport_apron_far(a) + 40;
    double da = al < a0 ? a0 - al : al > a1 ? al - a1 : 0;
    double dc = ac < c0 ? c0 - ac : ac > c1 ? ac - c1 : 0;
    return sqrt(da * da + dc * dc);
}

static int airport_compute(int32_t cx, int32_t cz, Airport *a)
{
    memset(a, 0, sizeof *a);
    a->cx = cx; a->cz = cz;
    a->cell = world_cell_id(cx, cz);
    if (cellf(cx, cz, 0xA1u) > 0.80f) return 0;
    float r = cellf(cx, cz, 0xB2u);
    a->size = r < 0.45f ? AP_STRIP : r < 0.82f ? AP_REGIONAL : AP_INTERNATIONAL;
    a->len = a->size == AP_STRIP ? 700 : a->size == AP_REGIONAL ? 1800 : 3300;
    a->width = a->size == AP_STRIP ? 18 : a->size == AP_REGIONAL ? 30 : 45;
    a->x = (cx + 0.5) * AIRPORT_CELL + (cellf(cx, cz, 0xC3u) - 0.5) * AIRPORT_CELL * 0.5;
    a->z = (cz + 0.5) * AIRPORT_CELL + (cellf(cx, cz, 0xC4u) - 0.5) * AIRPORT_CELL * 0.5;
    a->hdg = (float)(floor(cellf(cx, cz, 0xC5u) * 18.0) * (PI / 18.0));   /* 10 degree steps */
    double lo = 1e9, hi = -1e9, sum = 0;
    int n = 0;
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 3; j++) {
            double al = -a->len / 2 - 200 + (a->len + 400) * i / 4.0;
            double ac = -60 + (airport_apron_far(a) + 100) * j / 2.0;
            double x, z;
            airport_point(a, al, ac, &x, &z);
            if (world_continent(x, z) <= 0.004) return 0;
            double h = height_raw(x, z);
            if (h < 3) return 0;
            if (h < lo) lo = h;
            if (h > hi) hi = h;
            sum += h;
            n++;
        }
    if (hi - lo > 700) return 0;
    a->elev = floor(sum / n);
    if (a->elev > 2600) return 0;
    if (a->elev < 4) a->elev = 4;
    a->island = continent_base(a->x, a->z) < 0;
    if (a->island && a->size == AP_INTERNATIONAL) a->size = AP_REGIONAL, a->len = 1800, a->width = 30;
    make_name(a);
    a->valid = 1;
    return 1;
}

int airport_in_cell(int32_t cx, int32_t cz, Airport *out)
{
    int64_t id = world_cell_id(cx, cz);
    uint32_t slot = hash32((uint32_t)cx * 2654435761u ^ (uint32_t)cz * 40503u) & 511u;
    CacheSlot *s = &g_cache[slot];
    if (!s->filled || s->cell != id) {
        s->cell = id;
        s->filled = 1;
        airport_compute(cx, cz, &s->ap);
    }
    *out = s->ap;
    return out->valid;
}

int airport_by_id(int64_t cell, Airport *out)
{
    return airport_in_cell((int32_t)(cell >> 32), (int32_t)(uint32_t)cell, out);
}

const char *airport_size_name(int size)
{
    return size == AP_STRIP ? "Grass strip" : size == AP_REGIONAL ? "Regional" : "International";
}

double world_height(double x, double z)
{
    int32_t cx, cz;
    world_cell_of(x, z, &cx, &cz);
    /* is there an airport close enough to flatten the ground? */
    for (int32_t i = cx - 1; i <= cx + 1; i++)
        for (int32_t j = cz - 1; j <= cz + 1; j++) {
            Airport a;
            if (!airport_in_cell(i, j, &a)) continue;
            double d0 = fabs(x - a.x) + fabs(z - a.z);
            if (d0 > a.len + 14000) continue;
            double d = zone_dist(&a, x, z);
            if (d <= 0) return a.elev;
            if (d < 9000) {
                double raw = height_raw(x, z);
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
    return height_raw(x, z);
}

double world_surface(double x, double z)
{
    double h = world_height(x, z);
    return h > 0 ? h : 0;
}

int world_is_water(double x, double z) { return world_height(x, z) < 0; }

int airport_at(double x, double z, Airport *out)
{
    int32_t cx, cz;
    world_cell_of(x, z, &cx, &cz);
    for (int32_t i = cx - 1; i <= cx + 1; i++)
        for (int32_t j = cz - 1; j <= cz + 1; j++) {
            Airport a;
            if (!airport_in_cell(i, j, &a)) continue;
            if (zone_dist(&a, x, z) < 60) { *out = a; return 1; }
        }
    return 0;
}

double world_dist(double x0, double z0, double x1, double z1)
{
    double dx = x1 - x0, dz = z1 - z0;
    return sqrt(dx * dx + dz * dz);
}

float world_bearing(double x0, double z0, double x1, double z1)
{
    double b = atan2(x1 - x0, z1 - z0);
    if (b < 0) b += 2 * PI;
    return (float)b;
}

int airport_list(double x, double z, double radius, Airport *out, int max)
{
    int32_t cx, cz;
    world_cell_of(x, z, &cx, &cz);
    int r = (int)ceil(radius / AIRPORT_CELL) + 1;
    if (r > 40) r = 40;
    int n = 0;
    for (int32_t i = cx - r; i <= cx + r; i++)
        for (int32_t j = cz - r; j <= cz + r; j++) {
            Airport a;
            if (!airport_in_cell(i, j, &a)) continue;
            double d = world_dist(x, z, a.x, a.z);
            if (d > radius) continue;
            /* insert sorted by distance */
            int k = n < max ? n++ : max;
            if (k == max) {
                if (d >= world_dist(x, z, out[max - 1].x, out[max - 1].z)) continue;
                k = max - 1;
            }
            while (k > 0 && world_dist(x, z, out[k - 1].x, out[k - 1].z) > d) { out[k] = out[k - 1]; k--; }
            out[k] = a;
        }
    return n;
}

int airport_nearest(double x, double z, int max_cells, Airport *out)
{
    if (airport_at(x, z, out)) return 1;
    int32_t cx, cz;
    world_cell_of(x, z, &cx, &cz);
    double best = 1e18;
    int found = 0;
    for (int r = 0; r <= max_cells; r++) {
        for (int32_t i = cx - r; i <= cx + r; i++)
            for (int32_t j = cz - r; j <= cz + r; j++) {
                if (i != cx - r && i != cx + r && j != cz - r && j != cz + r) continue;   /* ring only */
                Airport a;
                if (!airport_in_cell(i, j, &a)) continue;
                double d = world_dist(x, z, a.x, a.z);
                if (d < best) { best = d; *out = a; found = 1; }
            }
        /* anything in a further ring is at least r cells away */
        if (found && best < r * AIRPORT_CELL) return 1;
    }
    return found;
}

int world_start_airport(Airport *out)
{
    for (int r = 0; r < 60; r++)
        for (int32_t i = -r; i <= r; i++)
            for (int32_t j = -r; j <= r; j++) {
                if (i != -r && i != r && j != -r && j != r) continue;
                Airport a;
                if (airport_in_cell(i, j, &a) && a.size != AP_INTERNATIONAL && !a.island) {
                    *out = a;
                    return 1;
                }
            }
    return airport_nearest(0, 0, 60, out);
}
