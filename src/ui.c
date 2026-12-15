/* ui.c - instruments on screen (HUD) and all the menus */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "audio.h"

void game_enter_title(void);

#define C_TEXT RGB(235, 242, 250)
#define C_DIM RGB(150, 170, 190)
#define C_ACC RGB(120, 210, 255)
#define C_GOOD RGB(140, 240, 160)
#define C_WARN RGB(255, 200, 90)
#define C_BAD RGB(255, 100, 90)

/* ------------------------------------------------------------------ number formatting */

static void fmt_int(char *buf, int n, long v)
{
    char tmp[32];
    int neg = v < 0;
    unsigned long u = neg ? (unsigned long)(-v) : (unsigned long)v;
    int len = snprintf(tmp, sizeof tmp, "%lu", u);
    char out[40];
    int o = 0;
    if (neg) out[o++] = '-';
    for (int i = 0; i < len; i++) {
        out[o++] = tmp[i];
        int left = len - 1 - i;
        if (left > 0 && left % 3 == 0) out[o++] = ',';
    }
    out[o] = 0;
    snprintf(buf, n, "%s", out);
}

void fmt_money(char *buf, int n, int money)
{
    char t[40];
    fmt_int(t, sizeof t, money < 0 ? -money : money);
    snprintf(buf, n, "%s$%s", money < 0 ? "-" : "", t);
}

void fmt_speed(char *buf, int n, float ms)
{
    if (G.set.units) snprintf(buf, n, "%d km/h", (int)lroundf(ms * 3.6f));
    else snprintf(buf, n, "%d kt", (int)lroundf(ms * 1.94384f));
}

void fmt_alt(char *buf, int n, float m)
{
    char t[32];
    if (G.set.units) { fmt_int(t, sizeof t, lroundf(m)); snprintf(buf, n, "%s m", t); }
    else { fmt_int(t, sizeof t, lroundf(m * 3.28084f / 10) * 10); snprintf(buf, n, "%s ft", t); }
}

void fmt_vs(char *buf, int n, float ms)
{
    if (G.set.units) snprintf(buf, n, "%+.1f m/s", ms);
    else snprintf(buf, n, "%+d fpm", (int)(lroundf(ms * 196.85f / 50) * 50));
}

static void fmt_dist(char *buf, int n, double m)
{
    double km = fabs(m) / 1000.0;
    if (km < 10) snprintf(buf, n, "%.1f km", km);
    else { char t[32]; fmt_int(t, sizeof t, lround(km)); snprintf(buf, n, "%s km", t); }
}

/* ------------------------------------------------------------------ HUD */

typedef struct { float x, y, w, h; const char *label; } Button;
static const Button HUD_BTN[3] = {
    {700, 496, 78, 40, "WALK"}, {784, 496, 78, 40, "MAP"}, {868, 496, 78, 40, "MENU"},
};

int ui_hud_touch(float x, float y)
{
    for (int i = 0; i < 3; i++)
        if (x >= HUD_BTN[i].x && x <= HUD_BTN[i].x + HUD_BTN[i].w && y >= HUD_BTN[i].y && y <= HUD_BTN[i].y + HUD_BTN[i].h) return i + 1;
    return 0;
}

static void draw_buttons(int walk_ok)
{
    for (int i = 0; i < 3; i++) {
        const Button *b = &HUD_BTN[i];
        int on = i != 0 || walk_ok;
        gfx_rect(b->x, b->y, b->w, b->h, RGBA(8, 14, 24, on ? 170 : 90));
        gfx_frame(b->x, b->y, b->w, b->h, 2, on ? RGBA(120, 200, 255, 170) : RGBA(120, 140, 160, 80));
        gfx_text_c(b->x + b->w / 2, b->y + 11, 16, on ? C_TEXT : RGBA(150, 160, 170, 120), b->label);
    }
}

static void bar(float x, float y, float w, float h, float frac, u32 c)
{
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    gfx_rect(x, y, w, h, RGBA(255, 255, 255, 30));
    gfx_rect(x, y + h * (1 - frac), w, h * frac, c);
    gfx_frame(x, y, w, h, 1, RGBA(255, 255, 255, 90));
}

static void draw_toasts(float y, float step)
{
    for (int i = 0; i < MAX_TOASTS; i++) {
        if (G.toast[i].t <= 0) continue;
        int a = G.toast[i].t < 1 ? (int)(255 * G.toast[i].t) : 255;
        float w = gfx_text_width(18, G.toast[i].text) + 30;
        gfx_rect(SCREEN_W / 2 - w / 2, y, w, 30, RGBA(8, 14, 24, a * 3 / 4));
        gfx_text_c(SCREEN_W / 2, y + 6, 18, col_alpha(G.toast[i].col, a), G.toast[i].text);
        y += step;
    }
}

static void draw_job_line(float y)
{
    char buf[128], d[32];
    if (G.job.active) {
        double dx = G.job.to_x - (G.mode == M_WALK ? G.walk_x : G.ac.x);
        fmt_dist(d, sizeof d, dx);
        if (G.job.kind == JOB_PAX) snprintf(buf, sizeof buf, "%d passenger%s to %s %s", G.job.pax, G.job.pax == 1 ? "" : "s", G.job.to_code, G.job.to_name);
        else snprintf(buf, sizeof buf, "%s %d kg to %s %s", G.job.kind == JOB_MAIL ? "Mail" : "Cargo", (int)G.job.cargo_kg, G.job.to_code, G.job.to_name);
        gfx_panel(10, y, 520, 40);
        gfx_text(22, y + 4, 16, C_TEXT, buf);
        char line2[64];
        snprintf(line2, sizeof line2, "%s %s   pays $%d", dx < 0 ? "<<" : ">>", d, G.job.reward);
        gfx_text(22, y + 21, 15, C_ACC, line2);
    } else {
        gfx_panel(10, y, 520, 40);
        gfx_text(22, y + 11, 16, C_DIM, "No job. Park at an airport and visit the terminal.");
    }
}

static void draw_money(void)
{
    char m[40], b[64];
    fmt_money(m, sizeof m, G.money);
    snprintf(b, sizeof b, "%s  %d pts", m, G.points);
    gfx_panel(536, 496, 158, 40);
    gfx_text_c(615, 508, b[0] && strlen(b) > 15 ? 13 : 15, G.money < 0 ? C_BAD : C_GOOD, b);
}

