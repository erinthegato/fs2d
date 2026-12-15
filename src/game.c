/* game.c - game rules: flying controls, walking, jobs, unlocking planes, fuel, saving */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "game.h"
#include "audio.h"
#include "noise.h"

Game G;

static const int TC_LEVELS[] = {1, 2, 4, 8, 16, 32, 64};
#define TC_COUNT 7

enum { WT_NONE, WT_PLANE, WT_FUEL, WT_TERMINAL, WT_HANGAR };

/* ------------------------------------------------------------------ messages */

void toast(u32 col, const char *fmt, ...)
{
    for (int i = MAX_TOASTS - 1; i > 0; i--) G.toast[i] = G.toast[i - 1];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(G.toast[0].text, sizeof G.toast[0].text, fmt, ap);
    va_end(ap);
    G.toast[0].t = 4.0f;
    G.toast[0].col = col;
}

/* ------------------------------------------------------------------ settings and saving */

static void settings_default(Settings *s)
{
    memset(s, 0, sizeof *s);
    s->terrain_detail = 1;
    s->clouds = 2;
    s->rain_fx = 1;
    s->stars = 1;
    s->city_lights = 1;
    s->scenery = 1;
    s->day_len = 1;
    s->weather = WX_DYNAMIC;
    s->sound_vol = 8;
    s->music_vol = 6;
}

static void path(char *out, int n, const char *file)
{
    snprintf(out, n, "%s%s", plat_data_dir(), file);
}

void settings_save(void)
{
    char p[256];
    plat_make_data_dir();
    path(p, sizeof p, "settings.bin");
    FILE *f = fopen(p, "wb");
    if (!f) return;
    unsigned magic = SAVE_MAGIC;
    fwrite(&magic, sizeof magic, 1, f);
    fwrite(&G.set, sizeof G.set, 1, f);
    fclose(f);
}

static void settings_load(void)
{
    char p[256];
    settings_default(&G.set);
    path(p, sizeof p, "settings.bin");
    FILE *f = fopen(p, "rb");
    if (!f) return;
    unsigned magic = 0;
    Settings s;
    settings_default(&s);
    /* settings saved by an older version are shorter; the new ones keep their defaults */
    if (fread(&magic, sizeof magic, 1, f) == 1 && magic == SAVE_MAGIC &&
        fread(&s, 1, sizeof s, f) >= offsetof(Settings, sound_vol)) G.set = s;
    fclose(f);
}

typedef struct {
    unsigned magic, version;
    uint32_t seed;
    Aircraft ac;
    double env_time;
    int money, points, deliveries;
    unsigned unlocked;
    Job job;
    int64_t home_cell;
} SaveData;

void game_save(void)
{
    if (G.ac.crashed) return;
    char p[256];
    plat_make_data_dir();
    path(p, sizeof p, "save.bin");
    FILE *f = fopen(p, "wb");
    if (!f) { toast(RGB(255, 120, 100), "Could not save the game"); return; }
    SaveData d;
    memset(&d, 0, sizeof d);
    d.magic = SAVE_MAGIC; d.version = SAVE_VERSION; d.seed = G.seed; d.ac = G.ac;
    d.env_time = G.env.time; d.money = G.money; d.points = G.points; d.deliveries = G.deliveries;
    d.unlocked = G.unlocked; d.job = G.job; d.home_cell = G.home_cell;
    fwrite(&d, sizeof d, 1, f);
    fclose(f);
    G.has_save = 1;
}

static int read_save(SaveData *d)
{
    char p[256];
    path(p, sizeof p, "save.bin");
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    int ok = fread(d, sizeof *d, 1, f) == 1 && d->magic == SAVE_MAGIC && d->version == SAVE_VERSION;
    fclose(f);
    return ok;
}

int game_load(void)
{
    SaveData d;
    if (!read_save(&d)) return 0;
    G.seed = d.seed;
    world_set_seed(G.seed);
    G.ac = d.ac;
    env_init(&G.env, d.env_time);
    G.env.mode = G.set.weather;
    G.money = d.money; G.points = d.points; G.deliveries = d.deliveries;
    G.unlocked = d.unlocked | 1u; G.job = d.job; G.home_cell = d.home_cell;
    G.tc_idx = 0;
    G.mode = M_FLY;
    G.board_n = 0;
    G.zoom_user = 1;
    return 1;
}

/* ------------------------------------------------------------------ helpers */

static void open_pause(void)
{
    G.back_mode = G.mode;
    G.mode = M_PAUSE;
    G.cursor = 0;
}

float game_tc(void) { return (float)TC_LEVELS[G.tc_idx]; }

int game_at_airport(Airport *ap)
{
    if (!ac_stopped(&G.ac) || G.ac.crashed) return 0;
    return airport_at(G.ac.x, ap);
}

int game_can_walk(void)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    if (G.ac.crashed) return 0;
    if (ac_stopped(&G.ac)) return 1;
    return s->cabin && G.ac.ap_on && !G.ac.on_ground;
}

float fuel_price(const Airport *ap)
{
    float p = 1.0f + 0.5f * hashf(ap->cell, world_seed() ^ 0xF0E1u);
    if (ap->size == AP_STRIP) p += 0.25f;
    if (ap->island) p += 0.4f;
    return p;
}

int repair_cost(void)
{
    return (int)(250 + PLANES[G.ac.type].value * 0.0006f);
}

