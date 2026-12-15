/* test_main.c - plays the game automatically on a computer and saves screenshots.
 * Build and run with:  make -C tests && ./tests/fs2d_test out_dir */
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/game.h"
#include "../src/audio.h"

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

static void snap(const char *name)
{
    char p[256];
    soft_bad = 0; soft_draw = 1; frame(); soft_draw = 0;
    if (soft_bad) printf("  %s: %ld broken triangles\n", name, soft_bad);
    CHECK(soft_bad == 0, "%s has broken triangles", name);
    snprintf(p, sizeof p, "%s/%s.ppm", outdir, name);
    soft_save_ppm(p);
}

static void log_ac(const char *tag)
{
    Aircraft *a = &G.ac;
    printf("[%s] t=%.0f x=%.0f alt=%.0f agl=%.0f ias=%.1f vy=%.1f pitch=%.1f thr=%.2f fuel=%.0f flaps=%d gnd=%d stall=%d ap=%d crashed=%d %s\n",
           tag, sim_time, a->x, a->y, a->agl, a->ias, a->vy, a->pitch * 57.3f, a->throttle, a->fuel, a->flaps, a->on_ground, a->stall,
           a->ap_on, a->crashed, a->crashed ? a->crash_reason : "");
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

/* a simple robot pilot: holds a pitch angle */
static void __attribute__((unused)) hold_pitch(float want, float secs)
{
    for (int i = 0; i < (int)(secs * 60); i++) {
        float e = want - G.ac.pitch;
        in.ly = fmaxf(-1, fminf(1, e * 4.0f - G.ac.pitch_rate * 0.6f));
        frame();
        if (G.ac.crashed) break;
    }
    in.ly = 0;
}

static int take_off(void)
{
    const PlaneSpec *s = &PLANES[G.ac.type];
    press(BTN_SQUARE); /* flaps 1 */
    in.held |= BTN_R;
    for (int i = 0; i < 60 * 90 && G.ac.ias < s->vr * 1.05f; i++) frame();
    log_ac("rotate");
    for (int i = 0; i < 60 * 60 && G.ac.agl < 300 && !G.ac.crashed; i++) {
        float want = 0.16f;
        float e = want - G.ac.pitch;
        in.ly = fmaxf(-1, fminf(1, e * 4.0f - G.ac.pitch_rate * 0.6f));
        if (G.ac.ias < s->vr * 0.95f) in.ly = -0.3f;
        frame();
    }
    in.ly = 0;
    log_ac("climbed");
    if (s->retract) press(BTN_CIRCLE);
    press(BTN_SQUARE); press(BTN_SQUARE); press(BTN_SQUARE); /* flaps back to 0 */
    return !G.ac.crashed;
}

/* robot landing on the airport ahead: put the plane on a 3 degree slope and fly it down */
static int land_at(const Airport *ap)
{
    Aircraft *a = &G.ac;
    const PlaneSpec *s = &PLANES[a->type];
    int dir = 1;
    for (int side = 0; side < 2; side++) {
        int d = side ? -1 : 1;
        double t0 = d > 0 ? airport_runway_left(ap) + 250 : airport_runway_left(ap) + ap->len - 250;
        int clear = 1;
        for (double k = 700; k < 4000; k += 50)
            if (world_height(t0 - d * k) > ap->elev + k * tan(3.0 * M_PI / 180.0) - 25) clear = 0;
        if (clear) { dir = d; break; }
        if (side == 1) { printf("  both approaches blocked by hills, skipping landing\n"); return 1; }
    }
    double touch = dir > 0 ? airport_runway_left(ap) + 250 : airport_runway_left(ap) + ap->len - 250;
    double start = touch - dir * 4000;
    ac_init(a, a->type, start, dir);
    a->fuel = s->fuel_max * 0.5f;
    a->on_ground = 0;
    a->y = ap->elev + 4000 * tan(3.0 * M_PI / 180.0) + s->gear_h;
    a->u = s->vr * 1.35f;
    a->vy = -a->u * 0.052f;
    a->pitch = 0.06f;
    a->gear = 1; a->gear_down = 1; a->flaps = 3;
    a->throttle = 0.4f; a->engine_on = 1;
    in.held = 0;
    float vref = s->vr * 1.25f;
    for (int i = 0; i < 60 * 400 && !a->on_ground && !a->crashed && (touch - a->x) * dir > -3000; i++) {
        double dist = (touch - a->x) * dir;
        double want_y = ap->elev + s->gear_h + fmax(dist, 0) * tan(3.0 * M_PI / 180.0);
        float want_vy = -a->u * 0.052f + (float)(want_y - a->y) * 0.15f;
        if (a->agl < 8) want_vy = -0.9f; /* flare */
        float want_pitch = 0.04f + (want_vy - a->vy) * 0.06f;
        want_pitch = fmaxf(-0.12f, fminf(0.2f, want_pitch));
        in.ly = fmaxf(-1, fminf(1, (want_pitch - a->pitch) * 4.0f - a->pitch_rate * 0.6f));
        vref = a->vs_stall * 1.3f;
        a->throttle = fmaxf(0, fminf(1, 0.35f + (vref - a->ias) * 0.08f));
        if (a->agl < 8) a->throttle = 0;
        frame();
    }
    log_ac("touchdown");
    printf("  touchdown vs %.2f m/s\n", a->touchdown_vs);
    in.ly = 0;
    in.held = BTN_CROSS;
    for (int i = 0; i < 60 * 60 && !ac_stopped(a) && !a->crashed; i++) { a->throttle = 0; frame(); }
    in.held = 0;
    log_ac("stopped");
    return !a->crashed;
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

    /* a new game: same world every test run */
    G.time_real = 1.25f;
    game_new();
    run(1);
    snap("02_parked");
    log_ac("start");
    CHECK(G.mode == M_FLY && G.ac.on_ground, "should start parked in the plane");
    listen("fade_out", 1.5f);
    in.held = BTN_CROSS | BTN_R; run(1.0f); in.held = 0;
    CHECK(listen("engine_power", 1.5f) > 0.01f, "the engine should be heard");
    G.ac.throttle = 0; G.ac.u = 0;

    /* every plane must be able to take off, climb, and hold height on autopilot */
    int nplanes = getenv("FS2D_QUICK") ? 0 : NUM_PLANES;
    for (int t = 0; t < nplanes; t++) {
        const PlaneSpec *s = &PLANES[t];
        Airport big;
        /* find a big enough airport to the right */
        double x = G.ac.x;
        int found = 0;
        for (int k = 0; k < 400 && !found; k++) {
            if (!airport_next(x, 1, 200, &big)) break;
            if (big.len >= s->runway_need) found = 1;
            x = big.x + 1;
        }
        CHECK(found, "no airport for %s", s->name);
        if (!found) continue;
        ac_init(&G.ac, t, airport_parking_x(&big), 1);
        G.ac.fuel = s->fuel_max * 0.7f;
        G.mode = M_FLY;
        G.tc_idx = 0;
        in.held = 0;
        printf("=== %s at %s (%s, %.0f m)\n", s->name, big.name, big.code, big.len);
        int ok = take_off();
        CHECK(ok, "%s crashed on take-off: %s", s->name, G.ac.crash_reason);
        if (!ok) { G.ac.crashed = 0; G.mode = M_FLY; continue; }
        in.held &= ~BTN_R;
        press(BTN_TRIANGLE);
        CHECK(G.ac.ap_on, "%s autopilot did not engage", s->name);
        G.ac.ap_alt = s->cruise_alt * 0.6f + big.elev;
        if (G.ac.ap_alt < big.elev + 900) G.ac.ap_alt = (float)big.elev + 900;
        run(90);
        log_ac("ap+90s");
        press(BTN_SELECT); press(BTN_SELECT); press(BTN_SELECT); press(BTN_SELECT); /* x16 time */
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
        printf("  target %.0f m, worst error %.0f m, speed target %.1f, time x%d\n", G.ac.ap_alt, worst, G.ac.ap_spd, (int)game_tc());
        CHECK(!G.ac.crashed, "%s crashed on autopilot: %s", s->name, G.ac.crash_reason);
        CHECK(worst < 60, "%s autopilot drifts %.0f m", s->name, worst);
        CHECK(slowest > G.ac.vs_stall * 1.15f, "%s autopilot got too slow on the climb", s->name);
        CHECK(fabsf(G.ac.ias - G.ac.ap_spd) < 15 || G.ac.throttle > 0.98f, "%s autopilot speed off: %.1f vs %.1f", s->name, G.ac.ias, G.ac.ap_spd);
        char nm[64];
        snprintf(nm, sizeof nm, "10_cruise_%d", t);
        if (t == 0 || t == 3 || t == 6) snap(nm);
        G.tc_idx = 0;

        /* now land it */
        Airport dest = big;
        int ok2 = land_at(&dest);
        CHECK(ok2, "%s crashed landing: %s (vs %.2f)", s->name, G.ac.crash_reason, G.ac.touchdown_vs);
        if (G.ac.crashed) { G.ac.crashed = 0; }
        G.mode = M_FLY;
    }

    /* back to the Sparrow at the start airport, check the walking and the menus */
    G.time_real = 1.25f;
    game_new();
    run(0.5f);
    tap(739, 516); /* WALK button */
    run(0.5f);
    CHECK(G.mode == M_WALK, "WALK button should get you out (mode %d)", G.mode);
    in.lx = -1; run(2.0f); in.lx = 0; run(0.3f);
    snap("20_walking");
    listen("walking", 2);
    printf("walk x %.0f, prompt '%s'\n", G.walk_x, G.walk_prompt);

    Airport ap;
    game_at_airport(&ap);
    /* walk to the terminal and open the job board */
    in.held |= BTN_R;
    for (int i = 0; i < 60 * 30 && fabs(G.walk_x - airport_terminal_x(&ap)) > 3; i++) { in.lx = G.walk_x > airport_terminal_x(&ap) ? -1 : 1; frame(); }
    in.lx = 0; in.held = 0; run(0.2f);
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
    G.mode = M_MAP; G.map_center = G.ac.x; G.map_zoom = 1; run(0.2f); snap("33_map");
    G.map_zoom = 3; run(0.1f); snap("34_map_far");
    G.mode = M_SETTINGS; G.cursor2 = 0; run(0.2f); snap("35_settings");
    G.mode = M_HELP; run(0.2f); snap("36_help");

    /* night, storm and the airliner cabin */
    G.mode = M_FLY;
    {
        Airport big; double x = G.ac.x;
        for (int k = 0; k < 400; k++) { airport_next(x, 1, 200, &big); if (big.size == AP_INTERNATIONAL) break; x = big.x + 1; }
        ac_init(&G.ac, 4, big.x + 30000, 1);
        G.ac.on_ground = 0; G.ac.y = big.elev + 4000; G.ac.u = PLANES[4].cruise_spd; G.ac.gear = 0; G.ac.gear_down = 0;
        G.ac.throttle = 0.7f; G.ac.fuel = PLANES[4].fuel_max * 0.6f;
        G.ac.ap_alt = (float)G.ac.y; G.ac.ap_spd = ac_default_ap_spd(4); ac_ap_engage(&G.ac, 1);
        run(3);
        snap("40_airliner");
        tap(739, 516);
        run(1);
        CHECK(G.mode == M_CABIN, "WALK in an airliner on autopilot should open the cabin (mode %d)", G.mode);
        in.lx = -1; run(1.5f); in.lx = 0;
        printf("cabin scale %.2f mode %d\n", G.scale, G.mode);
        snap("41_cabin");
        CHECK(listen("cabin", 2) > 0.005f, "the cabin should have sound");
        press(BTN_CROSS); run(0.2f);
        G.mode = M_FLY;
        G.env.time = env_day(&G.env) * 86400.0 + 22.5 * 3600.0;
        run(1);
        snap("42_night");
        G.set.weather = WX_STORM;
        run(2);
        snap("43_storm");
        listen("storm", 3);
        G.env.time = env_day(&G.env) * 86400.0 + 13 * 3600.0;
        run(2);
        snap("44_storm_day");
        G.set.weather = WX_DYNAMIC;
        log_ac("airliner");
        CHECK(!G.ac.crashed, "airliner crashed in the weather test");
    }

    /* crash screen */
    G.ac.ap_on = 0; G.ac.pitch = -0.6f; G.ac.throttle = 1;
    for (int i = 0; i < 60 * 120 && G.mode != M_CRASH; i++) { in.ly = -1; frame(); }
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