static void hud_fly(void)
{
    const Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    char b1[48], b2[48], b3[48], buf[96];
    int minimal = G.set.hud == 1;

    /* left: speed and height */
    gfx_panel(10, 10, 230, minimal ? 58 : 104);
    fmt_speed(b1, sizeof b1, a->ias);
    snprintf(buf, sizeof buf, "SPEED  %s", b1);
    u32 sc = a->ias < a->vs_stall * 1.1f && !a->on_ground ? C_BAD : C_TEXT;
    gfx_text(22, 16, 20, sc, buf);
    fmt_alt(b2, sizeof b2, (float)a->y);
    snprintf(buf, sizeof buf, "HEIGHT %s", b2);
    gfx_text(22, 40, 20, C_TEXT, buf);
    if (!minimal) {
        fmt_vs(b3, sizeof b3, a->vy);
        snprintf(buf, sizeof buf, "CLIMB %s   PITCH %+d", b3, (int)lroundf(a->pitch * 57.3f));
        gfx_text(22, 66, 15, C_DIM, buf);
        fmt_alt(b2, sizeof b2, a->agl > 0 ? a->agl : 0);
        fmt_speed(b1, sizeof b1, fabsf(a->gs));
        snprintf(buf, sizeof buf, "ABOVE GROUND %s  GS %s", b2, b1);
        gfx_text(22, 84, 15, C_DIM, buf);
    }

    /* right: engine, fuel, flaps, gear */
    float rx = SCREEN_W - 200;
    gfx_panel(rx, 10, 190, 104);
    bar(rx + 12, 20, 16, 84, a->throttle, C_ACC);
    gfx_text(rx + 8, 104 - 102, 1, C_DIM, "");
    float ff = a->fuel / s->fuel_max;
    bar(rx + 36, 20, 16, 84, ff, ff < 0.1f ? C_BAD : ff < 0.25f ? C_WARN : C_GOOD);
    snprintf(buf, sizeof buf, "POWER %d%%", (int)(a->throttle * 100));
    gfx_text(rx + 62, 18, 15, C_TEXT, buf);
    snprintf(buf, sizeof buf, "FUEL %d%%", (int)(ff * 100));
    gfx_text(rx + 62, 36, 15, ff < 0.1f ? C_BAD : C_TEXT, buf);
    snprintf(buf, sizeof buf, "~%d km", (int)ac_range_km(a));
    gfx_text(rx + 62, 54, 15, C_DIM, buf);
    snprintf(buf, sizeof buf, "FLAPS %d", a->flaps);
    gfx_text(rx + 62, 72, 15, a->flaps ? C_WARN : C_DIM, buf);
    const char *gear = !s->retract ? "GEAR FIXED" : a->gear > 0.99f ? "GEAR DOWN" : a->gear < 0.01f ? "GEAR UP" : "GEAR ...";
    gfx_text(rx + 62, 90, 15, a->gear > 0.99f ? C_GOOD : C_WARN, gear);
    if (a->brakes && a->on_ground) gfx_text(rx - 70, 20, 16, C_WARN, "BRAKES");

    /* top middle: autopilot, time, clock, weather */
    gfx_panel(250, 10, 460, minimal ? 30 : 52);
    if (a->ap_on) {
        fmt_alt(b2, sizeof b2, a->ap_alt);
        fmt_speed(b1, sizeof b1, a->ap_spd);
        snprintf(buf, sizeof buf, "AUTOPILOT  %s  %s", b2, b1);
        gfx_text(262, 16, 16, C_GOOD, buf);
    } else {
        gfx_text(262, 16, 16, C_DIM, "AUTOPILOT off  (triangle)");
    }
    if (G.tc_idx > 0) {
        snprintf(buf, sizeof buf, "TIME x%d", (int)game_tc());
        gfx_text_r(698, 16, 16, C_WARN, buf);
    }
    if (!minimal) {
        float h = env_hour(&G.env);
        snprintf(buf, sizeof buf, "Day %d  %02d:%02d   %s   %s", env_day(&G.env) + 1, (int)h, (int)((h - (int)h) * 60),
                 env_weather_name(&G.env, a->x), s->name);
        gfx_text(262, 37, 14, C_DIM, buf);
    }

    /* warnings */
    float blink = fmodf(G.time_real, 0.6f) < 0.35f;
    if (a->stall && blink) gfx_text_c(SCREEN_W / 2, 100, 34, C_BAD, "STALL - NOSE DOWN");
    else if (!a->on_ground && a->vy < -4 && a->agl + a->vy * 6 < 0 && blink && !(a->gear > 0.9f && a->vy > -s->crash_vs && a->ias < s->vr * 1.6f))
        gfx_text_c(SCREEN_W / 2, 100, 34, C_BAD, "PULL UP");
    else if (!a->engine_on && !a->on_ground && blink) gfx_text_c(SCREEN_W / 2, 100, 30, C_BAD, "NO ENGINE - GLIDE");

    /* bottom: job, nearest airport, money, buttons */
    if (!minimal) {
        draw_job_line(SCREEN_H - 94);
        Airport ap;
        if (airport_nearest(a->x, 40, &ap)) {
            char d[32];
            fmt_dist(d, sizeof d, ap.x - a->x);
            double dx = ap.x - a->x;
            int here = fabs(dx) < ap.len / 2 + 500;
            snprintf(buf, sizeof buf, "%s %s %s %s  %s", here ? "AT" : dx < 0 ? "<<" : ">>", ap.code, ap.name, here ? "" : d,
                     airport_size_name(ap.size));
            gfx_panel(10, SCREEN_H - 48, 520, 38);
            gfx_text(22, SCREEN_H - 38, 16, here ? C_GOOD : C_TEXT, buf);
        }
    }
    draw_money();
    draw_buttons(game_can_walk());
    if (G.set.show_fps) { snprintf(buf, sizeof buf, "%d fps", (int)(G.fps + 0.5f)); gfx_text(SCREEN_W - 70, 120, 14, C_DIM, buf); }
}