static float day_rate(void)
{
    static const float minutes[] = {12, 24, 48, 96};
    int i = G.set.day_len < 0 || G.set.day_len > 3 ? 1 : G.set.day_len;
    return 86400.0f / (minutes[i] * 60.0f);
}

static int best_unlocked(void)
{
    int b = 0;
    for (int i = 0; i < NUM_PLANES; i++) if (G.unlocked & (1u << i)) b = i;
    return b;
}

static void check_unlocks(void)
{
    for (int i = 0; i < NUM_PLANES; i++) {
        if (!(G.unlocked & (1u << i)) && G.points >= PLANES[i].unlock_points) {
            G.unlocked |= 1u << i;
            toast(RGB(255, 220, 80), "New plane unlocked: %s! Pick it at any hangar.", PLANES[i].name);
            G.unlock_flash = 1;
        }
    }
}

/* ------------------------------------------------------------------ starting, crashing */

static void place_at_airport(const Airport *ap, int type, float fuel_frac)
{
    ac_init(&G.ac, type, airport_parking_x(ap), 1);
    G.ac.fuel = PLANES[type].fuel_max * fuel_frac;
    G.ac.payload = 0;
    G.home_cell = ap->cell;
}

void game_new(void)
{
    G.seed = 0x5EED0000u ^ (uint32_t)(G.time_real * 1000.0f) ^ hash32((uint32_t)(G.time_real * 7919.0f));
    world_set_seed(G.seed);
    Airport ap;
    world_start_airport(&ap);
    place_at_airport(&ap, 0, 0.8f);
    env_init(&G.env, 8.0 * 3600.0);
    G.env.mode = G.set.weather;
    G.money = 600;
    G.points = 0;
    G.deliveries = 0;
    G.unlocked = 1;
    memset(&G.job, 0, sizeof G.job);
    G.tc_idx = 0;
    G.zoom_user = 1;
    G.board_n = 0;
    G.mode = M_FLY;
    toast(RGB(200, 230, 255), "Welcome to %s! Walk to the terminal for a job.", ap.name);
    game_save();
}

void game_recover(void)
{
    Airport ap;
    if (!airport_in_cell(G.home_cell, &ap)) world_start_airport(&ap);
    int type = G.ac.type;
    int cost = repair_cost();
    G.money -= cost;
    if (G.job.active) {
        toast(RGB(255, 150, 120), "The job was lost in the crash.");
        memset(&G.job, 0, sizeof G.job);
    }
    place_at_airport(&ap, type, 0.5f);
    toast(RGB(255, 200, 150), "Repairs cost $%d. You're back at %s.", cost, ap.name);
    G.tc_idx = 0;
    G.mode = M_FLY;
    game_save();
}

/* ------------------------------------------------------------------ jobs */

int job_check(const Job *j, int type, char *why, int why_len)
{
    const PlaneSpec *s = &PLANES[type];
    float weight = j->kind == JOB_PAX ? j->pax * 90.0f : j->cargo_kg;
    if (j->kind == JOB_PAX && j->pax > s->seats) { snprintf(why, why_len, "Needs %d seats", j->pax); return 0; }
    if (weight > s->payload_max) { snprintf(why, why_len, "Too heavy (%d kg)", (int)weight); return 0; }
    if (j->to_len < s->runway_need) { snprintf(why, why_len, "Runway there too short"); return 0; }
    if (j->dist_km > s->range_km * 0.9f) { snprintf(why, why_len, "Long trip: plan fuel stops"); return 1; }
    snprintf(why, why_len, "Ready");
    return 1;
}

static int pick_destination(const Airport *from, int tier, uint32_t h, Airport *out)
{
    const PlaneSpec *s = &PLANES[tier];
    double dmin = tier >= 3 ? 200000.0 : tier >= 2 ? 40000.0 : 12000.0;
    double dmax = s->range_km * 1000.0 * 0.7;
    if (dmax > 7000000.0) dmax = 7000000.0;
    if (dmax < dmin * 2) dmax = dmin * 2;
    int first_dir = (h & 1) ? 1 : -1;
    for (int pass = 0; pass < 2; pass++) {
        int dir = pass == 0 ? first_dir : -first_dir;
        Airport cand[12];
        int nc = 0;
        int max_cells = (int)(dmax / AIRPORT_CELL) + 2;
        if (max_cells > 420) max_cells = 420;
        for (int i = 1; i <= max_cells && nc < 12; i++) {
            Airport a;
            if (!airport_in_cell(from->cell + (int64_t)i * dir, &a)) continue;
            double d = fabs(a.x - from->x);
            if (d < dmin || d > dmax) continue;
            if (a.len < s->runway_need) continue;
            cand[nc++] = a;
        }
        if (nc > 0) {
            *out = cand[(h >> 4) % (unsigned)nc];
            return 1;
        }
    }
    return 0;
}

