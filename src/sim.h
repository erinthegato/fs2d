/* sim.h - flying in 3D: forces on the plane, ground contact, fuel, lights and autopilot.
 * World space: x east, z north, y up (metres). The plane's own space: x right, y up, z forward. */
#ifndef SIM_H
#define SIM_H

#include "planes.h"
#include "env.h"

/* what the pilot (or the autopilot) asks for this moment */
typedef struct {
    float pitch;     /* -1..1, + pulls the nose up */
    float roll;      /* -1..1, + rolls right */
    float yaw;       /* -1..1, + yaws right (rudder), also steers on the ground */
    int brakes;      /* wheel brakes held */
} Controls;

/* outside lights, switched in the cockpit */
enum { LT_NAV = 1, LT_BEACON = 2, LT_STROBE = 4, LT_LANDING = 8 };

/* what the autopilot steers by */
enum { AP_HDG, AP_NAV };

typedef struct {
    int type;                /* index into PLANES */
    double x, y, z;          /* position of the plane's middle (world metres) */
    float vel[3];            /* speed over the ground, world x y z (m/s) */
    float rot[9];            /* right, up, forward directions in the world */
    float rate[3];           /* turning speed: pitch (nose up), roll (right), yaw (right), rad/s */
    float throttle;          /* 0..1 */
    int flaps;               /* 0..3 */
    int gear_down;
    float gear;              /* animation 0 up .. 1 down */
    int park_brake;
    float fuel, payload;     /* kg */
    int on_ground;
    int engine_on;
    float engine_rpm;        /* 0..1, spins up and down */
    int lights;              /* LT_* */
    int crashed;
    char crash_reason[48];
    /* autopilot */
    int ap_on;
    int ap_mode;             /* AP_HDG or AP_NAV */
    float ap_alt, ap_spd, ap_hdg;  /* metres, indicated m/s, radians */
    double ap_nav_x, ap_nav_z;     /* where NAV mode flies to */
    int ap_nav_valid;
    float ap_thr_i, ap_vs_i;
    /* control surfaces as they move (for the model and cockpit), -1..1 */
    float elev, ail, rud;
    /* worked out each step, for the instruments */
    float heading, pitch, bank;    /* radians */
    float ias, gs, vs, aoa, slip, agl, g_load, vs_stall, mach;
    int stall;
    float prop_spin;
    float gust[3];
    float wind_x, wind_z;
    /* set when the wheels touch down, the game reads and clears these */
    int touchdown;
    float touchdown_vs;
    int fuel_out;            /* set once when the tanks run dry */
} Aircraft;

/* park the plane on the ground at x, z facing heading hdg */
void ac_init(Aircraft *a, int type, double x, double z, float hdg);
void ac_place(Aircraft *a, double x, double z, float hdg);
void ac_step(Aircraft *a, float dt, const Controls *c, const Env *env);
void ac_ap_engage(Aircraft *a, int on);
float ac_mass(const Aircraft *a);
float ac_burn_rate(const Aircraft *a);     /* kg per second right now */
float ac_range_km(const Aircraft *a);      /* how far the fuel left would take you at this speed */
int ac_stopped(const Aircraft *a);
float ac_default_ap_spd(int type);         /* a sensible autopilot speed (indicated) */
float ac_speed(const Aircraft *a);         /* ground speed, m/s */
/* the eye point of the pilot, in the plane's own space */
void ac_eye(int type, float *eye);
/* plane space point -> world */
void ac_to_world(const Aircraft *a, float lx, float ly, float lz, double *wx, double *wy, double *wz);

#endif
