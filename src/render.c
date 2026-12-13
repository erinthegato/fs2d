/* render.c - draws the world: sky, sun and stars, terrain, sea, airports, towns, clouds, rain, planes */
#include <math.h>
#include <stdio.h>
#include "game.h"
#include "noise.h"

static float L_light = 1, T_r = 1, T_g = 1, T_b = 1;
static int g_night = 0;

static u32 shade(u32 c) { return col_mul(c, L_light * T_r, L_light * T_g, L_light * T_b); }

#define CAM_Y_FRAC 0.42f

void world_to_screen(double wx, double wy, float *sx, float *sy)
{
    *sx = (float)(SCREEN_W * 0.5 + (wx - G.camx) * G.scale);
    *sy = (float)(SCREEN_H * CAM_Y_FRAC - (wy - G.camy) * G.scale);
}

static double screen_to_wx(float sx) { return G.camx + (sx - SCREEN_W * 0.5) / G.scale; }

static int view_mode(void)
{
    int m = G.mode;
    if (m == M_TITLE || m == M_FLY || m == M_WALK || m == M_CABIN || m == M_CRASH) return m;
    int b = G.back_mode;
    if (b == M_WALK || b == M_CABIN) return b;
    return M_FLY;
}

/* ------------------------------------------------------------------ sky */

static void draw_sky(double alt)
{
    u32 top, bot;
    env_sky(&G.env, G.camx, alt, &top, &bot);
    gfx_rect_vgrad(0, 0, SCREEN_W, SCREEN_H * 0.62f, top, bot);
    gfx_rect(0, SCREEN_H * 0.62f - 1, SCREEN_W, SCREEN_H * 0.38f + 1, bot);

    float sun = env_sun(&G.env);
    float cover = env_cover(&G.env, G.camx);
    float dark = 1.0f - (float)smoothstep(-0.25, 0.05, sun);
    if (G.set.stars && dark > 0.02f) {
        int a = (int)(dark * (1 - cover) * 230);
        for (int i = 0; i < 140; i++) {
            uint32_t h = hash32(i * 977u + 5u);
            float x = fmodf((float)(h % 2000) - (float)fmod(G.camx * 0.00002, 2000.0), 2000.0f);
            if (x < 0) x += 2000;
            if (x > SCREEN_W) continue;
            float y = (float)((h >> 11) % (unsigned)(SCREEN_H * 0.75f));
            float tw = 0.6f + 0.4f * sinf(G.time_real * (1 + (h & 7)) + i);
            float r = (h & 3) == 0 ? 1.6f : 1.0f;
            gfx_rect(x, y, r, r, RGBA(255, 255, 240, (int)(a * tw)));
        }
    }
    /* sun and moon travel across the sky */
    float hour = env_hour(&G.env);
    float ang = (hour - 6.0f) / 12.0f * 3.14159265f;
    float hy = SCREEN_H * 0.8f;
    float sx = SCREEN_W * 0.5f - cosf(ang) * SCREEN_W * 0.42f, sy = hy - sinf(ang) * SCREEN_H * 0.7f;
    if (sinf(ang) > -0.15f) {
        int a = (int)(255 * (1 - cover * 0.8f));
        u32 sc = sinf(ang) < 0.25f ? RGB(255, 170, 90) : RGB(255, 245, 210);
        gfx_circle(sx, sy, 60, col_alpha(sc, a / 8));
        gfx_circle(sx, sy, 34, col_alpha(sc, a / 4));
        gfx_circle(sx, sy, 18, col_alpha(sc, a));
    }
    float mx = SCREEN_W * 0.5f + cosf(ang) * SCREEN_W * 0.42f, my = hy + sinf(ang) * SCREEN_H * 0.7f;
    if (-sinf(ang) > -0.1f) {
        int a = (int)(230 * (1 - cover * 0.85f));
        gfx_circle(mx, my, 30, RGBA(200, 210, 255, a / 6));
        gfx_circle(mx, my, 13, RGBA(235, 235, 245, a));
        gfx_circle(mx + 5, my - 3, 11, RGBA(30, 40, 70, a * 3 / 4));
    }
}

/* ------------------------------------------------------------------ far hills (parallax) */