static void hud_walk(void)
{
    char buf[96];
    Airport ap;
    if (airport_at(G.walk_x, &ap)) {
        gfx_panel(10, 10, 420, 52);
        gfx_text(22, 16, 20, C_TEXT, ap.name);
        snprintf(buf, sizeof buf, "%s  %s  fuel $%.2f/kg", ap.code, airport_size_name(ap.size), fuel_price(&ap));
        gfx_text(22, 40, 15, C_DIM, buf);
    }
    float h = env_hour(&G.env);
    snprintf(buf, sizeof buf, "Day %d  %02d:%02d  %s", env_day(&G.env) + 1, (int)h, (int)((h - (int)h) * 60), env_weather_name(&G.env, G.walk_x));
    gfx_panel(SCREEN_W - 330, 10, 320, 30);
    gfx_text(SCREEN_W - 318, 16, 15, C_DIM, buf);
    if (G.walk_prompt[0]) {
        float w = gfx_text_width(22, G.walk_prompt) + 40;
        gfx_rect(SCREEN_W / 2 - w / 2, 92, w, 38, RGBA(8, 14, 24, 200));
        gfx_text_c(SCREEN_W / 2, 100, 22, C_ACC, G.walk_prompt);
    }
    gfx_text(14, SCREEN_H - 136, 14, RGBA(255, 255, 255, 170), "Move: left stick   Run: hold R   Jump: circle   Use: X");
    draw_job_line(SCREEN_H - 94);
    draw_money();
    draw_buttons(0);
}

static void hud_cabin(void)
{
    const Aircraft *a = &G.ac;
    char b1[32], b2[32], buf[96];
    gfx_panel(10, 10, 420, 52);
    fmt_alt(b2, sizeof b2, (float)a->y);
    fmt_speed(b1, sizeof b1, a->ias);
    snprintf(buf, sizeof buf, "%s  %s   %s", b2, b1, a->ap_on ? "AUTOPILOT ON" : "AUTOPILOT OFF!");
    gfx_text(22, 16, 18, a->ap_on ? C_TEXT : C_BAD, buf);
    snprintf(buf, sizeof buf, "Fuel %d%%   %s%s", (int)(a->fuel / PLANES[a->type].fuel_max * 100), env_weather_name(&G.env, a->x),
             G.tc_idx ? "" : "   SELECT: speed up time");
    gfx_text(22, 40, 15, C_DIM, buf);
    if (G.tc_idx > 0) { snprintf(buf, sizeof buf, "TIME x%d", (int)game_tc()); gfx_text(330, 40, 15, C_WARN, buf); }
    if (G.walk_prompt[0]) {
        float w = gfx_text_width(22, G.walk_prompt) + 40;
        gfx_rect(SCREEN_W / 2 - w / 2, 92, w, 38, RGBA(8, 14, 24, 200));
        gfx_text_c(SCREEN_W / 2, 100, 22, C_ACC, G.walk_prompt);
    }
    draw_job_line(SCREEN_H - 94);
    draw_money();
    draw_buttons(0);
}

void ui_hud(void)
{
    switch (G.mode) {
    case M_FLY: hud_fly(); break;
    case M_WALK: hud_walk(); break;
    case M_CABIN: hud_cabin(); break;
    default: break;
    }
    if (G.mode == M_FLY || G.mode == M_WALK || G.mode == M_CABIN) draw_toasts(150, 34);
}

/* ------------------------------------------------------------------ menus */

static int settings_from = M_TITLE;
static int help_from = M_TITLE;

int ui_in_title_menus(void)
{
    return G.mode == M_TITLE || G.mode == M_CONFIRM_NEW ||
           (G.mode == M_SETTINGS && settings_from == M_TITLE) || (G.mode == M_HELP && help_from == M_TITLE);
}

typedef struct { int id; char label[64]; int enabled; } Item;

static void menu_box(float x, float y, float w, float h, const char *title)
{
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, RGBA(0, 0, 0, 110));
    gfx_panel(x, y, w, h);
    gfx_rect(x, y, w, 40, RGBA(30, 70, 110, 200));
    gfx_text(x + 18, y + 9, 22, C_TEXT, title);
}

static void draw_items(const Item *it, int n, int cursor, float x, float y, float w, float rowh)
{
    for (int i = 0; i < n; i++) {
        float ry = y + i * rowh;
        if (i == cursor) gfx_rect(x, ry, w, rowh - 4, RGBA(80, 160, 230, 110));
        gfx_text(x + 14, ry + (rowh - 4) / 2 - 10, 20, it[i].enabled ? C_TEXT : RGBA(140, 150, 160, 160), it[i].label);
    }
}

static int move_cursor(const Input *in, int cur, int n)
{
    if (n <= 0) return 0;
    int before = cur;
    static float hold = 0;
    if (in->pressed & BTN_UP) cur--;
    if (in->pressed & BTN_DOWN) cur++;
    if (in->ly < -0.6f || in->ly > 0.6f) {
        hold += 1.0f / 60.0f;
        if (hold > 0.18f) { cur += in->ly < 0 ? -1 : 1; hold = 0; }
    } else hold = 0.2f;
    if (in->tapped) {
        /* rows start at y = 150 with 44 px each in the standard menus */
        (void)0;
    }
    if (cur < 0) cur = n - 1;
    if (cur >= n) cur = 0;
    if (cur != before) audio_play(SND_CLICK, 0.5f, 1.0f);
    return cur;
}

/* ---- title ---- */

enum { T_CONTINUE, T_NEW, T_SETTINGS, T_HELP };

static int title_items(Item *it)
{
    int n = 0;
    if (G.has_save) { it[n].id = T_CONTINUE; strcpy(it[n].label, "Continue"); it[n++].enabled = 1; }
    it[n].id = T_NEW; strcpy(it[n].label, "New game"); it[n++].enabled = 1;
    it[n].id = T_SETTINGS; strcpy(it[n].label, "Settings"); it[n++].enabled = 1;
    it[n].id = T_HELP; strcpy(it[n].label, "Controls"); it[n++].enabled = 1;
    return n;
}