void game_make_board(const Airport *ap)
{
    int day = env_day(&G.env);
    if (G.board_n > 0 && G.board_cell == ap->cell && G.board_day == day) return;
    G.board_cell = ap->cell;
    G.board_day = day;
    G.board_n = 0;
    int best = best_unlocked();
    int top = best + 1 < NUM_PLANES ? best + 1 : best;
    for (int i = 0; i < BOARD_SIZE * 2 && G.board_n < BOARD_SIZE; i++) {
        uint32_t h = hash2((uint32_t)ap->cell * 31u + (uint32_t)day, world_seed() ^ (uint32_t)(i * 2654435761u));
        int tier;
        /* most jobs suit your best plane, some suit smaller ones, one hints at the next plane */
        unsigned r = h % 10;
        if (G.board_n == BOARD_SIZE - 1 && top > best) tier = top;
        else if (r < 6) tier = best;
        else tier = (int)((h >> 12) % (unsigned)(best + 1));
        while (tier > 0 && PLANES[tier].runway_need > ap->len) tier--;
        Airport dest;
        if (!pick_destination(ap, tier, h >> 3, &dest)) continue;
        const PlaneSpec *s = &PLANES[tier];
        Job *j = &G.board[G.board_n];
        memset(j, 0, sizeof *j);
        float f = ((h >> 20) & 255) / 255.0f;
        unsigned k = (h >> 9) % 10;
        if (s->seats > 0 && k < 5) {
            j->kind = JOB_PAX;
            j->pax = (int)(s->seats * (0.35f + 0.65f * f) + 0.5f);
            if (j->pax < 1) j->pax = 1;
            if (j->pax * 90.0f > s->payload_max) j->pax = (int)(s->payload_max / 90.0f);
        } else if (k < 7) {
            j->kind = JOB_MAIL;
            j->cargo_kg = floorf(s->payload_max * (0.15f + 0.2f * f));
        } else {
            j->kind = JOB_CARGO;
            j->cargo_kg = floorf(s->payload_max * (0.35f + 0.6f * f) / 5.0f) * 5.0f;
        }
        j->from_cell = ap->cell;
        j->to_cell = dest.cell;
        j->to_x = dest.x;
        j->to_len = (float)dest.len;
        snprintf(j->to_name, sizeof j->to_name, "%s", dest.name);
        snprintf(j->to_code, sizeof j->to_code, "%s", dest.code);
        snprintf(j->from_code, sizeof j->from_code, "%s", ap->code);
        j->dist_km = (float)(fabs(dest.x - ap->x) / 1000.0);
        float load = j->kind == JOB_PAX ? (float)j->pax : j->cargo_kg / 100.0f;
        float d = j->dist_km;
        j->points = (int)(5 + d * 0.05f + sqrtf(load) * d * 0.02f);
        j->reward = (int)(60 + d * (2.0f + load * 1.2f));
        if (j->kind == JOB_MAIL) j->reward = (int)(j->reward * 1.3f);
        j->plane_tier = tier;
        G.board_n++;
    }
}

void game_accept_job(int i)
{
    if (i < 0 || i >= G.board_n) return;
    if (G.job.active) { toast(RGB(255, 200, 120), "Finish or cancel your current job first."); return; }
    char why[48];
    if (!job_check(&G.board[i], G.ac.type, why, sizeof why)) { toast(RGB(255, 150, 120), "Can't take it: %s", why); return; }
    G.job = G.board[i];
    G.job.active = 1;
    G.ac.payload = G.job.kind == JOB_PAX ? G.job.pax * 90.0f : G.job.cargo_kg;
    for (int k = i; k < G.board_n - 1; k++) G.board[k] = G.board[k + 1];
    G.board_n--;
    if (G.job.kind == JOB_PAX) toast(RGB(150, 255, 170), "%d passenger%s boarded for %s.", G.job.pax, G.job.pax == 1 ? "" : "s", G.job.to_code);
    else toast(RGB(150, 255, 170), "%d kg loaded for %s.", (int)G.job.cargo_kg, G.job.to_code);
}

void game_cancel_job(void)
{
    if (!G.job.active) return;
    memset(&G.job, 0, sizeof G.job);
    G.ac.payload = 0;
    toast(RGB(255, 200, 120), "Job cancelled.");
}

static void check_delivery(void)
{
    Airport ap;
    if (!G.job.active || !game_at_airport(&ap)) return;
    if (ap.cell != G.job.to_cell) return;
    G.money += G.job.reward;
    G.points += G.job.points;
    G.deliveries++;
    toast(RGB(150, 255, 170), "Delivered to %s! +$%d  +%d points", ap.code, G.job.reward, G.job.points);
    audio_play(SND_CASH, 0.8f, 1.0f);
    memset(&G.job, 0, sizeof G.job);
    G.ac.payload = 0;
    check_unlocks();
    game_save();
}

void game_refuel(float to_frac)
{
    Airport ap;
    if (!game_at_airport(&ap)) return;
    const PlaneSpec *s = &PLANES[G.ac.type];
    float want = s->fuel_max * to_frac - G.ac.fuel;
    if (want <= 0.5f) { toast(RGB(200, 230, 255), "Tanks already have that much."); return; }
    float price = fuel_price(&ap);
    float afford = (G.money + 3000) / price;      /* you can go up to $3000 into debt for fuel */
    if (want > afford) want = afford;
    if (want <= 0.5f) { toast(RGB(255, 150, 120), "Not enough money for fuel."); return; }
    int cost = (int)ceilf(want * price);
    G.ac.fuel += want;
    G.money -= cost;
    G.ac.engine_on = 1;
    G.ac.fuel_out = 0;
    G.low_fuel_warned = 0;
    toast(RGB(150, 230, 255), "Added %d kg of fuel for $%d.", (int)want, cost);
}