static void draw_far_hills(void)
{
    if (!G.set.scenery) return;
    float gx, gy;
    world_to_screen(G.camx, world_surface(G.camx), &gx, &gy);
    if (gy < SCREEN_H * 0.25f) return;
    if (gy > SCREEN_H + 200) gy = SCREEN_H + 200;
    u32 top, bot;
    env_sky(&G.env, G.camx, G.camy, &top, &bot);
    for (int layer = 0; layer < 2; layer++) {
        float par = layer == 0 ? 0.15f : 0.35f;
        float amp = layer == 0 ? 110 : 70;
        u32 c = col_lerp(shade(layer == 0 ? RGB(90, 110, 130) : RGB(70, 100, 85)), bot, layer == 0 ? 0.55f : 0.35f);
        float step = 16;
        float base = gy + 6;
        float prev = 0;
        for (float x = 0; x <= SCREEN_W + step; x += step) {
            double wx = (G.camx * par) / 40.0 + x / 160.0 + layer * 1000;
            float h = (float)(0.5 + 0.5 * fbm(wx, 0xBEEF + layer, 3)) * amp + 20;
            if (x > 0) gfx_quad(x - step, base - prev, x, base - h, x, base, x - step, base, c);
            prev = h;
        }
    }
}

/* ------------------------------------------------------------------ terrain and sea */

static u32 terrain_color(double h, double wx)
{
    if (h < 0) return RGB(70, 85, 90);
    if (h < 10 && world_continent(wx) < 0.03) return RGB(220, 200, 140);  /* beach */
    float n = (float)(0.5 + 0.5 * vnoise(wx / 900.0, 0x99u));
    u32 grass = col_lerp(RGB(70, 140, 60), RGB(105, 150, 70), n);
    if (h < 1300) return col_lerp(grass, RGB(95, 120, 60), (float)(h / 1300.0));
    if (h < 2200) return col_lerp(RGB(95, 120, 60), RGB(125, 110, 95), (float)((h - 1300) / 900.0));
    if (h < 2700) return col_lerp(RGB(125, 110, 95), RGB(150, 145, 140), (float)((h - 2200) / 500.0));
    return col_lerp(RGB(150, 145, 140), RGB(245, 248, 252), (float)fmin(1.0, (h - 2700) / 200.0));
}

static void draw_terrain(void)
{
    int step = G.set.terrain_detail == 0 ? 12 : G.set.terrain_detail == 1 ? 8 : 4;
    float px = -step, py = 0;
    double ph = 0;
    float sea_x, sea_y;
    world_to_screen(G.camx, 0, &sea_x, &sea_y);
    for (int sx = -step; sx <= SCREEN_W + step; sx += step) {
        double wx = screen_to_wx((float)sx);
        double h = world_height(wx);
        float x, y;
        world_to_screen(wx, h, &x, &y);
        if (sx > -step) {
            if (py < SCREEN_H || y < SCREEN_H) {
                u32 c = shade(terrain_color((h + ph) * 0.5, wx));
                gfx_quad(px, py, x, y, x, SCREEN_H, px, SCREEN_H, c);
                if (h >= 0 && ph >= 0) {
                    float lip = 3;
                    gfx_quad(px, py, x, y, x, y + lip, px, py + lip, col_mul(c, 1.15f, 1.18f, 1.1f));
                }
                /* water over the sea floor */
                if (h < 0 || ph < 0) {
                    float top = sea_y;
                    u32 wt = shade(RGBA(40, 110, 170, 215)), wb = shade(RGBA(10, 40, 80, 235));
                    gfx_rect_vgrad(px, top, x - px, SCREEN_H - top, wt, wb);
                    float wave = sinf((float)(wx * 0.01) + G.time_real * 2) * 1.5f;
                    gfx_rect(px, top + wave, x - px, 2, shade(RGBA(170, 210, 240, 200)));
                }
            }
        }
        px = x; py = y; ph = h;
    }
}

/* ------------------------------------------------------------------ trees */