static void title_draw(void)
{
    gfx_rect_vgrad(0, 0, SCREEN_W, 170, RGBA(0, 0, 0, 150), RGBA(0, 0, 0, 0));
    gfx_text_c(SCREEN_W / 2, 40, 64, RGB(255, 255, 255), "FS2D");
    gfx_text_c(SCREEN_W / 2, 112, 22, RGB(200, 230, 255), "OPEN SKIES  -  a side-on flight simulator");
    Item it[6];
    int n = title_items(it);
    gfx_panel(SCREEN_W / 2 - 160, 300, 320, n * 44 + 20);
    draw_items(it, n, G.title_cursor, SCREEN_W / 2 - 150, 310, 300, 44);
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 30, 14, RGBA(255, 255, 255, 170), "X: choose   up/down: move   v" GAME_VERSION);
}

static void title_input(const Input *in)
{
    Item it[6];
    int n = title_items(it);
    G.title_cursor = move_cursor(in, G.title_cursor, n);
    if (in->tapped) {
        for (int i = 0; i < n; i++) if (in->ty >= 310 + i * 44 && in->ty < 354 + i * 44 && fabsf(in->tx - SCREEN_W / 2) < 160) { G.title_cursor = i; goto choose; }
    }
    if (!(in->pressed & BTN_CROSS)) return;
choose:
    switch (it[G.title_cursor].id) {
    case T_CONTINUE: if (!game_load()) toast(C_BAD, "Could not load the save"); break;
    case T_NEW: if (G.has_save) { G.mode = M_CONFIRM_NEW; G.cursor = 1; } else game_new(); break;
    case T_SETTINGS: settings_from = M_TITLE; G.mode = M_SETTINGS; G.cursor = 0; break;
    case T_HELP: help_from = M_TITLE; G.mode = M_HELP; break;
    }
}

/* ---- pause ---- */

enum { P_RESUME, P_JOBS, P_FUEL, P_HANGAR, P_WALK, P_MAP, P_SETTINGS, P_HELP, P_SAVE, P_TITLE };

static int pause_items(Item *it)
{
    int n = 0;
    Airport ap;
    int at = game_at_airport(&ap);
    #define ADD(ID, TXT, EN) do { it[n].id = ID; snprintf(it[n].label, sizeof it[n].label, "%s", TXT); it[n++].enabled = EN; } while (0)
    ADD(P_RESUME, "Resume", 1);
    if (at) {
        ADD(P_JOBS, "Job board", 1);
        ADD(P_FUEL, "Refuel", 1);
        ADD(P_HANGAR, "Hangar - change plane", 1);
    }
    if (G.back_mode == M_FLY && game_can_walk()) ADD(P_WALK, G.ac.on_ground ? "Get out and walk" : "Walk around the cabin", 1);
    if (G.back_mode == M_WALK || G.back_mode == M_CABIN) ADD(P_WALK, "Back to the cockpit", 1);
    ADD(P_MAP, "World map", 1);
    ADD(P_SETTINGS, "Settings", 1);
    ADD(P_HELP, "Controls", 1);
    ADD(P_SAVE, "Save game", !G.ac.crashed);
    ADD(P_TITLE, "Save and quit to title", 1);
    #undef ADD
    return n;
}

static void pause_draw(void)
{
    Item it[12];
    int n = pause_items(it);
    float h = 60 + n * 40;
    menu_box(SCREEN_W / 2 - 200, SCREEN_H / 2 - h / 2, 400, h, "Paused");
    draw_items(it, n, G.cursor, SCREEN_W / 2 - 190, SCREEN_H / 2 - h / 2 + 50, 380, 40);
}

static void pause_input(const Input *in)
{
    Item it[12];
    int n = pause_items(it);
    G.cursor = move_cursor(in, G.cursor, n);
    if ((in->pressed & (BTN_CIRCLE | BTN_START))) { G.mode = G.back_mode; return; }
    float h = 60 + n * 40, top = SCREEN_H / 2 - h / 2 + 50;
    int chosen = -1;
    if (in->tapped) for (int i = 0; i < n; i++) if (in->ty >= top + i * 40 && in->ty < top + i * 40 + 40 && fabsf(in->tx - SCREEN_W / 2) < 200) chosen = i;
    if (in->pressed & BTN_CROSS) chosen = G.cursor;
    if (chosen < 0) return;
    G.cursor = chosen;
    Airport ap;
    switch (it[chosen].id) {
    case P_RESUME: G.mode = G.back_mode; break;
    case P_JOBS: if (game_at_airport(&ap)) game_make_board(&ap); G.mode = M_JOBS; G.cursor2 = 0; break;
    case P_FUEL: G.mode = M_FUEL; G.fuel_choice = 3; break;
    case P_HANGAR: G.mode = M_HANGAR; G.cursor2 = G.ac.type; break;
    case P_WALK:
        if (G.back_mode == M_WALK || G.back_mode == M_CABIN) { G.mode = M_FLY; }
        else {
            const PlaneSpec *s = &PLANES[G.ac.type];
            if (G.ac.on_ground) {
                G.mode = M_WALK; G.walk_x = G.ac.x - G.ac.dir * s->length * 0.1f; G.walk_face = -G.ac.dir;
                G.walk_jump = 0; G.walk_vy = 0; G.ac.throttle = 0;
            } else { G.mode = M_CABIN; G.cabin_x = plane_cockpit_x(s) - 0.9f; }
        }
        break;
    case P_MAP: G.mode = M_MAP; G.map_center = G.ac.x; break;
    case P_SETTINGS: settings_from = M_PAUSE; G.mode = M_SETTINGS; G.cursor2 = 0; break;
    case P_HELP: help_from = M_PAUSE; G.mode = M_HELP; break;
    case P_SAVE: game_save(); toast(C_GOOD, "Game saved"); G.mode = G.back_mode; break;
    case P_TITLE: game_enter_title(); break;
    }
}

/* the screens below can be opened from the pause menu or while walking; O goes back */
static void back_from_sub(void)
{
    if (G.back_mode == M_WALK) G.mode = M_WALK;
    else { G.mode = M_PAUSE; }
}

/* ---- jobs ---- */

static const char *kind_name(int k) { return k == JOB_PAX ? "Passengers" : k == JOB_MAIL ? "Mail" : "Cargo"; }

