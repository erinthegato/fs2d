/* planes.h - every plane in the game: how it flies and how it looks */
#ifndef PLANES_H
#define PLANES_H

#include "platform.h"

enum { ENG_NOSE_PROP, ENG_WING_PROPS, ENG_TAIL_JETS, ENG_WING_JETS };

typedef struct {
    const char *name;
    const char *role;          /* one line about it */
    /* looks */
    float length, fus_h;       /* metres */
    float nose_len, tail_len;  /* fraction of length */
    float fin_h;               /* tail fin height above the fuselage top (m) */
    float wing_x;              /* where the wing sits, from -0.5 (tail) to 0.5 (nose) */
    float chord;               /* wing depth seen from the side (m) */
    int high_wing;
    int engines;               /* ENG_* */
    int num_engines;
    int windows;               /* 1 = row of passenger windows */
    u32 col_body, col_stripe, col_tail;
    /* weights (kg) */
    float mass_empty, fuel_max, payload_max;
    int seats;                 /* passenger seats (0 = cargo only) */
    /* aerodynamics */
    float wing_area;           /* m^2 */
    float cl0, cla;            /* lift at zero angle, lift per radian */
    float alpha_stall;         /* radians */
    float cd0, k_ind;          /* drag: base and from lift */
    float flap_cl, flap_cd;    /* extra lift / drag with full flaps */
    /* engines */
    float power;               /* watts (propeller planes), 0 for jets */
    float thrust;              /* newtons at full power standing still */
    float fuel_burn;           /* kg per second at full power */
    /* handling */
    float vr;                  /* speed to lift the nose (m/s) */
    float pitch_rate;          /* how fast the nose moves (rad/s) */
    float gear_h;              /* centre of the plane to the bottom of the wheels (m) */
    int retract;               /* gear can be raised */
    float runway_need;         /* runway length it needs (m) */
    float crash_vs;            /* hardest landing it survives (m/s down) */
    /* walking inside in flight */
    int cabin;                 /* 1 = you can walk in the cabin */
    float cabin_front, cabin_back; /* local x range of the cabin (m) */
    /* autopilot defaults */
    float cruise_alt, cruise_spd, climb_rate;
    /* progression */
    int unlock_points;
    float range_km;            /* rough range with full tanks, used to pick jobs */
    float value;               /* repair costs are a share of this ($) */
} PlaneSpec;

#define NUM_PLANES 7
extern const PlaneSpec PLANES[NUM_PLANES];

/* where and how to draw a plane on screen */
typedef struct {
    float sx, sy;      /* screen position of the plane's middle */
    float scale;       /* pixels per metre */
    float pitch;       /* radians, nose up positive */
    float fx;          /* +1 facing right, -1 facing left, in between while turning */
} PlaneXf;

void xf_point(const PlaneXf *xf, float lx, float ly, float *ox, float *oy);

typedef struct {
    float gear;        /* 0 up .. 1 down */
    float prop_spin;   /* radians, for spinning propellers */
    float throttle;
    int engine_on;
    int night;         /* draw lights */
    float flash_t;     /* time for flashing lights */
    float light;       /* 0 dark .. 1 daylight, darkens the paint */
    int flaps;         /* 0..3 */
    int crashed;
} PlaneLook;

void plane_draw(const PlaneSpec *p, const PlaneXf *xf, const PlaneLook *look);
/* cut-away view of the cabin for walking inside; seated = passengers aboard */
void plane_draw_cabin(const PlaneSpec *p, const PlaneXf *xf, const PlaneLook *look, int seated, u32 window_col);
float plane_cabin_floor(const PlaneSpec *p);   /* local y of the cabin floor */
float plane_cockpit_x(const PlaneSpec *p);     /* local x of the cockpit door */

/* a little person; facing = +1/-1, walk = animation phase, scale = pixels per metre */
void draw_person(float sx, float sy, float scale, int facing, float walk, u32 shirt, float light);

#endif