int game_switch_plane(int type)
{
    Airport ap;
    if (!game_at_airport(&ap)) return 0;
    if (!(G.unlocked & (1u << type))) { toast(RGB(255, 150, 120), "Not unlocked yet."); return 0; }
    if (PLANES[type].runway_need > ap.len) { toast(RGB(255, 150, 120), "This runway is too short for the %s.", PLANES[type].name); return 0; }
    if (G.job.active) {
        char why[48];
        if (!job_check(&G.job, type, why, sizeof why)) { toast(RGB(255, 150, 120), "Your job won't fit: %s", why); return 0; }
    }
    float frac = G.ac.fuel / PLANES[G.ac.type].fuel_max;
    float payload = G.ac.payload;
    place_at_airport(&ap, type, frac);
    G.ac.payload = payload;
    toast(RGB(150, 255, 170), "Now flying the %s.", PLANES[type].name);
    game_save();
    return 1;
}

/* ------------------------------------------------------------------ flying */

static void tc_check(void)
{
    if (G.tc_idx == 0) return;
    const char *why = NULL;
    if (!G.ac.ap_on) why = "Time speed-up needs the autopilot on";
    else if (G.ac.on_ground) why = "Time speed-up is for cruising";
    else if (G.ac.agl < 150) why = "Too close to the ground for time speed-up";
    else if (G.ac.turn_t > 0) why = NULL;
    if (why) {
        G.tc_idx = 0;
        if (G.tc_msg_t <= 0) toast(RGB(255, 210, 120), "%s", why), G.tc_msg_t = 3;
    }
}

static void fly_input(const Input *in, float dt)
{
    Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    if (in->pressed & BTN_START) { open_pause(); return; }
    if (a->crashed) return;
    float stick = in->ly;
    if (fabsf(stick) < 0.12f) stick = 0;
    if (!a->ap_on) {
        if (in->held & BTN_UP) stick = -1;
        if (in->held & BTN_DOWN) stick = 1;
    }
    if (G.set.invert_pitch) stick = -stick;
    if (a->ap_on && fabsf(in->ly) > 0.6f) {
        ac_ap_engage(a, 0);
        toast(RGB(255, 210, 120), "Autopilot off");
    }
    G.stick = stick;

    if (in->held & BTN_R) a->throttle = fminf(1, a->throttle + dt * 0.6f);
    if (in->held & BTN_L) a->throttle = fmaxf(0, a->throttle - dt * 0.6f);
    if (a->ap_on && (in->held & (BTN_L | BTN_R))) a->ap_thr_i = a->throttle;
    a->brakes = (in->held & BTN_CROSS) != 0;

    if (in->pressed & BTN_SQUARE) {
        a->flaps = (a->flaps + 1) % 4;
        toast(RGB(200, 230, 255), "Flaps %d", a->flaps);
    }
    if ((in->pressed & BTN_CIRCLE) && s->retract) {
        a->gear_down = !a->gear_down;
        if (!a->gear_down && a->on_ground) a->gear_down = 1;
        else toast(RGB(200, 230, 255), "Gear %s", a->gear_down ? "down" : "up");
    }
    if (in->pressed & BTN_TRIANGLE) {
        if (a->ap_on) { ac_ap_engage(a, 0); toast(RGB(255, 210, 120), "Autopilot off"); }
        else if (a->on_ground) toast(RGB(255, 210, 120), "Take off first, then switch on the autopilot");
        else {
            if (a->ap_alt < 150) a->ap_alt = (float)a->y;
            ac_ap_engage(a, 1);
            toast(RGB(150, 255, 170), "Autopilot on");
        }
    }
    if (a->ap_on) {
        float alt_step = G.set.units ? 100.0f : 152.4f;
        if (in->pressed & BTN_UP) a->ap_alt += alt_step;
        if (in->pressed & BTN_DOWN) a->ap_alt = fmaxf(150, a->ap_alt - alt_step);
        if (in->pressed & BTN_RIGHT) a->ap_spd += 2.572f;
        if (in->pressed & BTN_LEFT) a->ap_spd = fmaxf(s->vr, a->ap_spd - 2.572f);
        if (a->ap_alt > 13500) a->ap_alt = 13500;
    } else {
        if ((in->pressed & BTN_LEFT) && a->dir > 0) ac_turn(a);
        if ((in->pressed & BTN_RIGHT) && a->dir < 0) ac_turn(a);
    }
    static int flick = 0;
    if (fabsf(in->rx) > 0.75f) {
        if (!flick && ((in->rx < 0 && a->dir > 0) || (in->rx > 0 && a->dir < 0))) ac_turn(a);
        flick = 1;
    } else if (fabsf(in->rx) < 0.3f) flick = 0;
    if (fabsf(in->ry) > 0.2f) {
        G.zoom_user *= expf(-in->ry * dt * 1.5f);
        if (G.zoom_user < 0.25f) G.zoom_user = 0.25f;
        if (G.zoom_user > 4.0f) G.zoom_user = 4.0f;
    }
    if (in->pressed & BTN_SELECT) {
        if (!a->ap_on) toast(RGB(255, 210, 120), "Switch on the autopilot (triangle) to speed up time");
        else if (a->on_ground || a->agl < 150) toast(RGB(255, 210, 120), "Climb higher to speed up time");
        else {
            G.tc_idx = (G.tc_idx + 1) % TC_COUNT;
            toast(RGB(200, 230, 255), "Time x%d", TC_LEVELS[G.tc_idx]);
        }
    }
    if (in->tapped) {
        int b = ui_hud_touch(in->tx, in->ty);
        if (b == 1) {
            if (game_can_walk()) goto walk;
            toast(RGB(255, 210, 120), "Stop the plane, or turn on the autopilot in an airliner, to walk");
        } else if (b == 2) { G.mode = M_MAP; G.map_center = G.ac.x; G.back_mode = M_FLY; }
        else if (b == 3) { open_pause(); }
    }
    return;
walk:
    if (a->on_ground) {
        G.mode = M_WALK;
        G.walk_x = a->x - a->dir * s->length * 0.1f;
        G.walk_face = -a->dir;
        G.walk_jump = 0; G.walk_vy = 0;
        a->throttle = 0;
    } else {
        G.mode = M_CABIN;
        G.cabin_x = plane_cockpit_x(s) - 0.9f;
        G.walk_face = -1;
    }
}