static void jobs_draw(void)
{
    menu_box(40, 30, SCREEN_W - 80, SCREEN_H - 60, "Job board");
    Airport ap;
    char buf[160], d[32], m[32];
    if (game_at_airport(&ap)) { snprintf(buf, sizeof buf, "%s  -  %s", ap.code, ap.name); gfx_text_r(SCREEN_W - 60, 39, 16, C_DIM, buf); }
    float y = 80;
    if (G.job.active) {
        snprintf(buf, sizeof buf, "Current job: %s to %s %s (%.0f km). Triangle: cancel it.", kind_name(G.job.kind), G.job.to_code, G.job.to_name, G.job.dist_km);
        gfx_text(60, y, 16, C_WARN, buf);
        y += 26;
    }
    if (G.board_n == 0) gfx_text(60, y + 10, 18, C_DIM, "No jobs here today. Try another airport, or come back tomorrow.");
    for (int i = 0; i < G.board_n; i++) {
        const Job *j = &G.board[i];
        float ry = y + i * 60;
        if (i == G.cursor2) gfx_rect(50, ry - 2, SCREEN_W - 100, 56, RGBA(80, 160, 230, 100));
        char load[48], why[48];
        if (j->kind == JOB_PAX) snprintf(load, sizeof load, "%d passenger%s", j->pax, j->pax == 1 ? "" : "s");
        else snprintf(load, sizeof load, "%d kg %s", (int)j->cargo_kg, j->kind == JOB_MAIL ? "of mail" : "of cargo");
        fmt_dist(d, sizeof d, j->dist_km * 1000.0);
        fmt_money(m, sizeof m, j->reward);
        snprintf(buf, sizeof buf, "%s %s  %s %s  (%s)", j->to_x < G.ac.x ? "<<" : ">>", j->to_code, j->to_name, d, load);
        gfx_text(62, ry + 4, 18, C_TEXT, buf);
        int ok = job_check(j, G.ac.type, why, sizeof why);
        snprintf(buf, sizeof buf, "Pays %s  +%d pts   Suits: %s", m, j->points, PLANES[j->plane_tier].name);
        gfx_text(62, ry + 28, 15, C_ACC, buf);
        gfx_text_r(SCREEN_W - 64, ry + 28, 15, ok ? (strcmp(why, "Ready") == 0 ? C_GOOD : C_WARN) : C_BAD, why);
    }
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 58, 15, C_DIM, "X: take job   Triangle: cancel current job   O: back");
}

static void jobs_input(const Input *in)
{
    G.cursor2 = move_cursor(in, G.cursor2, G.board_n);
    if (in->pressed & BTN_CIRCLE) { back_from_sub(); return; }
    if (in->pressed & BTN_TRIANGLE) game_cancel_job();
    float y = G.job.active ? 106 : 80;
    if (in->tapped) for (int i = 0; i < G.board_n; i++) if (in->ty >= y + i * 60 && in->ty < y + i * 60 + 56) { if (G.cursor2 == i) game_accept_job(i); G.cursor2 = i; return; }
    if (in->pressed & BTN_CROSS) game_accept_job(G.cursor2);
}

/* ---- fuel ---- */

