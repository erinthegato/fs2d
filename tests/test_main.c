/* test_main.c - plays the game automatically on a computer and saves screenshots.
 * Build and run with:  make -C tests && ./tests/fs2d_test out_dir
 * FS2D_QUICK=1 skips flying every plane. */
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/game.h"
#include "../src/audio.h"
#include "../src/cockpit.h"

void soft_save_ppm(const char *path);
extern int soft_draw;
extern long soft_bad;
static const char *outdir = "/tmp/fs2d_shots";
static int failures = 0;
static Input in;
static float sim_time = 0;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static void frame(void)
{
    game_frame(&in, 1.0f / 60.0f);
    in.pressed = 0;
    in.tapped = 0;
    sim_time += 1.0f / 60.0f;
}

static void run(float secs) { for (int i = 0; i < (int)(secs * 60); i++) frame(); }
static void press(unsigned b) { in.pressed |= b; in.held |= b; frame(); in.held &= ~b; frame(); }
static void tap(float x, float y) { in.tapped = 1; in.touching = 1; in.tx = x; in.ty = y; frame(); in.touching = 0; frame(); }

/* the middle of a button at the top right: 0 CAM, 1 TIME, 2 WALK, 3 MAP, 4 MENU */
static void tap_hud(int i) { tap(566 + i * 78 + 36, 27); }

static void snap(const char *name)
{
    char p[256];
    soft_bad = 0; soft_draw = 1; frame(); soft_draw = 0;
    if (soft_bad) printf("  %s: %ld broken triangles\n", name, soft_bad);
    CHECK(soft_bad == 0, "%s has broken triangles", name);
    snprintf(p, sizeof p, "%s/%s.ppm", outdir, name);
    soft_save_ppm(p);
}

/* the map fills in a few rows per drawn frame */
static void map_fill(void)
{
    soft_draw = 1; for (int i = 0; i < 6; i++) frame(); soft_draw = 0;
}

static void log_ac(const char *tag)
{
    Aircraft *a = &G.ac;
    printf("[%s] t=%.0f alt=%.0f agl=%.0f ias=%.1f vs=%.1f pitch=%.1f bank=%.1f hdg=%.0f thr=%.2f fuel=%.0f flaps=%d gnd=%d stall=%d ap=%d crashed=%d %s\n",
           tag, sim_time, a->y, a->agl, a->ias, a->vs, a->pitch * 57.3f, a->bank * 57.3f, a->heading * 57.3f, a->throttle, a->fuel,
           a->flaps, a->on_ground, a->stall, a->ap_on, a->crashed, a->crashed ? a->crash_reason : "");
}

/* mixes some sound, saves it as a .wav next to the screenshots, and says how loud it was (0..1) */
static float listen(const char *name, float secs)
{
    int frames = (int)(secs * AUDIO_RATE);
    int16_t *buf = malloc(frames * 4);
    audio_mix(buf, frames);
    double sum = 0;
    for (int i = 0; i < frames * 2; i++) sum += (double)buf[i] * buf[i];
    float rms = (float)sqrt(sum / (frames * 2)) / 32768.0f;
    char p[256];
    snprintf(p, sizeof p, "%s/%s.wav", outdir, name);
    FILE *f = fopen(p, "wb");
    if (f) {
        unsigned hdr[11];
        unsigned bytes = frames * 4;
        memcpy(&hdr[0], "RIFF", 4); hdr[1] = 36 + bytes; memcpy(&hdr[2], "WAVE", 4);
        memcpy(&hdr[3], "fmt ", 4); hdr[4] = 16; hdr[5] = 1 | (2 << 16); hdr[6] = AUDIO_RATE;
        hdr[7] = AUDIO_RATE * 4; hdr[8] = 4 | (16 << 16); memcpy(&hdr[9], "data", 4); hdr[10] = bytes;
        fwrite(hdr, 4, 11, f);
        fwrite(buf, 4, frames, f);
        fclose(f);
    }
    free(buf);
    printf("  sound %s: level %.3f\n", name, rms);
    return rms;
}

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrapf(float a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }

