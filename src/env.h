/* env.h - time of day and weather */
#ifndef ENV_H
#define ENV_H

#include "platform.h"

enum { WX_DYNAMIC, WX_CLEAR, WX_CLOUDY, WX_RAIN, WX_STORM, WX_COUNT };

typedef struct {
    double time;      /* game seconds since day 0 midnight */
    int mode;         /* WX_* (from settings) */
    float flash;      /* lightning brightness, fades out */
    unsigned rng;
} Env;

void env_init(Env *e, double start_time);
void env_update(Env *e, float game_dt, float real_dt, double x);
float env_cover(const Env *e, double x);          /* cloudiness 0..1 */
float env_rain(const Env *e, double x);           /* 0..1 */
float env_storm(const Env *e, double x);          /* 0..1 */
float env_fog(const Env *e, double x);            /* 0..1 */
float env_wind(const Env *e, double x, double alt, double agl); /* m/s, + is blowing toward +x */
float env_turbulence(const Env *e, double x, double agl);       /* gust size in m/s */
float env_hour(const Env *e);                     /* 0..24 */
int env_day(const Env *e);
float env_sun(const Env *e);                      /* sun height, -1..1 */
float env_light(const Env *e, double x);          /* 0.15 night .. 1 day */
void env_tint(const Env *e, float *r, float *g, float *b);
void env_sky(const Env *e, double x, double alt, u32 *top, u32 *bottom);
const char *env_weather_name(const Env *e, double x);
const char *env_mode_name(int mode);

#endif