static void sim_run(float dt_real, float stick)
{
    float tc = game_tc();
    float total = dt_real * tc;
    int n = (int)ceilf(total / (1.0f / 60.0f));
    if (n < 1) n = 1;
    if (n > 200) n = 200;
    float h = total / n;
    for (int i = 0; i < n; i++) {
        ac_step(&G.ac, h, stick, &G.env);
        if (G.ac.touchdown) break;
        if (G.ac.crashed) break;
        if (G.tc_idx > 0) { tc_check(); if (G.tc_idx == 0) break; }
    }
    env_update(&G.env, total * day_rate(), dt_real, G.ac.x);
}

static void flight_events(void)
{
    Aircraft *a = &G.ac;
    if (a->touchdown) {
        float vs = -a->touchdown_vs;
        if (vs < 0.6f) toast(RGB(150, 255, 170), "Butter! Perfect landing (%.1f m/s)", vs);
        else if (vs < 1.6f) toast(RGB(150, 255, 170), "Nice landing (%.1f m/s)", vs);
        else toast(RGB(255, 220, 120), "Firm landing (%.1f m/s)", vs);
        audio_play(SND_TOUCHDOWN, fminf(1.0f, 0.35f + vs * 0.25f), 1.0f);
        G.tc_idx = 0;
    }
    if (a->fuel_out) {
        a->fuel_out = 0;
        toast(RGB(255, 100, 100), "Out of fuel! Glide to the nearest airport.");
        G.tc_idx = 0;
    }
    float frac = a->fuel / PLANES[a->type].fuel_max;
    if (frac < 0.1f && a->engine_on && !G.low_fuel_warned && !a->on_ground) {
        G.low_fuel_warned = 1;
        toast(RGB(255, 180, 90), "Low fuel: about %d km left", (int)ac_range_km(a));
        G.tc_idx = 0;
    }
    if (a->crashed && G.mode != M_CRASH && G.mode != M_TITLE) {
        audio_play(SND_CRASH, 1.0f, 1.0f);
        G.mode = M_CRASH;
        G.tc_idx = 0;
    }
    Airport ap;
    if (game_at_airport(&ap) && G.home_cell != ap.cell) {
        G.home_cell = ap.cell;
        game_save();
    }
    check_delivery();
    if (G.tc_idx > 0) tc_check();
}

/* ------------------------------------------------------------------ walking */

static void walk_targets(void)
{
    G.walk_target = WT_NONE;
    G.walk_prompt[0] = 0;
    const PlaneSpec *s = &PLANES[G.ac.type];
    if (fabs(G.walk_x - G.ac.x) < s->length * 0.5 + 2) {
        G.walk_target = WT_PLANE;
        snprintf(G.walk_prompt, sizeof G.walk_prompt, "X: Get in the %s", s->name);
    }
    Airport ap;
    if (!airport_at(G.walk_x, &ap)) return;
    struct { double x; int t; const char *txt; } obj[3] = {
        {airport_fuel_x(&ap), WT_FUEL, "X: Fuel pump"},
        {airport_terminal_x(&ap), WT_TERMINAL, "X: Terminal - job board"},
        {airport_hangar_x(&ap), WT_HANGAR, "X: Hangar - change plane"},
    };
    double best = 1e9;
    for (int i = 0; i < 3; i++) {
        double d = fabs(G.walk_x - obj[i].x);
        double reach = obj[i].t == WT_FUEL ? 6 : obj[i].t == WT_TERMINAL ? 30 : 25;
        if (d < reach && d < best) {
            best = d;
            G.walk_target = obj[i].t;
            snprintf(G.walk_prompt, sizeof G.walk_prompt, "%s", obj[i].txt);
        }
    }
}