static void draw_trees(void)
{
    if (!G.set.scenery || G.scale < 0.8f) return;
    double x0 = screen_to_wx(-20), x1 = screen_to_wx(SCREEN_W + 20);
    double slot = 22.0;
    int64_t s0 = (int64_t)floor(x0 / slot), s1 = (int64_t)floor(x1 / slot);
    if (s1 - s0 > 400) return;
    for (int64_t s = s0; s <= s1; s++) {
        if (hashf(s, 0x7EEu) > 0.42f) continue;
        double wx = (s + hashf(s, 0x7EFu)) * slot;
        double h = world_height(wx);
        if (h < 6 || h > 1900) continue;
        Airport ap;
        if (airport_at(wx, &ap) && wx > airport_zone_left(&ap) - 200 && wx < airport_zone_right(&ap) + 200) continue;
        float th = 7 + hashf(s, 0x7F0u) * 9, tw = th * 0.45f;
        float bx, by, tx, ty;
        world_to_screen(wx, h, &bx, &by);
        world_to_screen(wx, h + th, &tx, &ty);
        float w = tw * G.scale * 0.5f;
        gfx_rect(bx - w * 0.12f, by - (by - ty) * 0.3f, w * 0.24f, (by - ty) * 0.3f, shade(RGB(90, 60, 40)));
        u32 c = shade(hashf(s, 0x7F1u) < 0.5f ? RGB(40, 100, 50) : RGB(55, 115, 45));
        gfx_tri(bx - w, by - (by - ty) * 0.2f, bx + w, by - (by - ty) * 0.2f, tx, ty, c);
    }
}

/* ------------------------------------------------------------------ airports and towns */

static void wrect(double x0, double y0, double x1, double y1, u32 c)
{
    float a, b, d, e;
    world_to_screen(x0, y1, &a, &b);
    world_to_screen(x1, y0, &d, &e);
    if (d < -5 || a > SCREEN_W + 5 || e < -5 || b > SCREEN_H + 5) return;
    if (d - a < 1) d = a + 1;
    if (e - b < 1) b = e - 1;
    gfx_rect(a, b, d - a, e - b, c);
}

static void wlight(double x, double y, float r, u32 c)
{
    float a, b;
    world_to_screen(x, y, &a, &b);
    if (a < -10 || a > SCREEN_W + 10 || b < -10 || b > SCREEN_H + 10) return;
    gfx_circle(a, b, r * 2.5f, col_alpha(c, 45));
    gfx_rect(a - r * 0.5f, b - r * 0.5f, r, r, c);
}

static void draw_city(const Airport *ap)
{
    if (ap->size == AP_STRIP) return;
    double start = airport_runway_right(ap) + 500;
    double len = ap->size == AP_INTERNATIONAL ? 3200 : 1300;
    double x = start;
    int i = 0;
    while (x < start + len) {
        float w = 22 + hashf(ap->cell * 97 + i, 0xC17u) * 40;
        float maxh = ap->size == AP_INTERNATIONAL ? 150 : 60;
        double mid = (x - start) / len;
        float bump = (float)(1.0 - fabs(mid - 0.5) * 1.4);
        float h = 12 + hashf(ap->cell * 97 + i, 0xC18u) * maxh * (bump > 0.2f ? bump : 0.2f);
        double g = world_surface(x + w * 0.5);
        if (g <= 0.5) { x += w + 15; i++; continue; }
        u32 bc = shade(col_lerp(RGB(150, 155, 165), RGB(200, 190, 175), hashf(ap->cell * 97 + i, 0xC19u)));
        wrect(x, g - 20, x + w, g + h, bc);
        wrect(x, g + h - 1.5, x + w, g + h, shade(RGB(110, 110, 118)));
        /* windows */
        float bw = w * G.scale, bh = h * G.scale;
        if (bw > 6 && bh > 6) {
            int cols = bw > 30 ? 3 : 2, rows = (int)(h / 7);
            if (rows > 10) rows = 10;
            for (int r = 0; r < rows; r++)
                for (int c = 0; c < cols; c++) {
                    int lit = hashf(ap->cell * 1000 + i * 37 + r * 5 + c, 0xC20u) < 0.55f;
                    double wx0 = x + w * (0.12 + c * 0.8 / cols), wy0 = g + 3 + r * (h - 4) / rows;
                    u32 wc = g_night && lit && G.set.city_lights ? RGB(255, 220, 130) : shade(RGB(70, 90, 120));
                    wrect(wx0, wy0, wx0 + w * 0.5 / cols, wy0 + (h - 4) / rows * 0.5, wc);
                }
        } else if (g_night && G.set.city_lights) {
            wlight(x + w * 0.5, g + h * 0.5, 2.0f, RGB(255, 210, 120));
        }
        x += w + 4 + hashf(ap->cell * 97 + i, 0xC1Au) * 25;
        i++;
    }
}

