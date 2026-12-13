/* sim.h - flying: forces on the plane, ground contact, fuel and autopilot */
#ifndef SIM_H
#define SIM_H

#include "planes.h"
#include "env.h"

typedef struct {
    int type;              /* index into PLANES */
    double x, y;           /* position: metres along the world, height of the plane's middle */
    float u;               /* forward speed through the air (m/s) */
    float vy;              /* climb speed (m/s) */
    float pitch, pitch_rate;
    int dir;               /* +1 facing right, -1 facing left */
    float turn_t;          /* 0 = flying straight, 0..1 = part way through turning round */
    float throttle;        /* 0..1 */
    int flaps;             /* 0..3 */
    int gear_down;
    float gear;            /* animation 0 up .. 1 down */
    int brakes;
    float fuel, payload;   /* kg */
    int on_ground;
    int engine_on;
    int crashed;
    char crash_reason[48];
    /* autopilot */
    int ap_on;
    float ap_alt, ap_spd;
    float ap_thr_i, ap_vs_i;
    /* worked out each step, for the instruments */
    float ias, gs, aoa, wind, agl, g_load, vs_stall;
    int stall;
    float prop_spin;
    float gust_u, gust_v;
    /* set when the wheels touch down, the game reads and clears these */
    int touchdown;
    float touchdown_vs;
    int fuel_out;          /* set once when the tanks run dry */
} Aircraft;

void ac_init(Aircraft *a, int type, double x, int dir);
void ac_step(Aircraft *a, float dt, float stick, const Env *env);
void ac_turn(Aircraft *a);
void ac_ap_engage(Aircraft *a, int on);
float ac_mass(const Aircraft *a);
float ac_burn_rate(const Aircraft *a);     /* kg per second right now */
float ac_range_km(const Aircraft *a);      /* how far the fuel left would take you at this speed */
int ac_stopped(const Aircraft *a);
float ac_default_ap_spd(int type);   /* a sensible autopilot speed (indicated) */

#endif