static void walk_update(const Input *in, float dt)
{
    if (in->pressed & BTN_START) { open_pause(); return; }
    float mv = in->lx;
    if (fabsf(mv) < 0.15f) mv = 0;
    if (in->held & BTN_LEFT) mv = -1;
    if (in->held & BTN_RIGHT) mv = 1;
    float speed = (in->held & BTN_R) ? 9.0f : 3.5f;
    double nx = G.walk_x + mv * speed * dt;
    Airport ap;
    double lo = G.ac.x - 150, hi = G.ac.x + 150;
    if (airport_at(G.ac.x, &ap)) { lo = airport_zone_left(&ap) - 150; hi = airport_zone_right(&ap) + 50; }
    if (nx < lo) nx = lo;
    if (nx > hi) nx = hi;
    if (!world_is_water(nx)) G.walk_x = nx;
    if (mv != 0) { G.walk_face = mv > 0 ? 1 : -1; G.walk_phase += dt * speed * 3.2f; }
    else G.walk_phase = 0;
    if ((in->pressed & BTN_CIRCLE) && G.walk_jump <= 0) G.walk_vy = 3.6f;
    G.walk_jump += G.walk_vy * dt;
    G.walk_vy -= 9.81f * dt;
    if (G.walk_jump <= 0) { G.walk_jump = 0; G.walk_vy = 0; }
    walk_targets();
    if (in->pressed & BTN_CROSS) {
        switch (G.walk_target) {
        case WT_PLANE: G.mode = M_FLY; toast(RGB(200, 230, 255), "In the cockpit. R = more power."); break;
        case WT_FUEL: G.mode = M_FUEL; G.back_mode = M_WALK; G.fuel_choice = 3; break;
        case WT_TERMINAL:
            if (airport_at(G.walk_x, &ap)) game_make_board(&ap);
            G.mode = M_JOBS; G.back_mode = M_WALK; G.cursor = 0; break;
        case WT_HANGAR: G.mode = M_HANGAR; G.back_mode = M_WALK; G.cursor = G.ac.type; break;
        default: break;
        }
    }
    if (in->tapped && ui_hud_touch(in->tx, in->ty) == 3) { open_pause(); }
    if (in->tapped && ui_hud_touch(in->tx, in->ty) == 2) { G.mode = M_MAP; G.map_center = G.ac.x; G.back_mode = M_WALK; }
    env_update(&G.env, dt * day_rate(), dt, G.walk_x);
}

static const char *CHAT_LINES[] = {
    "Lovely view today, captain!", "Are we there yet?", "Smooth flight so far.",
    "Could I get some peanuts?", "My first time flying!", "Is that a storm out there?",
    "Who's flying the plane?!", "I can see my house from here.", "Nice landing last time!",
    "How long until we land?",
};

static void cabin_update(const Input *in, float dt)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    if (in->pressed & BTN_START) { open_pause(); return; }
    float mv = in->lx;
    if (fabsf(mv) < 0.15f) mv = 0;
    if (in->held & BTN_LEFT) mv = -1;
    if (in->held & BTN_RIGHT) mv = 1;
    /* "right" on the screen means toward the nose when facing right */
    float along = mv * G.ac.dir;
    G.cabin_x += along * 1.8f * dt;
    float front = plane_cockpit_x(s), back = s->cabin_back - 0.6f;
    if (G.cabin_x > front) G.cabin_x = front;
    if (G.cabin_x < back) G.cabin_x = back;
    if (mv != 0) { G.walk_face = mv > 0 ? 1 : -1; G.walk_phase += dt * 6; }
    else G.walk_phase = 0;
    G.walk_target = WT_NONE;
    G.walk_prompt[0] = 0;
    if (G.cabin_x > front - 1.0f) {
        G.walk_target = WT_PLANE;
        snprintf(G.walk_prompt, sizeof G.walk_prompt, "X: Back to the cockpit");
    } else if (G.job.active && G.job.kind == JOB_PAX) {
        snprintf(G.walk_prompt, sizeof G.walk_prompt, "X: Talk to a passenger");
    }
    if (in->pressed & BTN_CROSS) {
        if (G.walk_target == WT_PLANE) { G.mode = M_FLY; G.chat_t = 0; }
        else if (G.job.active && G.job.kind == JOB_PAX) {
            int i = (int)(G.time_real * 3) % (int)(sizeof CHAT_LINES / sizeof CHAT_LINES[0]);
            snprintf(G.chat, sizeof G.chat, "%s", G.ac.gust_v > 1.5f ? "Bit bumpy, isn't it?" : CHAT_LINES[i]);
            G.chat_t = 3.0f;
        }
    }
    if (G.chat_t > 0) G.chat_t -= dt;
    if (in->pressed & BTN_SELECT) {
        if (!G.ac.ap_on || G.ac.agl < 150) toast(RGB(255, 210, 120), "Time speed-up needs the autopilot");
        else { G.tc_idx = (G.tc_idx + 1) % TC_COUNT; toast(RGB(200, 230, 255), "Time x%d", TC_LEVELS[G.tc_idx]); }
    }
    if (in->tapped && ui_hud_touch(in->tx, in->ty) == 3) { open_pause(); }
    if (!G.ac.ap_on && !G.ac.crashed) {
        G.ap_warn_t += dt;
        if (G.ap_warn_t > 3) { toast(RGB(255, 90, 90), "Autopilot is OFF! Get back to the cockpit!"); G.ap_warn_t = 0; }
        G.tc_idx = 0;
    }
}

/* ------------------------------------------------------------------ camera */