static void fuel_draw(void)
{
    menu_box(SCREEN_W / 2 - 260, 90, 520, 340, "Refuel");
    Airport ap;
    if (!game_at_airport(&ap)) return;
    const PlaneSpec *s = &PLANES[G.ac.type];
    char buf[96], m[32];
    float price = fuel_price(&ap);
    snprintf(buf, sizeof buf, "%s: %d / %d kg   price $%.2f per kg", s->name, (int)G.ac.fuel, (int)s->fuel_max, price);
    gfx_text(SCREEN_W / 2 - 240, 146, 17, C_TEXT, buf);
    float x = SCREEN_W / 2 - 240, y = 180, w = 480;
    gfx_rect(x, y, w, 26, RGBA(255, 255, 255, 30));
    gfx_rect(x, y, w * G.ac.fuel / s->fuel_max, 26, C_GOOD);
    static const float opt[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    for (int i = 0; i < 4; i++) {
        float bx = x + i * 122, by = 230;
        float add = s->fuel_max * opt[i] - G.ac.fuel;
        int cost = add > 0 ? (int)ceilf(add * price) : 0;
        if (i == G.fuel_choice) gfx_rect(bx, by, 112, 80, RGBA(80, 160, 230, 120));
        gfx_frame(bx, by, 112, 80, 2, RGBA(120, 200, 255, 150));
        snprintf(buf, sizeof buf, "%d%%", (int)(opt[i] * 100));
        gfx_text_c(bx + 56, by + 10, 24, C_TEXT, buf);
        fmt_money(m, sizeof m, cost);
        gfx_text_c(bx + 56, by + 48, 16, cost ? C_ACC : C_DIM, cost ? m : "full");
        gfx_line(x + w * opt[i], y - 4, x + w * opt[i], y + 30, 2, RGBA(255, 255, 255, 120));
    }
    fmt_money(m, sizeof m, G.money);
    snprintf(buf, sizeof buf, "You have %s", m);
    gfx_text(SCREEN_W / 2 - 240, 330, 17, G.money < 0 ? C_BAD : C_GOOD, buf);
    snprintf(buf, sizeof buf, "Full tanks fly about %d km in the %s.", (int)s->range_km, s->name);
    gfx_text(SCREEN_W / 2 - 240, 356, 15, C_DIM, buf);
    gfx_text_c(SCREEN_W / 2, 396, 15, C_DIM, "left/right: choose   X: buy fuel   O: back");
}

static void fuel_input(const Input *in)
{
    if (in->pressed & BTN_LEFT) G.fuel_choice = (G.fuel_choice + 3) % 4;
    if (in->pressed & BTN_RIGHT) G.fuel_choice = (G.fuel_choice + 1) % 4;
    if (in->pressed & BTN_CIRCLE) { back_from_sub(); return; }
    static const float opt[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    if (in->tapped && in->ty >= 230 && in->ty <= 310) {
        int i = (int)((in->tx - (SCREEN_W / 2 - 240)) / 122);
        if (i >= 0 && i < 4) { G.fuel_choice = i; game_refuel(opt[i]); }
    }
    if (in->pressed & BTN_CROSS) game_refuel(opt[G.fuel_choice]);
}

/* ---- hangar ---- */

static void hangar_draw(void)
{
    menu_box(30, 20, SCREEN_W - 60, SCREEN_H - 40, "Hangar");
    Airport ap;
    int at = game_at_airport(&ap);
    char buf[160];
    for (int i = 0; i < NUM_PLANES; i++) {
        const PlaneSpec *s = &PLANES[i];
        float y = 70 + i * 62;
        if (i == G.cursor2) gfx_rect(40, y - 2, SCREEN_W - 80, 58, RGBA(80, 160, 230, 100));
        int have = (G.unlocked >> i) & 1;
        /* little side view */
        PlaneXf xf = {110, y + 30, 120.0f / s->length * 0.55f, 0, 1};
        PlaneLook look = {1, 0, 0, 0, 0, 0, have ? 1.0f : 0.25f, 0, 0};
        plane_draw(s, &xf, &look);
        snprintf(buf, sizeof buf, "%s%s", s->name, i == G.ac.type ? "  (flying now)" : "");
        gfx_text(190, y + 1, 19, have ? C_TEXT : C_DIM, buf);
        gfx_text(190, y + 23, 13, have ? C_ACC : C_DIM, s->role);
        snprintf(buf, sizeof buf, "%d seats   %d kg cargo   %d km range   needs %d m of runway", s->seats, (int)s->payload_max, (int)s->range_km, (int)s->runway_need);
        gfx_text(190, y + 40, 13, C_DIM, buf);
        const char *st;
        u32 sc;
        char need[48];
        if (!have) { snprintf(need, sizeof need, "Locked: %d / %d pts", G.points, s->unlock_points); st = need; sc = C_BAD; }
        else if (at && s->runway_need > ap.len) { st = "Runway too short here"; sc = C_WARN; }
        else { st = "Ready"; sc = C_GOOD; }
        gfx_text_r(SCREEN_W - 54, y + 4, 16, sc, st);
    }
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 44, 15, C_DIM, "X: fly this plane   O: back   Deliver jobs to earn points and unlock planes");
}

static void hangar_input(const Input *in)
{
    G.cursor2 = move_cursor(in, G.cursor2, NUM_PLANES);
    if (in->pressed & BTN_CIRCLE) { back_from_sub(); return; }
    if (in->tapped) for (int i = 0; i < NUM_PLANES; i++) if (in->ty >= 68 + i * 62 && in->ty < 126 + i * 62) { if (G.cursor2 == i && game_switch_plane(i)) back_from_sub(); G.cursor2 = i; return; }
    if ((in->pressed & BTN_CROSS) && game_switch_plane(G.cursor2)) back_from_sub();
}

/* ---- map ---- */

static const double MAP_SPAN[4] = {120000, 600000, 2500000, 10000000};

static void map_draw(void)
{
    menu_box(20, 20, SCREEN_W - 40, SCREEN_H - 40, "World map");
    double span = MAP_SPAN[G.map_zoom];
    double left = G.map_center - span / 2;
    float x0 = 40, x1 = SCREEN_W - 40, base = 330;
    float w = x1 - x0;
    char buf[96];
    snprintf(buf, sizeof buf, "showing %d km", (int)(span / 1000));
    gfx_text_r(SCREEN_W - 40, 29, 16, C_DIM, buf);
    gfx_rect(x0, 70, w, 300, RGBA(20, 50, 90, 200));
    for (float px = x0; px < x1; px += 3) {
        double wx = left + (px - x0) / w * span;
        double h = world_height(wx);
        if (h > 0) {
            float hh = (float)(h / 3500.0 * 120.0) + 4;
            u32 c = h > 2500 ? RGB(230, 230, 235) : h > 1200 ? RGB(140, 120, 95) : RGB(80, 150, 70);
            gfx_rect(px, base - hh, 3, hh, c);
        } else {
            float d = (float)(-h / 3000.0 * 40.0);
            gfx_rect(px, base, 3, d + 2, RGB(25, 70, 130));
        }
    }
    gfx_rect(x0, base, w, 1, RGBA(255, 255, 255, 60));
    int64_t c0 = world_cell(left), c1 = world_cell(left + span);
    int stride = (int)((c1 - c0) / 300) + 1;
    for (int64_t c = c0; c <= c1; c += stride) {
        Airport ap;
        if (!airport_in_cell(c, &ap)) continue;
        float px = (float)(x0 + (ap.x - left) / span * w);
        float hh = (float)(ap.elev / 3500.0 * 120.0) + 4;
        u32 col = ap.size == AP_INTERNATIONAL ? RGB(255, 120, 220) : ap.size == AP_REGIONAL ? RGB(255, 220, 90) : RGB(220, 220, 220);
        int big = ap.size + 2;
        gfx_rect(px - big / 2.0f, base - hh - 14, (float)big, 12, col);
        if (span <= 600000 || (span <= 2500000 && ap.size == AP_INTERNATIONAL)) {
            gfx_text_c(px, base - hh - 32 - (int)(c & 1) * 16, 12, col, ap.code);
        }
        if (G.job.active && ap.cell == G.job.to_cell) gfx_ring(px, base - hh - 8, 10, 3, C_GOOD);
    }
    if (G.job.active && (G.job.to_x < left || G.job.to_x > left + span)) {
        gfx_text(G.job.to_x < left ? x0 + 6 : x1 - 150, 80, 15, C_GOOD, G.job.to_x < left ? "<< destination" : "destination >>");
    }
    float ppx = (float)(x0 + (G.ac.x - left) / span * w);
    if (ppx >= x0 && ppx <= x1) {
        float py = 100;
        gfx_tri(ppx - 8, py, ppx + 8, py, ppx, py + 14, RGB(120, 220, 255));
        gfx_line(ppx, py + 14, ppx, base, 1, RGBA(120, 220, 255, 120));
        gfx_text_c(ppx, py - 18, 14, RGB(120, 220, 255), "YOU");
    }
    float ly = 390;
    gfx_rect(50, ly, 10, 10, RGB(220, 220, 220)); gfx_text(66, ly - 3, 14, C_DIM, "grass strip");
    gfx_rect(200, ly, 10, 10, RGB(255, 220, 90)); gfx_text(216, ly - 3, 14, C_DIM, "regional");
    gfx_rect(340, ly, 10, 10, RGB(255, 120, 220)); gfx_text(356, ly - 3, 14, C_DIM, "international (big jets)");
    gfx_ring(660, ly + 5, 7, 2, C_GOOD); gfx_text(674, ly - 3, 14, C_DIM, "your job");
    Airport near;
    if (airport_nearest(G.ac.x, 40, &near)) {
        char d[32];
        fmt_dist(d, sizeof d, near.x - G.ac.x);
        snprintf(buf, sizeof buf, "Nearest airport: %s %s, %s %s", near.code, near.name, d, near.x < G.ac.x ? "left" : "right");
        gfx_text(50, 420, 16, C_TEXT, buf);
    }
    snprintf(buf, sizeof buf, "Your %s: about %d km of fuel left", PLANES[G.ac.type].name, (int)ac_range_km(&G.ac));
    gfx_text(50, 444, 16, C_TEXT, buf);
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 48, 15, C_DIM, "left/right: scroll   up/down: zoom   O: back");
}