static void draw_airport(const Airport *ap)
{
    double e = ap->elev;
    double rl = airport_runway_left(ap), rr = airport_runway_right(ap);
    float scale = G.scale;
    double thick = 1.2 > 3.0 / scale ? 1.2 : 3.0 / scale;
    u32 rw = ap->size == AP_STRIP ? shade(RGB(125, 150, 80)) : shade(RGB(62, 64, 70));
    /* apron */
    wrect(airport_zone_left(ap), e - thick, rl, e + 0.05, shade(RGB(150, 150, 145)));
    wrect(rl, e - thick, rr, e + 0.05, rw);
    if (ap->size != AP_STRIP && scale > 0.25f) {
        for (double x = rl + 60; x < rr - 60; x += 60) wrect(x, e - 0.15, x + 30, e + 0.05, shade(RGB(240, 240, 240)));
        for (int i = 0; i < 4; i++) {
            wrect(rl + 10 + i * 6, e - 0.15, rl + 13 + i * 6, e + 0.05, shade(RGB(240, 240, 240)));
            wrect(rr - 13 - i * 6, e - 0.15, rr - 10 - i * 6, e + 0.05, shade(RGB(240, 240, 240)));
        }
    }
    /* hangar */
    double hx = airport_hangar_x(ap);
    double hw = ap->size == AP_STRIP ? 30 : 55, hh = ap->size == AP_STRIP ? 10 : 18;
    wrect(hx - hw / 2, e, hx + hw / 2, e + hh, shade(RGB(120, 130, 140)));
    {
        float a, b, c, d, tx, ty;
        world_to_screen(hx - hw / 2 - 1, e + hh, &a, &b);
        world_to_screen(hx + hw / 2 + 1, e + hh, &c, &d);
        world_to_screen(hx, e + hh * 1.45, &tx, &ty);
        gfx_tri(a, b, c, d, tx, ty, shade(RGB(90, 100, 112)));
    }
    wrect(hx - hw * 0.35, e, hx + hw * 0.35, e + hh * 0.8, shade(RGB(70, 76, 84)));
    /* terminal */
    double tx = airport_terminal_x(ap);
    double tw = ap->size == AP_STRIP ? 30 : ap->size == AP_REGIONAL ? 80 : 150;
    double th = ap->size == AP_STRIP ? 6 : ap->size == AP_REGIONAL ? 12 : 18;
    wrect(tx - tw / 2, e, tx + tw / 2, e + th, shade(RGB(210, 205, 195)));
    wrect(tx - tw / 2, e + th * 0.4, tx + tw / 2, e + th * 0.75, g_night ? RGB(255, 225, 150) : shade(RGB(80, 120, 160)));
    wrect(tx - tw / 2 - 1, e + th, tx + tw / 2 + 1, e + th + 0.8, shade(RGB(120, 120, 125)));
    if (ap->size != AP_STRIP) {
        double ox = tx + tw / 2 + 15;
        double oh = ap->size == AP_INTERNATIONAL ? 40 : 25;
        wrect(ox - 2.5, e, ox + 2.5, e + oh, shade(RGB(200, 200, 195)));
        wrect(ox - 5, e + oh, ox + 5, e + oh + 5, g_night ? RGB(140, 230, 160) : shade(RGB(60, 100, 120)));
        wrect(ox - 5.5, e + oh + 5, ox + 5.5, e + oh + 6, shade(RGB(90, 90, 95)));
        if (g_night && fmodf(G.time_real, 2.0f) < 1.0f) wlight(ox, e + oh + 7, 3, RGB(80, 255, 120));
    }
    /* fuel pump */
    double fx = airport_fuel_x(ap);
    wrect(fx - 1.2, e, fx + 1.2, e + 2.4, shade(RGB(220, 50, 40)));
    wrect(fx - 0.8, e + 1.4, fx + 0.8, e + 2.0, shade(RGB(240, 240, 230)));
    wrect(fx + 3, e, fx + 9, e + 3.2, shade(RGB(230, 230, 225)));
    /* windsock */
    double wsx = rl + 40;
    wrect(wsx - 0.15, e, wsx + 0.15, e + 8, shade(RGB(200, 200, 200)));
    float wind = env_wind(&G.env, ap->x, e + 10, 10);
    float wl = fminf(1, fabsf(wind) / 8 + 0.2f) * 4.0f;
    {
        float a, b, c, d, f, g;
        world_to_screen(wsx, e + 8, &a, &b);
        world_to_screen(wsx, e + 7, &c, &d);
        world_to_screen(wsx + (wind >= 0 ? wl : -wl), e + 7.6 - (1 - wl / 4) * 1.2, &f, &g);
        gfx_tri(a, b, c, d, f, g, RGB(255, 120, 30));
    }
    /* runway lights at night */
    if (g_night && G.scale * 60 > 3) {
        for (double x = rl; x <= rr; x += 60) wlight(x, e + 0.3, 1.8f, RGB(255, 240, 200));
        wlight(rl, e + 0.3, 2.2f, RGB(80, 255, 100));
        wlight(rr, e + 0.3, 2.2f, RGB(80, 255, 100));
    }
    /* name sign */
    float lx, ly;
    if (G.scale < 1.2f) {
        world_to_screen(ap->x, e + 20, &lx, &ly);
        ly -= 30;
        if (lx > -100 && lx < SCREEN_W + 100) {
            char buf[48];
            snprintf(buf, sizeof buf, "%s %s", ap->code, ap->name);
            gfx_line(lx, ly + 14, lx, ly + 26, 2, RGBA(255, 255, 255, 160));
            gfx_text_c(lx, ly - 4, 14, RGBA(255, 255, 255, 220), buf);
        }
    } else if (G.scale > 6) {
        world_to_screen(tx, e + th + 3.5, &lx, &ly);
        gfx_text_c(lx, ly, 18, shade(RGB(40, 40, 60)), ap->name);
    }
}