static void camera_update(float dt)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    float target_scale;
    double tx, ty;
    if (G.mode == M_WALK || (G.mode == M_PAUSE && G.back_mode == M_WALK)) {
        target_scale = 24.0f;
        tx = G.walk_x;
        ty = world_surface(G.walk_x) + 3.5;
    } else if (G.mode == M_CABIN || (G.mode == M_PAUSE && G.back_mode == M_CABIN)) {
        target_scale = 150.0f / (s->fus_h + 2.0f);
        PlaneXf xf = {0, 0, 1, G.ac.pitch, (float)G.ac.dir};
        float lx, ly;
        xf_point(&xf, G.cabin_x, plane_cabin_floor(s) + 0.9f, &lx, &ly);
        tx = G.ac.x + lx;
        ty = G.ac.y - ly;
    } else {
        double agl = G.ac.y - world_surface(G.ac.x);
        if (agl < 0) agl = 0;
        float base = 150.0f / s->length;
        target_scale = (float)(SCREEN_H * 0.5 / (agl + s->length * 2.0));
        if (target_scale > base) target_scale = base;
        if (target_scale < 0.02f) target_scale = 0.02f;
        target_scale *= G.zoom_user;
        G.look_dir += ((float)G.ac.dir * (G.ac.turn_t > 0 ? cosf(G.ac.turn_t * 3.14159f) : 1) - G.look_dir) * fminf(1, dt * 1.5f);
        tx = G.ac.x + G.look_dir * SCREEN_W * 0.17 / (G.scale > 0 ? G.scale : target_scale);
        ty = G.ac.y;
    }
    /* move the camera along with the plane first, so fast planes don't run away from it */
    static double px = 0, py = 0;
    static int have_prev = 0;
    int follow_plane = !(G.mode == M_WALK || (G.mode == M_PAUSE && G.back_mode == M_WALK));
    if (follow_plane && have_prev && fabs(G.ac.x - px) < 2000 && fabs(G.ac.y - py) < 2000) {
        G.camx += G.ac.x - px;
        G.camy += G.ac.y - py;
    }
    px = G.ac.x; py = G.ac.y; have_prev = 1;
    if (G.scale <= 0) G.scale = target_scale;
    float k = fminf(1, dt * 2.5f);
    G.scale = expf(logf(G.scale) + (logf(target_scale) - logf(G.scale)) * k);
    double ck = fminf(1, dt * 6.0f);
    if (fabs(tx - G.camx) * G.scale > SCREEN_W * 2 || fabs(ty - G.camy) * G.scale > SCREEN_H * 2) ck = 1;
    if (!isfinite(G.camx) || !isfinite(G.camy)) ck = 1;
    G.camx += (tx - G.camx) * ck;
    G.camy += (ty - G.camy) * ck;
}

/* ------------------------------------------------------------------ title screen demo */

static void title_demo_setup(void)
{
    world_set_seed(0xF1A9u);
    Airport ap;
    world_start_airport(&ap);
    ac_init(&G.ac, 4, ap.x + 3000, 1);
    G.ac.on_ground = 0;
    G.ac.gear_down = 0; G.ac.gear = 0;
    G.ac.y = world_surface(G.ac.x) + 700;
    G.ac.u = 110;
    G.ac.throttle = 0.6f;
    G.ac.fuel = PLANES[4].fuel_max;
    ac_ap_engage(&G.ac, 1);
    G.ac.ap_spd = 110;
    env_init(&G.env, 17.2 * 3600.0);
    G.env.mode = WX_DYNAMIC;
    G.zoom_user = 1;
    G.scale = 0;
}

static void title_update(float dt)
{
    double ahead = 0;
    for (int i = 0; i < 8; i++) {
        double g = world_surface(G.ac.x + G.ac.dir * i * 1500.0);
        if (g > ahead) ahead = g;
    }
    G.ac.ap_alt = (float)(ahead + 900);
    G.ac.fuel = PLANES[G.ac.type].fuel_max;
    if (!G.ac.ap_on) ac_ap_engage(&G.ac, 1);
    ac_step(&G.ac, dt, 0, &G.env);
    if (G.ac.crashed) title_demo_setup();
    env_update(&G.env, dt * 300.0f, dt, G.ac.x);
}

/* ------------------------------------------------------------------ main */

/* ------------------------------------------------------------------ sound */