static void map_input(const Input *in)
{
    double span = MAP_SPAN[G.map_zoom];
    float mv = in->lx;
    if (fabsf(mv) < 0.2f) mv = 0;
    if (in->held & BTN_LEFT) mv = -1;
    if (in->held & BTN_RIGHT) mv = 1;
    G.map_center += mv * span * 0.5 / 60.0;
    if ((in->pressed & BTN_UP) && G.map_zoom > 0) G.map_zoom--;
    if ((in->pressed & BTN_DOWN) && G.map_zoom < 3) G.map_zoom++;
    if (in->pressed & BTN_TRIANGLE) G.map_center = G.ac.x;
    if (in->pressed & (BTN_CIRCLE | BTN_START)) {
        if (G.back_mode == M_FLY || G.back_mode == M_WALK) { G.mode = G.back_mode; }
        else G.mode = M_PAUSE;
    }
}

/* ---- settings ---- */

#define NUM_SETTINGS 15

static void setting_text(int i, char *name, char *val, int n)
{
    static const char *lmh[] = {"Low", "Medium", "High"};
    static const char *ofm[] = {"Off", "Few", "Many"};
    static const char *olh[] = {"Off", "Light", "Heavy"};
    static const char *onoff[] = {"Off", "On"};
    static const char *days[] = {"12 minutes", "24 minutes", "48 minutes", "96 minutes"};
    Settings *s = &G.set;
    switch (i) {
    case 0: strcpy(name, "Terrain detail"); snprintf(val, n, "%s", lmh[s->terrain_detail]); break;
    case 1: strcpy(name, "Clouds"); snprintf(val, n, "%s", ofm[s->clouds]); break;
    case 2: strcpy(name, "Rain effect"); snprintf(val, n, "%s", olh[s->rain_fx]); break;
    case 3: strcpy(name, "Stars at night"); snprintf(val, n, "%s", onoff[s->stars]); break;
    case 4: strcpy(name, "City lights"); snprintf(val, n, "%s", onoff[s->city_lights]); break;
    case 5: strcpy(name, "Trees and far hills"); snprintf(val, n, "%s", onoff[s->scenery]); break;
    case 6: strcpy(name, "Weather"); snprintf(val, n, "%s", env_mode_name(s->weather)); break;
    case 7: strcpy(name, "Length of a day"); snprintf(val, n, "%s", days[s->day_len]); break;
    case 8: strcpy(name, "Units"); snprintf(val, n, "%s", s->units ? "km/h and metres" : "knots and feet"); break;
    case 9: strcpy(name, "Pitch control"); snprintf(val, n, "%s", s->invert_pitch ? "Push up to climb" : "Pull back to climb"); break;
    case 10: strcpy(name, "Instruments"); snprintf(val, n, "%s", s->hud ? "Minimal" : "Full"); break;
    case 11: strcpy(name, "Show FPS"); snprintf(val, n, "%s", onoff[s->show_fps]); break;
    case 12: strcpy(name, "Sound effects volume"); if (s->sound_vol) snprintf(val, n, "%d", s->sound_vol); else snprintf(val, n, "Off"); break;
    case 13: strcpy(name, "Music volume"); if (s->music_vol) snprintf(val, n, "%d", s->music_vol); else snprintf(val, n, "Off"); break;
    default: strcpy(name, "Back"); val[0] = 0; break;
    }
}

static void setting_change(int i, int d)
{
    Settings *s = &G.set;
    #define CYC(v, n) v = ((v) + d + (n)) % (n)
    switch (i) {
    case 0: CYC(s->terrain_detail, 3); break;
    case 1: CYC(s->clouds, 3); break;
    case 2: CYC(s->rain_fx, 3); break;
    case 3: CYC(s->stars, 2); break;
    case 4: CYC(s->city_lights, 2); break;
    case 5: CYC(s->scenery, 2); break;
    case 6: CYC(s->weather, WX_COUNT); break;
    case 7: CYC(s->day_len, 4); break;
    case 8: CYC(s->units, 2); break;
    case 9: CYC(s->invert_pitch, 2); break;
    case 10: CYC(s->hud, 2); break;
    case 11: CYC(s->show_fps, 2); break;
    case 12: s->sound_vol += d; if (s->sound_vol < 0) s->sound_vol = 0; if (s->sound_vol > 10) s->sound_vol = 10; break;
    case 13: s->music_vol += d; if (s->music_vol < 0) s->music_vol = 0; if (s->music_vol > 10) s->music_vol = 10; break;
    }
    #undef CYC
    audio_volumes(s->sound_vol / 10.0f, s->music_vol / 10.0f);
    audio_play(SND_CLICK, 0.5f, 1.1f);
}

static void settings_draw(void)
{
    menu_box(SCREEN_W / 2 - 300, 22, 600, SCREEN_H - 44, "Settings");
    gfx_text(SCREEN_W / 2 - 280, 66, 14, C_DIM, "Graphics: lower settings run smoother on the Vita.");
    for (int i = 0; i < NUM_SETTINGS; i++) {
        char name[48], val[48];
        setting_text(i, name, val, sizeof val);
        float y = 86 + i * 26;
        if (i == G.cursor2) gfx_rect(SCREEN_W / 2 - 290, y - 2, 580, 25, RGBA(80, 160, 230, 110));
        gfx_text(SCREEN_W / 2 - 276, y + 3, 17, C_TEXT, name);
        if (val[0]) {
            char v2[64];
            snprintf(v2, sizeof v2, "<  %s  >", val);
            gfx_text_r(SCREEN_W / 2 + 276, y + 3, 17, C_ACC, v2);
        }
    }
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 50, 15, C_DIM, "up/down: choose   left/right: change   O: back");
}