static void draw_airports(void)
{
    double x0 = screen_to_wx(-50), x1 = screen_to_wx(SCREEN_W + 50);
    int64_t c0 = world_cell(x0 - 6000), c1 = world_cell(x1 + 6000);
    if (c1 - c0 > 60) return;
    for (int64_t c = c0; c <= c1; c++) {
        Airport ap;
        if (!airport_in_cell(c, &ap)) continue;
        if (airport_zone_right(&ap) + 4000 < x0 || airport_zone_left(&ap) - 200 > x1) continue;
        draw_city(&ap);
        draw_airport(&ap);
    }
}

/* ------------------------------------------------------------------ clouds */

static int g_in_cloud;

static void draw_clouds(int front)
{
    if (G.set.clouds == 0) return;
    float cover = env_cover(&G.env, G.camx);
    float rain = env_rain(&G.env, G.camx);
    double slot = G.set.clouds == 1 ? 3200.0 : 1600.0;
    double drift = G.env.time * 0.35;
    double x0 = screen_to_wx(-50) - 3000 - drift, x1 = screen_to_wx(SCREEN_W + 50) + 3000 - drift;
    int64_t s0 = (int64_t)floor(x0 / slot), s1 = (int64_t)floor(x1 / slot);
    if (s1 - s0 > 80) s0 = s1 - 80;
    float light = L_light;
    for (int64_t s = s0; s <= s1; s++) {
        int is_front = hashf(s, 0xF20u) < 0.3f;
        if (is_front != front) continue;
        double cx = (s + 0.5) * slot + drift;
        float local_cover = env_cover(&G.env, cx);
        if (hashf(s, 0xF21u) > local_cover * 1.15f - 0.08f) continue;
        double base = local_cover > 0.8f ? 500 + hashf(s, 0xF22u) * 1200 : 800 + hashf(s, 0xF22u) * 3400;
        double w = (250 + hashf(s, 0xF23u) * 1100) * (0.6 + local_cover);
        float dk = env_rain(&G.env, cx);
        u32 col = col_lerp(RGB(250, 250, 252), RGB(105, 110, 122), dk * 0.8f + local_cover * 0.15f);
        col = col_mul(col, light * T_r, light * T_g, light * T_b);
        int alpha = front ? 150 : 225;
        int puffs = 5 + (int)(hashf(s, 0xF24u) * 4);
        for (int p = 0; p < puffs; p++) {
            double ox = (hashf(s * 13 + p, 0xF25u) - 0.5) * w;
            double oy = hashf(s * 13 + p, 0xF26u) * w * 0.25;
            double r = w * (0.18 + 0.17 * hashf(s * 13 + p, 0xF27u)) * (1.0 - fabs(ox) / w);
            float sx, sy;
            world_to_screen(cx + ox, base + oy, &sx, &sy);
            float rr = (float)(r * G.scale);
            if (sx + rr < 0 || sx - rr > SCREEN_W || sy + rr < 0 || sy - rr > SCREEN_H) continue;
            if (rr > 2500) {
                if (fabs(G.camx - (cx + ox)) < r && fabs(G.camy - (base + oy)) < r) g_in_cloud = 1;
                continue;
            }
            u32 pc = col_lerp(col, col_mul(col, 0.8f, 0.8f, 0.85f), p & 1 ? 0.0f : 0.4f);
            gfx_circle(sx, sy, rr, col_alpha(pc, alpha));
            float ddx = (float)((G.ac.x - (cx + ox))), ddy = (float)(G.ac.y - (base + oy));
            if (ddx * ddx + ddy * ddy < r * r) g_in_cloud = 1;
        }
    }
    /* thin high clouds */
    if (!front && cover > 0.25f) {
        double hs = 7000;
        int64_t h0 = (int64_t)floor((screen_to_wx(-200) - drift * 2) / hs), h1 = (int64_t)floor((screen_to_wx(SCREEN_W + 200) - drift * 2) / hs);
        if (h1 - h0 < 40)
            for (int64_t s = h0; s <= h1; s++) {
                if (hashf(s, 0xF30u) > cover) continue;
                double cx = (s + 0.5) * hs + drift * 2;
                float sx, sy;
                world_to_screen(cx, 9000 + hashf(s, 0xF31u) * 1500, &sx, &sy);
                float rx = (float)(2500 * G.scale), ry = (float)(120 * G.scale) + 2;
                if (rx > 4000) continue;
                gfx_ellipse(sx, sy, rx, ry, 0, col_alpha(col_mul(RGB(240, 240, 250), light, light, light), 70));
            }
    }
    (void)rain;
}