/* the robot pilot: holds a pitch angle and keeps the wings on a wanted bank (stick, like a player) */
static void steer(float want_pitch, float want_bank)
{
    Aircraft *a = &G.ac;
    in.ly = clampf((want_pitch - a->pitch) * 4.0f - a->rate[0] * 0.6f, -1, 1);
    in.lx = clampf((want_bank - a->bank) * 3.0f - a->rate[1] * 0.4f, -1, 1);
}

/* follow the runway line: bank toward it */
static float line_bank(const Airport *ap)
{
    double along, across;
    airport_local(ap, G.ac.x, G.ac.z, &along, &across);
    float he = wrapf(ap->hdg - G.ac.heading);
    float corr = clampf((float)-across * 0.004f, -0.35f, 0.35f);
    return clampf((he + corr) * 2.0f, -0.4f, 0.4f);
}

static int state_hash(void)
{
    const Aircraft *a = &G.ac;
    return (int)(a->throttle * 100) * 7 + a->flaps * 1000 + a->gear_down * 5000 + a->park_brake * 10000 + a->engine_on * 20000 +
           a->lights * 40000 + a->ap_on * 900000 + a->ap_mode * 1900000 + (int)(a->ap_alt) * 3 + (int)(a->ap_spd * 10) * 11 + (int)(a->ap_hdg * 100) * 13;
}

static int take_off(const Airport *ap)
{
    Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    press(BTN_SQUARE); /* flaps 1 */
    in.held |= BTN_R;
    for (int i = 0; i < 60 * 120 && a->ias < s->vr * 1.05f && !a->crashed; i++) { steer(0, 0); in.ly = 0; in.lx = 0; frame(); }
    log_ac("rotate");
    for (int i = 0; i < 60 * 90 && a->agl < 300 && !a->crashed; i++) {
        steer(a->ias < s->vr * 0.95f ? 0.02f : 0.15f, a->agl > 30 ? line_bank(ap) : 0);
        frame();
    }
    in.ly = in.lx = 0;
    log_ac("climbed");
    if (s->retract) press(BTN_CIRCLE);
    while (a->flaps > 0) press(BTN_SQUARE);
    return !a->crashed;
}

/* put the plane on a 3 degree slope towards the runway and fly it down */
static int land_at(const Airport *ap)
{
    Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    double tan3 = tan(3.0 * M_PI / 180.0);
    double touch = -ap->len / 2 + 250;
    for (double k = 700; k < 4500; k += 50) {
        double x, z;
        airport_point(ap, touch - k, 0, &x, &z);
        if (world_height(x, z) > ap->elev + k * tan3 - 25) { printf("  approach blocked by hills, skipping landing\n"); return 1; }
    }
    double sx, sz;
    airport_point(ap, touch - 4500, 0, &sx, &sz);
    ac_init(a, a->type, sx, sz, ap->hdg);
    a->fuel = s->fuel_max * 0.5f;
    a->park_brake = 0;
    a->on_ground = 0;
    a->y = ap->elev + 4500 * tan3 + s->gear_h;
    float spd = s->vr * 1.3f;
    rot_from_hpb(a->rot, ap->hdg, 0.03f, 0);
    a->vel[0] = sinf(ap->hdg) * spd; a->vel[2] = cosf(ap->hdg) * spd; a->vel[1] = -spd * 0.052f;
    a->gear = 1; a->gear_down = 1; a->flaps = 3;
    a->throttle = 0.4f; a->engine_on = 1; a->engine_rpm = 0.6f;
    ac_ap_engage(a, 0);
    in.held = 0;
    for (int i = 0; i < 60 * 400 && !a->on_ground && !a->crashed; i++) {
        double along, across;
        airport_local(ap, a->x, a->z, &along, &across);
        double dist = touch - along;
        if (dist < -2500) break;
        double want_y = ap->elev + s->gear_h + fmax(dist, 0) * tan3;
        float want_vs = -ac_speed(a) * 0.052f + (float)(want_y - a->y) * 0.15f;
        if (a->agl < 8) want_vs = -0.9f; /* flare */
        float want_pitch = clampf(0.04f + (want_vs - a->vs) * 0.06f, -0.12f, 0.2f);
        steer(want_pitch, line_bank(ap));
        float vref = a->vs_stall * 1.3f;
        a->throttle = clampf(0.35f + (vref - a->ias) * 0.08f, 0, 1);
        if (a->agl < 8) a->throttle = 0;
        frame();
    }
    log_ac("touchdown");
    double along, across;
    airport_local(ap, a->x, a->z, &along, &across);
    printf("  touchdown vs %.2f m/s, %.0f m from the centre line\n", a->touchdown_vs, across);
    in.ly = in.lx = 0;
    in.held = BTN_CROSS;
    for (int i = 0; i < 60 * 90 && !ac_stopped(a) && !a->crashed; i++) { a->throttle = 0; frame(); }
    in.held = 0;
    log_ac("stopped");
    return !a->crashed;
}