static void settings_input(const Input *in)
{
    G.cursor2 = move_cursor(in, G.cursor2, NUM_SETTINGS);
    if (in->pressed & BTN_LEFT) setting_change(G.cursor2, -1);
    if ((in->pressed & BTN_RIGHT) || ((in->pressed & BTN_CROSS) && G.cursor2 < NUM_SETTINGS - 1)) setting_change(G.cursor2, 1);
    if (in->tapped) for (int i = 0; i < NUM_SETTINGS; i++) if (in->ty >= 84 + i * 26 && in->ty < 110 + i * 26) {
        if (i == NUM_SETTINGS - 1) goto back;
        if (G.cursor2 == i) setting_change(i, in->tx < SCREEN_W / 2 ? -1 : 1);
        G.cursor2 = i;
    }
    if ((in->pressed & BTN_CIRCLE) || ((in->pressed & BTN_CROSS) && G.cursor2 == NUM_SETTINGS - 1)) goto back;
    return;
back:
    settings_save();
    G.env.mode = G.set.weather;
    G.mode = settings_from;
}

/* ---- help ---- */

static void help_draw(void)
{
    menu_box(30, 20, SCREEN_W - 60, SCREEN_H - 40, "Controls");
    static const char *lines[] = {
        "FLYING",
        "Left stick: pull back to raise the nose, push to lower it (or D-pad up/down)",
        "R / L: more / less power      X (hold): brakes on the ground",
        "Square: flaps (extra lift for take-off and landing)      Circle: landing gear",
        "D-pad left/right, or flick the right stick: turn around",
        "Right stick up/down: zoom      START: menu",
        "Triangle: autopilot. Then D-pad up/down sets height, left/right sets speed",
        "SELECT: speed up time (only with the autopilot on, well above the ground)",
        "HOW TO FLY",
        "Take-off: hold R for full power, flaps 1, gently pull back at take-off speed.",
        "Landing: flaps 3, gear down, low power, nose slightly up, touch down softly,",
        "then hold X to brake. Stop near the terminal end of the runway to park.",
        "WALKING  (tap WALK when stopped, or in an airliner on autopilot)",
        "Left stick: walk   R: run   Circle: jump   X: use what's in front of you",
        "",
        "Take jobs at the terminal and deliver them to earn points for bigger planes.",
        };
    for (unsigned i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        int head = !strchr(lines[i], ':') && lines[i][0] && lines[i][1] && lines[i][0] >= 'A' && lines[i][0] <= 'Z' && lines[i][1] >= 'A' && lines[i][1] <= 'Z';
        gfx_text(52, 70 + i * 25, head ? 18 : 15, head ? C_ACC : C_TEXT, lines[i]);
    }
    gfx_text_c(SCREEN_W / 2, SCREEN_H - 44, 15, C_DIM, "O: back");
}

/* ---- crash ---- */

static void crash_draw(void)
{
    menu_box(SCREEN_W / 2 - 280, 150, 560, 220, "Crashed!");
    gfx_text_c(SCREEN_W / 2, 210, 22, C_BAD, G.ac.crash_reason);
    char buf[128];
    Airport ap;
    if (airport_in_cell(G.home_cell, &ap)) snprintf(buf, sizeof buf, "Recover at %s", ap.name);
    else snprintf(buf, sizeof buf, "Recover at the last airport");
    gfx_text_c(SCREEN_W / 2, 256, 18, C_TEXT, buf);
    snprintf(buf, sizeof buf, "Repairs will cost $%d%s", repair_cost(), G.job.active ? " and the job is lost" : "");
    gfx_text_c(SCREEN_W / 2, 284, 16, C_DIM, buf);
    gfx_text_c(SCREEN_W / 2, 330, 18, C_ACC, "X: recover");
}

/* ---- confirm new game ---- */

static void confirm_draw(void)
{
    menu_box(SCREEN_W / 2 - 260, 180, 520, 180, "Start a new game?");
    gfx_text_c(SCREEN_W / 2, 236, 18, C_TEXT, "This replaces your saved game and makes a new world.");
    gfx_text_c(SCREEN_W / 2, 300, 18, C_ACC, "X: yes, start over      O: no");
}

/* ------------------------------------------------------------------ dispatch */

void ui_draw_mode(void)
{
    switch (G.mode) {
    case M_TITLE: title_draw(); break;
    case M_PAUSE: pause_draw(); break;
    case M_JOBS: jobs_draw(); break;
    case M_FUEL: fuel_draw(); break;
    case M_HANGAR: hangar_draw(); break;
    case M_MAP: map_draw(); break;
    case M_SETTINGS: settings_draw(); break;
    case M_HELP: help_draw(); break;
    case M_CRASH: crash_draw(); break;
    case M_CONFIRM_NEW: confirm_draw(); break;
    default: break;
    }
    /* in menus the messages go at the very bottom so they don't cover anything */
    if (G.mode != M_FLY && G.mode != M_WALK && G.mode != M_CABIN) draw_toasts(SCREEN_H - 34, -34);
}

void ui_input(const Input *in)
{
    switch (G.mode) {
    case M_TITLE: title_input(in); break;
    case M_PAUSE: pause_input(in); break;
    case M_JOBS: jobs_input(in); break;
    case M_FUEL: fuel_input(in); break;
    case M_HANGAR: hangar_input(in); break;
    case M_MAP: map_input(in); break;
    case M_SETTINGS: settings_input(in); break;
    case M_HELP: if (in->pressed & (BTN_CIRCLE | BTN_CROSS | BTN_START) || in->tapped) G.mode = help_from; break;
    case M_CRASH: if (in->pressed & BTN_CROSS || in->tapped) game_recover(); break;
    case M_CONFIRM_NEW:
        if (in->pressed & BTN_CROSS) game_new();
        else if (in->pressed & BTN_CIRCLE) G.mode = M_TITLE;
        break;
    default: break;
    }
}