/* ------------------------------------------------------------------ rain */

static void draw_rain(float dt)
{
    if (!G.set.rain_fx) return;
    float rain = env_rain(&G.env, G.camx);
    if (rain < 0.03f || G.camy > 5000) return;
    int n = (int)((G.set.rain_fx == 1 ? 110 : MAX_RAIN) * rain);
    float camvx = view_mode() == M_FLY || view_mode() == M_CABIN ? G.ac.gs : 0;
    float wind = env_wind(&G.env, G.camx, G.camy, 200);
    float vx = (wind - camvx) * 14.0f;
    if (vx > 1600) vx = 1600;
    if (vx < -1600) vx = -1600;
    float vy = 950;
    float len = 0.025f;
    u32 c = RGBA(190, 200, 230, (int)(90 + 60 * rain));
    for (int i = 0; i < n; i++) {
        G.rain_x[i] += vx * dt;
        G.rain_y[i] += vy * dt;
        if (G.rain_y[i] > SCREEN_H) G.rain_y[i] -= SCREEN_H + 20;
        if (G.rain_x[i] < -20) G.rain_x[i] += SCREEN_W + 40;
        if (G.rain_x[i] > SCREEN_W + 20) G.rain_x[i] -= SCREEN_W + 40;
        gfx_line(G.rain_x[i], G.rain_y[i], G.rain_x[i] - vx * len, G.rain_y[i] - vy * len, 1.3f, c);
    }
}

/* ------------------------------------------------------------------ planes and people */

static PlaneLook make_look(void)
{
    PlaneLook l;
    l.gear = G.ac.gear;
    l.prop_spin = G.ac.prop_spin;
    l.throttle = G.ac.throttle;
    l.engine_on = G.ac.engine_on;
    l.night = g_night;
    l.flash_t = G.time_real;
    l.light = L_light > 1 ? 1 : L_light;
    l.flaps = G.ac.flaps;
    l.crashed = G.ac.crashed;
    return l;
}

static PlaneXf plane_xf(float min_px)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    PlaneXf xf;
    world_to_screen(G.ac.x, G.ac.y, &xf.sx, &xf.sy);
    xf.scale = G.scale;
    if (xf.scale * s->length < min_px) xf.scale = min_px / s->length;
    xf.pitch = G.ac.pitch;
    xf.fx = (float)G.ac.dir * (G.ac.turn_t > 0 ? cosf(G.ac.turn_t * 3.14159265f) : 1.0f);
    if (fabsf(xf.fx) < 0.08f) xf.fx = xf.fx < 0 ? -0.08f : 0.08f;
    return xf;
}