/* an airport near (x, z) with a long enough runway */
static int find_airport(double x, double z, float need, int size, Airport *out)
{
    static Airport list[40];
    int n = airport_list(x, z, 600000, list, 40);
    for (int i = 0; i < n; i++)
        if (list[i].len >= need && list[i].size >= size) { *out = list[i]; return 1; }
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    soft_draw = 0;
    if (argc > 1) outdir = argv[1];
    char cmd[300];
    snprintf(cmd, sizeof cmd, "mkdir -p %s && rm -f /tmp/fs2d_test/*", outdir);
    if (system(cmd)) return 1;

    game_init();
    run(3);
    snap("01_title");
    CHECK(listen("title_music", 3) > 0.02f, "the title music should play");
    run(9);
    snap("01b_title_later");

    /* a new game: same world every test run */
    G.time_real = 1.25f;
    game_new();
    run(1);
    snap("02_cockpit_parked");
    log_ac("start");
    CHECK(G.mode == M_FLY && G.ac.on_ground, "should start parked in the plane");
    CHECK(G.ac.park_brake, "should start with the parking brake on");
    listen("fade_out", 1.5f);
    in.held = BTN_CROSS | BTN_R; run(1.0f); in.held = 0;
    CHECK(listen("engine_power", 1.5f) > 0.01f, "the engine should be heard");
    G.ac.throttle = 0; memset(G.ac.vel, 0, sizeof G.ac.vel); G.ac.park_brake = 1;

    /* looking around the cockpit */
    in.rx = 1; run(0.6f); in.rx = 0; snap("03_cockpit_look_left"); 
    G.look_yaw = 0; G.look_pitch = 0.9f; run(0.01f); snap("03b_cockpit_overhead");
    G.look_pitch = 0; run(0.5f);

    /* the cockpit can be used by touch: tap all over the panel and count what changes */
    {
        int changed = 0, taps = 0;
        soft_draw = 1; frame();
        for (int y = 300; y < 544 && changed < 40; y += 12)
            for (int x = 8; x < 960; x += 12) {
                if (y < 60 && x > 560) continue;   /* the HUD buttons */
                int before = state_hash();
                tap((float)x, (float)y);
                taps++;
                if (state_hash() != before) changed++;
            }
        soft_draw = 0;
        printf("  cockpit taps: %d of %d changed something\n", changed, taps);
        CHECK(changed >= 5, "tapping the cockpit should work (%d changes)", changed);
    }
    G.time_real = 1.25f;
    game_new();
    run(0.5f);

    /* the controls also work from the pad and move in the cockpit */
    {
        int fl = G.ac.flaps;
        press(BTN_SQUARE);
        CHECK(G.ac.flaps == fl + 1, "square should lower the flaps");
        game_action(ACT_LT_LAND, 0);
        CHECK(G.ac.lights & LT_LANDING, "landing light switch");
        game_action(ACT_LT_LAND, 0);
    }

    /* every camera */
    for (int c = 1; c < CAM_COUNT; c++) {
        tap_hud(0);
        run(c == CAM_CINEMA ? 3 : 1);
        char nm[48];
        snprintf(nm, sizeof nm, "04_cam_%d_%s", c, game_cam_name(c));
        CHECK(G.cam == c, "CAM button should go to camera %d (is %d)", c, G.cam);
        snap(nm);
    }
    press(BTN_SELECT);
    CHECK(G.cam == CAM_COCKPIT, "SELECT should go round to the cockpit");

    /* every plane must be able to take off, climb, hold height on autopilot and land */
    int nplanes = getenv("FS2D_QUICK") ? 0 : NUM_PLANES;
    double home_x = G.ac.x, home_z = G.ac.z;
    for (int t = 0; t < nplanes; t++) {
        const PlaneSpec *s = &PLANES[t];
        Airport big;
        int found = find_airport(home_x, home_z, s->runway_need, t >= 4 ? AP_INTERNATIONAL : AP_STRIP, &big);
        CHECK(found, "no airport for %s", s->name);
        if (!found) continue;
        double x, z;
        airport_point(&big, -big.len / 2 + fmax(25.0, s->length * 0.8), 0, &x, &z);
        ac_init(&G.ac, t, x, z, big.hdg);
        G.ac.fuel = s->fuel_max * 0.7f;
        G.ac.park_brake = 1;
        G.mode = M_FLY;
        G.tc_idx = 0;
        G.cam = CAM_COCKPIT;
        in.held = 0;
        printf("=== %s at %s (%s, %.0f m)\n", s->name, big.name, big.code, big.len);
        int ok = take_off(&big);
        CHECK(ok, "%s crashed on take-off: %s", s->name, G.ac.crash_reason);
        if (!ok) { G.ac.crashed = 0; G.mode = M_FLY; continue; }
        in.held &= ~BTN_R;
        press(BTN_TRIANGLE);
        CHECK(G.ac.ap_on, "%s autopilot did not engage", s->name);
        G.ac.ap_alt = s->cruise_alt * 0.6f + big.elev;
        if (G.ac.ap_alt < big.elev + 900) G.ac.ap_alt = (float)big.elev + 900;
        G.ac.ap_hdg = wrapf(G.ac.heading + 0.8f);
        run(90);
        log_ac("ap+90s");
        for (int k = 0; k < 4; k++) tap_hud(1); /* x16 time */
        float worst = 0, slowest = 999;
        for (int i = 0; i < 60 * 60 && fabsf((float)G.ac.y - G.ac.ap_alt) > 20 && !G.ac.crashed; i++) {
            frame();
            slowest = fminf(slowest, G.ac.ias);
        }
        for (int i = 0; i < 60 * 20 && !G.ac.crashed; i++) {
            frame();
            worst = fmaxf(worst, fabsf((float)G.ac.y - G.ac.ap_alt));
        }
        printf("  slowest on the climb %.1f m/s (stall about %.1f)\n", slowest, G.ac.vs_stall);
        log_ac("ap+tc");
        printf("  target %.0f m, worst error %.0f m, speed target %.1f, time x%d, heading off by %.1f deg\n", G.ac.ap_alt, worst, G.ac.ap_spd,
               (int)game_tc(), wrapf(G.ac.ap_hdg - G.ac.heading) * 57.3f);
        CHECK(!G.ac.crashed, "%s crashed on autopilot: %s", s->name, G.ac.crash_reason);
        CHECK(worst < 60, "%s autopilot drifts %.0f m", s->name, worst);
        CHECK(slowest > G.ac.vs_stall * 1.1f, "%s autopilot got too slow on the climb", s->name);
        CHECK(fabsf(wrapf(G.ac.ap_hdg - G.ac.heading)) < 0.1f, "%s autopilot heading off", s->name);
        CHECK(fabsf(G.ac.ias - G.ac.ap_spd) < 15 || G.ac.throttle > 0.98f, "%s autopilot speed off: %.1f vs %.1f", s->name, G.ac.ias, G.ac.ap_spd);
        char nm[64];
        G.tc_idx = 0;
        if (t == 0 || t == 3 || t == 6) {
            snprintf(nm, sizeof nm, "10_cruise_%d_cockpit", t);
            snap(nm);
            G.cam = CAM_CHASE; G.cam_shown = CAM_CHASE; run(1.5f);
            snprintf(nm, sizeof nm, "10_cruise_%d_chase", t);
            snap(nm);
            G.cam = CAM_COCKPIT;
        }

        /* now land it */
        int ok2 = land_at(&big);
        CHECK(ok2, "%s crashed landing: %s (vs %.2f)", s->name, G.ac.crash_reason, G.ac.touchdown_vs);
        if (t == 0 || t == 6) {
            snprintf(nm, sizeof nm, "11_landed_%d", t);
            G.cam = CAM_TOWER; G.cam_shown = CAM_TOWER; G.spot_ok = 0; run(0.2f);
            snap(nm);
            G.cam = CAM_COCKPIT;
        }
        if (G.ac.crashed) G.ac.crashed = 0;
        G.mode = M_FLY;
    }

    /* back to the Sparrow at the start airport, check the walking and the menus */
    G.time_real = 1.25f;
    game_new();
    run(0.5f);
    tap_hud(2); /* WALK */
    run(0.5f);
    CHECK(G.mode == M_WALK, "WALK button should get you out (mode %d)", G.mode);
    in.ly = -1; run(1.0f); in.ly = 0; run(0.3f);
    snap("20_walking");
    G.walk_yaw += 3.14159f; run(0.1f);
    snap("20b_walking_plane");
    listen("walking", 2);

    Airport ap;
    game_at_airport(&ap);
    {
        /* walk to the terminal and open the job board */
        AirportSpot sp = airport_spot_terminal(&ap);
        double tx, tz;
        airport_point(&ap, sp.along, sp.across, &tx, &tz);
        in.held |= BTN_R | BTN_UP;
        for (int i = 0; i < 60 * 40 && world_dist(G.walk_x, G.walk_z, tx, tz) > 4; i++) {
            G.walk_yaw = world_bearing(G.walk_x, G.walk_z, tx, tz);
            frame();
        }
        in.held = 0; run(0.2f);
        printf("walked to %.1f m from the terminal, prompt '%s'\n", world_dist(G.walk_x, G.walk_z, tx, tz), G.walk_prompt);
    }
    snap("21_terminal");
    press(BTN_CROSS); run(0.3f);
    CHECK(G.mode == M_JOBS, "X at the terminal should open the job board (mode %d, prompt '%s')", G.mode, G.walk_prompt);
    snap("22_jobs");
    press(BTN_CROSS); run(0.5f);
    CHECK(G.job.active, "taking a job");
    press(BTN_CIRCLE); run(0.2f);
    snap("23_walk_with_job");

    G.back_mode = M_WALK; G.mode = M_PAUSE; G.cursor = 0; run(0.2f);
    snap("30_pause");
    G.mode = M_FUEL; G.fuel_choice = 3; run(0.2f); snap("31_fuel");
    G.mode = M_HANGAR; G.cursor2 = 0; run(0.2f); snap("32_hangar");
    G.mode = M_MAP; G.map_cx = G.walk_x; G.map_cz = G.walk_z; G.map_zoom = 2; run(0.2f); map_fill(); snap("33_map");
    G.map_zoom = 4; run(0.2f); map_fill(); snap("34_map_far");
    G.map_zoom = 0; run(0.2f); map_fill(); snap("34b_map_near");
    G.mode = M_SETTINGS; G.cursor2 = 0; run(0.2f); snap("35_settings");
    G.mode = M_HELP; run(0.2f); snap("36_help");
    G.mode = M_WALK;
    G.walk_x = G.ac.x; G.walk_z = G.ac.z;
    run(0.2f);
    tap_hud(2);
    run(0.2f);
    printf("back at the plane: mode %d target %d\n", G.mode, G.walk_target);

    /* night, storm and the airliner cabin */
    G.mode = M_FLY;
    {
        Airport big;
        CHECK(find_airport(G.ac.x, G.ac.z, 2000, AP_INTERNATIONAL, &big), "no international airport");
        double x, z;
        airport_point(&big, -30000, 0, &x, &z);
        ac_init(&G.ac, 4, x, z, big.hdg);
        Aircraft *a = &G.ac;
        a->on_ground = 0; a->y = fmax(big.elev, world_surface(x, z)) + 4000; a->park_brake = 0;
        float spd = PLANES[4].cruise_spd * 0.8f;
        a->vel[0] = sinf(big.hdg) * spd; a->vel[2] = cosf(big.hdg) * spd;
        a->gear = 0; a->gear_down = 0;
        a->throttle = 0.7f; a->fuel = PLANES[4].fuel_max * 0.6f;
        a->ap_alt = (float)a->y; a->ap_spd = ac_default_ap_spd(4); ac_ap_engage(a, 1);
        G.cam = CAM_COCKPIT;
        run(3);
        snap("40_airliner_cockpit");
        G.cam = CAM_WING; G.cam_shown = CAM_WING; run(0.5f);
        snap("40b_airliner_wing");
        G.cam = CAM_COCKPIT;
        tap_hud(2);
        run(1);
        CHECK(G.mode == M_CABIN, "WALK in an airliner on autopilot should open the cabin (mode %d)", G.mode);
        in.ly = -1; run(1.5f); in.ly = 0;
        snap("41_cabin");
        CHECK(listen("cabin", 2) > 0.005f, "the cabin should have sound");
        G.cab_yaw += 1.4f; run(0.1f);
        snap("41b_cabin_window");
        tap_hud(2);
        run(0.2f);
        CHECK(G.mode == M_FLY, "SEAT button should go back to the cockpit (mode %d)", G.mode);
        G.env.time = env_day(&G.env) * 86400.0 + 22.5 * 3600.0;
        run(1);
        snap("42_night_cockpit");
        G.cam = CAM_CHASE; G.cam_shown = CAM_CHASE; run(0.5f);
        snap("42b_night_chase");
        G.set.weather = WX_STORM;
        run(2);
        snap("43_storm");
        listen("storm", 3);
        G.env.time = env_day(&G.env) * 86400.0 + 13 * 3600.0;
        run(2);
        snap("44_storm_day");
        G.cam = CAM_COCKPIT;
        run(0.5f);
        snap("44b_storm_cockpit");
        G.set.weather = WX_DYNAMIC;
        log_ac("airliner");
        CHECK(!G.ac.crashed, "airliner crashed in the weather test");
    }

    /* crash screen */
    ac_ap_engage(&G.ac, 0);
    G.ac.throttle = 1;
    for (int i = 0; i < 60 * 180 && G.mode != M_CRASH; i++) { in.ly = -1; frame(); }
    in.ly = 0;
    run(2);
    snap("50_crash");
    listen("crash", 2);
    CHECK(G.mode == M_CRASH, "a dive should end in a crash");
    press(BTN_CROSS); run(0.5f);
    CHECK(G.mode == M_FLY && !G.ac.crashed, "recover after a crash");
    snap("51_recovered");

    printf(failures ? "\n%d problem(s)\n" : "\nall checks passed\n", failures);
    return failures ? 1 : 0;
}