/* every frame: say how loud each looping sound should be, and spot moments that make a noise */
static void sounds_update(float dt)
{
    static int prev_ap, prev_gear, prev_type = -1, prev_mode = -1;
    static float prev_flash, run, thr;
    static int prev_step;
    Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    float want[SND_NUM_LOOPS], pitch[SND_NUM_LOOPS];
    for (int i = 0; i < SND_NUM_LOOPS; i++) { want[i] = 0; pitch[i] = 1; }

    audio_volumes(G.set.sound_vol / 10.0f, G.set.music_vol / 10.0f);
    int title = ui_in_title_menus();
    audio_music(title);
    int m = G.mode;
    int world = m == M_FLY || m == M_CABIN || m == M_WALK || m == M_CRASH;
    float muffle = world ? 1.0f : 0.25f;          /* menus over the game keep things quiet */

    if (!title) {
        /* engine: spins up and down instead of jumping */
        int jet = s->engines == ENG_TAIL_JETS || s->engines == ENG_WING_JETS;
        float on = a->engine_on && !a->crashed ? 1.0f : 0.0f;
        run += (on - run) * fminf(1.0f, dt * (jet ? 0.7f : 2.0f));
        thr += (a->throttle * on - thr) * fminf(1.0f, dt * (jet ? 0.8f : 3.0f));
        int eng = s->engines == ENG_NOSE_PROP ? SND_ENG_PISTON : s->engines == ENG_WING_PROPS ? SND_ENG_TURBOPROP : SND_ENG_JET;
        float ev = run * (0.25f + 0.55f * thr);
        float spd = fminf(1.0f, a->ias / 250.0f);
        if (eng == SND_ENG_PISTON) pitch[eng] = 0.75f + 0.5f * thr + 0.05f * spd;
        else if (eng == SND_ENG_TURBOPROP) pitch[eng] = 0.85f + 0.3f * thr + 0.05f * spd;
        else pitch[eng] = 0.7f + 0.45f * thr + 0.05f * spd;
        pitch[eng] *= 0.3f + 0.7f * run;

        double x = m == M_WALK ? G.walk_x : a->x;
        float rain = env_rain(&G.env, x);
        float w = a->on_ground ? 0 : fminf(1.0f, fmaxf(0.0f, (a->ias - 15.0f) / 110.0f));
        Airport ap;
        int at_airport = airport_at(x, &ap);

        if (m == M_WALK) {
            float d = (float)fabs(G.walk_x - a->x);
            want[eng] = ev / (1.0f + d / 25.0f);
            want[SND_WIND] = fminf(0.3f, 0.06f + fabsf(env_wind(&G.env, x, 2, 2)) * 0.02f);
            pitch[SND_WIND] = 0.8f;
            want[SND_RAIN] = rain * 0.7f;
            if (at_airport) want[SND_AIRFIELD] = 0.45f;
        } else if (m == M_CABIN) {
            want[eng] = ev * 0.5f;
            want[SND_WIND] = w * 0.15f;
            pitch[SND_WIND] = 0.8f + 0.3f * w;
            want[SND_RAIN] = rain * 0.25f;
            want[SND_CABIN] = 0.5f;
        } else {
            want[eng] = ev;
            want[SND_WIND] = w * 0.5f + fminf(0.15f, fabsf(a->gust_v) * 0.03f) * w;
            pitch[SND_WIND] = 0.8f + 0.4f * w;
            want[SND_RAIN] = rain * 0.55f;
            if (a->on_ground && at_airport && a->ias < 30) want[SND_AIRFIELD] = 0.3f;
            if (a->stall && !a->on_ground && !a->crashed) want[SND_STALL] = 0.55f;
        }
        if (m == M_CRASH) { want[SND_WIND] = 0; want[SND_STALL] = 0; }

        /* thunder when lightning flashes */
        if (G.env.flash > prev_flash + 0.3f && world) {
            float storm = env_storm(&G.env, x);
            audio_play(SND_THUNDER, (0.5f + 0.5f * storm) * (m == M_CABIN ? 0.6f : 1.0f), 0.85f + 0.25f * (hash32((uint32_t)(G.time_real * 100)) % 100) / 100.0f);
        }

        /* gear motor and autopilot chime, but not when a plane is first set up */
        if (prev_type == a->type && prev_mode != M_TITLE && !a->crashed) {
            if (a->gear_down != prev_gear && s->retract) audio_play(SND_GEAR, 0.6f, 1.0f);
            if (prev_ap && !a->ap_on) audio_play(SND_AP_OFF, 0.6f, 1.0f);
        }

        /* footsteps: one for each half swing of the legs */
        int step = (int)floorf(G.walk_phase / 3.14159f);
        if ((m == M_WALK || m == M_CABIN) && step != prev_step && G.walk_phase > 0 && (m == M_CABIN || G.walk_jump <= 0))
            audio_play(SND_FOOTSTEP, m == M_CABIN ? 0.35f : 0.5f, (step & 1) ? 0.95f : 1.05f);
        prev_step = step;
    } else {
        run = 0; thr = 0;
    }

    for (int i = 0; i < SND_NUM_LOOPS; i++) audio_loop(i, want[i] * muffle, pitch[i]);
    prev_flash = G.env.flash;
    prev_ap = a->ap_on;
    prev_gear = a->gear_down;
    prev_type = a->type;
    prev_mode = title ? M_TITLE : m;
}

void game_init(void)
{
    memset(&G, 0, sizeof G);
    settings_load();
    audio_init();
    SaveData d;
    G.has_save = read_save(&d);
    G.mode = M_TITLE;
    G.title_cursor = 0;
    G.zoom_user = 1;
    G.map_zoom = 1;
    for (int i = 0; i < MAX_RAIN; i++) {
        G.rain_x[i] = (float)(hash32(i * 3 + 1) % SCREEN_W);
        G.rain_y[i] = (float)(hash32(i * 7 + 2) % SCREEN_H);
    }
    title_demo_setup();
}

void game_enter_title(void);
void game_enter_title(void)
{
    if (G.mode != M_TITLE) game_save();
    G.mode = M_TITLE;
    G.title_cursor = 0;
    title_demo_setup();
}

void game_frame(const Input *in, float dt)
{
    if (dt > 0.1f) dt = 0.1f;
    G.time_real += dt;
    G.fps_acc += dt;
    G.fps_frames++;
    if (G.fps_acc >= 0.5f) { G.fps = G.fps_frames / G.fps_acc; G.fps_acc = 0; G.fps_frames = 0; }
    for (int i = 0; i < MAX_TOASTS; i++) if (G.toast[i].t > 0) G.toast[i].t -= dt;
    if (G.tc_msg_t > 0) G.tc_msg_t -= dt;
    G.env.mode = G.mode == M_TITLE ? WX_DYNAMIC : G.set.weather;

    switch (G.mode) {
    case M_TITLE:
        title_update(dt);
        ui_input(in);
        break;
    case M_FLY:
        fly_input(in, dt);
        if (G.mode == M_FLY || G.mode == M_CABIN) {
            sim_run(dt, G.stick);
            flight_events();
        }
        break;
    case M_CABIN:
        cabin_update(in, dt);
        if (G.mode == M_CABIN || G.mode == M_FLY) {
            sim_run(dt, 0);
            flight_events();
        }
        break;
    case M_WALK:
        walk_update(in, dt);
        break;
    default:
        ui_input(in);
        /* a menu opened in flight pauses the game */
        break;
    }
    camera_update(dt);
    sounds_update(dt);

    render_world();
    ui_hud();
    ui_draw_mode();
    gfx_end();
}