static void draw_plane_outside(void)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    PlaneXf xf = plane_xf(80);
    /* shadow on the ground */
    double g = world_surface(G.ac.x);
    double agl = G.ac.y - g;
    if (agl < s->length * 6 && !world_is_water(G.ac.x)) {
        float sx, sy;
        world_to_screen(G.ac.x, g, &sx, &sy);
        int a = (int)(110 * (1 - agl / (s->length * 6)) * L_light);
        gfx_ellipse(sx, sy, s->length * 0.5f * xf.scale * fabsf(xf.fx), 2 + s->fus_h * 0.15f * xf.scale, 0, RGBA(0, 0, 0, a));
    }
    PlaneLook look = make_look();
    plane_draw(s, &xf, &look);
    if (G.ac.crashed) {
        for (int i = 0; i < 6; i++) {
            float t = fmodf(G.time_real * 0.6f + i / 6.0f, 1.0f);
            float r = (8 + t * 40) * (xf.scale * s->length / 120.0f);
            gfx_circle(xf.sx + sinf(i * 2.1f + G.time_real) * 10, xf.sy - t * 120, r, RGBA(60, 60, 60, (int)(150 * (1 - t))));
        }
        gfx_circle(xf.sx, xf.sy, 10 + sinf(G.time_real * 20) * 3, RGBA(255, 140, 30, 200));
    }
}

static void draw_walker(void)
{
    double g = world_surface(G.walk_x);
    float sx, sy;
    world_to_screen(G.walk_x, g + G.walk_jump, &sx, &sy);
    draw_person(sx, sy, G.scale, G.walk_face, G.walk_phase, RGB(240, 240, 245), L_light > 1 ? 1 : L_light);
}

static void draw_cabin(void)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    PlaneXf xf = plane_xf(0);
    PlaneLook look = make_look();
    u32 top, bot;
    env_sky(&G.env, G.ac.x, G.ac.y, &top, &bot);
    int pax = G.job.active && G.job.kind == JOB_PAX ? G.job.pax : 0;
    plane_draw_cabin(s, &xf, &look, pax, bot);
    float px, py;
    xf_point(&xf, G.cabin_x, plane_cabin_floor(s), &px, &py);
    draw_person(px, py, xf.scale, G.walk_face, G.walk_phase, RGB(240, 240, 245), 0.6f + 0.4f * (L_light > 1 ? 1 : L_light));
    if (G.chat_t > 0) {
        float w = gfx_text_width(18, G.chat) + 20;
        gfx_rect(px - w / 2, py - 2.6f * xf.scale - 30, w, 28, RGBA(255, 255, 255, 230));
        gfx_text_c(px, py - 2.6f * xf.scale - 26, 18, RGB(30, 30, 40), G.chat);
    }
}

/* ------------------------------------------------------------------ everything */

void render_world(void)
{
    static float last = 0;
    float dt = G.time_real - last;
    if (dt < 0 || dt > 0.2f) dt = 0.016f;
    last = G.time_real;

    gfx_begin(RGB(0, 0, 0));
    L_light = env_light(&G.env, G.camx);
    env_tint(&G.env, &T_r, &T_g, &T_b);
    g_night = L_light < 0.5f;
    g_in_cloud = 0;
    int vm = view_mode();

    draw_sky(G.camy);
    draw_far_hills();
    draw_clouds(0);
    draw_terrain();
    draw_trees();
    draw_airports();
    if (vm == M_CABIN) draw_cabin();
    else draw_plane_outside();
    if (vm == M_WALK) draw_walker();
    draw_clouds(1);
    draw_rain(dt);

    /* fog near the ground */
    double cam_agl = G.camy - world_surface(G.camx);
    float fog = env_fog(&G.env, G.camx) * (float)(1.0 - smoothstep(300, 1600, cam_agl));
    if (fog > 0.01f) {
        u32 top, bot;
        env_sky(&G.env, G.camx, G.camy, &top, &bot);
        gfx_rect(0, 0, SCREEN_W, SCREEN_H, col_alpha(col_lerp(bot, RGB(200, 200, 205), 0.5f), (int)(fog * 210)));
    }
    if (g_in_cloud && vm != M_CABIN) gfx_rect(0, 0, SCREEN_W, SCREEN_H, col_alpha(col_mul(RGB(235, 235, 240), L_light, L_light, L_light), 150));
    if (G.env.flash > 0.05f) gfx_rect(0, 0, SCREEN_W, SCREEN_H, RGBA(255, 255, 255, (int)(G.env.flash * 90)));
}
