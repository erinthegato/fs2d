/* sim.c - a simple but honest 2D flight model.
 * Lift and drag depend on speed, air density and the wing's angle to the air,
 * so planes stall when slow, climb with power and glide without it. */
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "sim.h"
#include "world.h"

#define G_ACC 9.81f
#define PI_F 3.14159265f

static unsigned g_rng = 777u;
static float frand(void)
{
    g_rng = g_rng * 1664525u + 1013904223u;
    return (g_rng >> 8) * (1.0f / 16777216.0f);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

float ac_mass(const Aircraft *a)
{
    const PlaneSpec *s = &PLANES[a->type];
    return s->mass_empty + a->fuel + a->payload;
}

void ac_init(Aircraft *a, int type, double x, int dir)
{
    const PlaneSpec *s = &PLANES[type];
    memset(a, 0, sizeof *a);
    a->type = type;
    a->x = x;
    a->dir = dir;
    a->y = world_surface(x) + s->gear_h;
    a->on_ground = 1;
    a->gear_down = 1;
    a->gear = 1;
    a->fuel = s->fuel_max * 0.6f;
    a->engine_on = 1;
    a->ap_alt = s->cruise_alt;
    a->ap_spd = ac_default_ap_spd(type);
}

/* the autopilot holds the speed shown on the instruments (indicated airspeed).
 * Start with the cruise speed, but never closer than 45% above the stall speed. */
float ac_default_ap_spd(int type)
{
    const PlaneSpec *s = &PLANES[type];
    float sigma = expf(-s->cruise_alt / 8500.0f);
    float ias = s->cruise_spd * sqrtf(sigma);
    float m = s->mass_empty + s->fuel_max * 0.6f + s->payload_max * 0.5f;
    float clmax = s->cl0 + s->cla * s->alpha_stall;
    float vstall = sqrtf(2.0f * m * 9.81f / (1.225f * s->wing_area * clmax));
    if (ias < vstall * 1.45f) ias = vstall * 1.45f;
    return roundf(ias / 2.572f) * 2.572f;
}

int ac_stopped(const Aircraft *a) { return a->on_ground && fabsf(a->u) < 0.5f && a->turn_t == 0; }

void ac_turn(Aircraft *a)
{
    if (a->turn_t > 0 || a->crashed) return;
    if (a->on_ground) {
        if (fabsf(a->u) > 3) return;
        a->u = 0;
    }
    a->turn_t = 0.0001f;
}

void ac_ap_engage(Aircraft *a, int on)
{
    if (on && (a->on_ground || a->crashed)) return;
    a->ap_on = on;
    if (on) {
        a->ap_thr_i = a->throttle;
        a->ap_vs_i = 0;
    }
}

static float air_density(double alt)
{
    if (alt < 0) alt = 0;
    return 1.225f * expf((float)(-alt / 8500.0));
}

float ac_burn_rate(const Aircraft *a)
{
    const PlaneSpec *s = &PLANES[a->type];
    if (!a->engine_on || a->fuel <= 0) return 0;
    float r = s->fuel_burn * (0.12f + 0.88f * a->throttle);
    if (s->power == 0) r *= 0.35f + 0.65f * air_density(a->y) / 1.225f;   /* jets sip fuel up high */
    return r;
}

float ac_range_km(const Aircraft *a)
{
    const PlaneSpec *s = &PLANES[a->type];
    /* parked or slow: use the plane's usual cruise range */
    if (a->on_ground || fabsf(a->gs) < s->vr) return s->range_km * a->fuel / s->fuel_max;
    float burn = ac_burn_rate(a);
    if (burn <= 0) return s->range_km * a->fuel / s->fuel_max;
    return a->fuel / burn * fabsf(a->gs) / 1000.0f;
}

static void crash(Aircraft *a, const char *why)
{
    if (a->crashed) return;
    a->crashed = 1;
    a->ap_on = 0;
    snprintf(a->crash_reason, sizeof a->crash_reason, "%s", why);
    a->u = 0;
    a->vy = 0;
    a->throttle = 0;
    a->engine_on = 0;
}

static void autopilot(Aircraft *a, float dt, float *stick, float rho)
{
    const PlaneSpec *s = &PLANES[a->type];
    if (a->on_ground) { a->ap_on = 0; return; }
    float vs_t = clampf((a->ap_alt - (float)a->y) * 0.04f, -s->climb_rate * 1.3f, s->climb_rate);
    /* never trade away too much speed for height: climb slower when the plane is slow */
    float deficit = a->ap_spd - a->ias;
    if (vs_t > 0 && deficit > 4) vs_t *= clampf(1.0f - (deficit - 4) / 20.0f, 0, 1);
    if (a->u < a->vs_stall * 1.3f && vs_t > -1) vs_t = -1;
    /* and don't dive so fast that the plane runs away */
    if (vs_t < 0 && deficit < -8) vs_t *= clampf(1.0f + (deficit + 8) / 25.0f, 0.15f, 1);
    float vh = a->u > 10 ? a->u : 10;
    float gamma_t = atan2f(vs_t, vh);
    float V2 = a->u * a->u + a->vy * a->vy;
    float q = 0.5f * rho * V2;
    float flapfac = a->flaps / 3.0f;
    float cl_need = ac_mass(a) * G_ACC * cosf(gamma_t) / (q * s->wing_area + 1.0f);
    float alpha_need = (cl_need - s->cl0 - s->flap_cl * flapfac) / s->cla;
    float amax = s->alpha_stall - 0.05f;
    if (alpha_need > amax) alpha_need = amax;
    if (alpha_need < -0.1f) alpha_need = -0.1f;
    a->ap_vs_i = clampf(a->ap_vs_i + (vs_t - a->vy) * dt * 0.004f, -0.08f, 0.08f);
    float pitch_t = gamma_t + alpha_need + a->ap_vs_i + (vs_t - a->vy) * 0.01f;
    float want_rate = (pitch_t - a->pitch) * 2.5f;
    *stick = clampf(want_rate / s->pitch_rate, -1, 1);
    float err = a->ap_spd - a->ias;
    a->ap_thr_i = clampf(a->ap_thr_i + err * dt * 0.03f, 0, 1);
    a->throttle = clampf(a->ap_thr_i + err * 0.1f, 0, 1);
}

void ac_step(Aircraft *a, float dt, float stick, const Env *env)
{
    const PlaneSpec *s = &PLANES[a->type];
    a->touchdown = 0;
    if (a->crashed) return;

    float rho = air_density(a->y);
    double ground = world_surface(a->x);
    double agl = a->y - s->gear_h - ground;
    a->agl = (float)agl;

    if (a->ap_on) autopilot(a, dt, &stick, rho);

    /* gear animation */
    float gt = a->gear_down ? 1.0f : 0.0f;
    if (!s->retract) gt = 1, a->gear_down = 1;
    if (a->gear < gt) a->gear = fminf(gt, a->gear + dt * 0.25f);
    if (a->gear > gt) a->gear = fmaxf(gt, a->gear - dt * 0.25f);

    /* wind and gusts (only once off the ground) */
    float wind = a->on_ground ? 0 : env_wind(env, a->x, a->y, agl);
    a->wind = wind;
    if (!a->on_ground) {
        float turb = env_turbulence(env, a->x, agl);
        if (frand() < dt * 2.0f) {
            a->gust_u += (frand() - 0.5f) * turb;
            a->gust_v += (frand() - 0.5f) * turb * 0.8f;
        }
        a->gust_u *= 1.0f - dt * 0.8f;
        a->gust_v *= 1.0f - dt * 0.8f;
    } else {
        a->gust_u = a->gust_v = 0;
    }

    /* air flowing past the wing, in the plane's facing direction */
    float fx = a->u + a->gust_u, fy = a->vy - a->gust_v;
    float V = sqrtf(fx * fx + fy * fy);
    float gamma = V > 1.0f ? atan2f(fy, fx) : 0;
    float alpha = a->pitch - gamma;
    float flapfac = a->flaps / 3.0f;
    float astall = s->alpha_stall - 0.02f * flapfac;
    float clmax = s->cl0 + s->cla * astall + s->flap_cl * flapfac;
    float cl = s->cl0 + s->cla * alpha + s->flap_cl * flapfac;
    a->stall = 0;
    if (alpha > astall) {
        cl = clmax * fmaxf(0.45f, 1.0f - (alpha - astall) * 2.2f);
        a->stall = !a->on_ground && V > 3;
    } else if (cl < -clmax * 0.7f) {
        cl = -clmax * 0.7f;
    }
    float bank = a->turn_t > 0 && !a->on_ground ? sinf(a->turn_t * PI_F) : 0;
    float cd = s->cd0 + s->k_ind * cl * cl + s->flap_cd * flapfac + 0.6f * sinf(alpha) * sinf(alpha);
    if (s->retract && a->gear > 0.5f) cd += 0.012f;
    if (a->stall) cd += 0.08f;
    float q = 0.5f * rho * V * V;
    float lift = cl * q * s->wing_area * (1.0f - 0.25f * bank);
    float drag = cd * q * s->wing_area;

    /* engine */
    float thrust = 0;
    if (a->engine_on && a->fuel > 0) {
        float dens = rho / 1.225f;
        if (s->power > 0) {
            float t = s->power * 0.8f / (V > 1 ? V : 1);
            thrust = a->throttle * (t < s->thrust ? t : s->thrust) * powf(dens, 0.7f);
        } else {
            float vf = V / 300.0f;
            thrust = (0.03f + 0.97f * a->throttle) * s->thrust * powf(dens, 0.75f) * (1.0f - 0.3f * (vf > 1 ? 1 : vf));
        }
        a->fuel -= ac_burn_rate(a) * dt;
        if (a->fuel <= 0) {
            a->fuel = 0;
            a->engine_on = 0;
            a->fuel_out = 1;
            a->ap_on = 0;
        }
    }
    a->prop_spin += (a->engine_on ? 5 + a->throttle * 40 : 0) * dt;

    float m = ac_mass(a);
    float cp = cosf(a->pitch), sp = sinf(a->pitch);
    float Ff = thrust * cp, Fy = thrust * sp - m * G_ACC;
    if (V > 0.5f) {
        Ff += -drag * fx / V - lift * fy / V;
        Fy += -drag * fy / V + lift * fx / V;
    }
    a->g_load = lift / (m * G_ACC);
    a->aoa = alpha;
    a->vs_stall = sqrtf(2 * m * G_ACC / (rho * s->wing_area * clmax));

    /* pitch control */
    float vr = s->vr;
    float auth = clampf(q / (0.5f * 1.225f * vr * vr), 0.12f, 1.0f);
    float slope = (float)((world_surface(a->x + a->dir * 4.0) - world_surface(a->x - a->dir * 4.0)) / 8.0);
    float ground_ang = atanf(slope);
    if (a->on_ground) {
        float cmd = (V > 0.65f * vr) ? stick * s->pitch_rate * auth : 0;
        a->pitch_rate = cmd;
        a->pitch += cmd * dt;
        if (stick < 0.05f && V < 0.8f * vr) a->pitch += (ground_ang - a->pitch) * fminf(1, dt * 2);
        a->pitch = clampf(a->pitch, ground_ang, ground_ang + 0.26f);
    } else {
        float cmd = stick * s->pitch_rate * auth;
        if (a->stall) cmd -= (alpha - astall) * 2.5f + 0.12f;
        a->pitch_rate += (cmd - a->pitch_rate) * fminf(1, dt * 5);
        a->pitch = clampf(a->pitch + a->pitch_rate * dt, -1.3f, 1.3f);
    }

    /* ground contact forces */
    if (a->on_ground) {
        float N = -Fy > 0 ? -Fy : 0;
        Fy += N;
        Airport ap;
        int on_runway = airport_at(a->x, &ap);
        float mu = on_runway ? 0.02f : 0.06f;
        if (a->brakes) mu = 0.5f;
        float fric = mu * N;
        float du = Ff / m * dt;
        float u_new = a->u + du;
        float fd = fric / m * dt;
        if (u_new > fd) u_new -= fd;
        else if (u_new < -fd) u_new += fd;
        else u_new = 0;
        a->u = u_new;
        if (a->u < 0 && a->throttle < 0.05f) a->u = fmaxf(a->u, 0);   /* no rolling backwards on its own */
        a->vy += Fy / m * dt;
    } else {
        a->u += Ff / m * dt;
        a->vy += Fy / m * dt;
    }

    /* turning round */
    float hfac = 1;
    if (a->turn_t > 0) {
        float tt = a->on_ground ? 3.0f : 4.0f + s->length * 0.06f;
        a->turn_t += dt / tt;
        if (a->turn_t >= 1) {
            a->turn_t = 0;
            a->dir = -a->dir;
        } else {
            hfac = cosf(a->turn_t * PI_F);
        }
    }

    double vx = a->on_ground ? a->u * a->dir : a->u * a->dir * hfac + wind;
    a->gs = (float)vx;
    a->ias = V * sqrtf(rho / 1.225f);
    a->x += vx * dt;
    a->y += a->vy * dt;

    /* hitting the ground, landing, taking off */
    ground = world_surface(a->x);
    int water = world_is_water(a->x);
    float gh = a->gear > 0.5f ? s->gear_h : s->fus_h * 0.5f;
    double bottom = a->y - gh;
    Airport ap;
    int at_airport = airport_at(a->x, &ap);
    float slope_now = fabsf((float)((world_surface(a->x + 6) - world_surface(a->x - 6)) / 12.0));
    if (!a->on_ground) {
        /* nose into a hillside */
        float nx = (float)(a->x + a->dir * s->length * 0.5f * cp);
        double ny = a->y + sp * s->length * 0.5f - s->fus_h * 0.5f;
        if (ny < world_surface(nx) - 0.5 && !(at_airport && slope_now < 0.01f)) {
            crash(a, world_is_water(nx) ? "Flew into the sea" : "Flew into the terrain");
            return;
        }
    }
    if (bottom <= ground) {
        if (!a->on_ground) {
            float vs = a->vy;
            if (water) { crash(a, "Ditched in the water"); a->y = ground; return; }
            if (vs < -s->crash_vs) { crash(a, "Landed far too hard"); a->y = ground + gh; return; }
            if (s->retract && a->gear < 0.5f && a->u > 8) { crash(a, "Belly landing - the gear was up"); a->y = ground + gh; return; }
            if (a->pitch - ground_ang < -0.1f) { crash(a, "The nose hit the ground first"); a->y = ground + gh; return; }
            if (slope_now > 0.14f) { crash(a, "Hit the side of a hill"); a->y = ground + gh; return; }
            if (!at_airport && s->runway_need > 900 && a->u > 15) { crash(a, "Big planes need a runway"); a->y = ground + gh; return; }
            if (a->u > s->vr * 1.8f) { crash(a, "Touched down far too fast"); a->y = ground + gh; return; }
            a->on_ground = 1;
            a->touchdown = 1;
            a->touchdown_vs = vs;
            a->ap_on = 0;
        }
        a->y = ground + gh;
        if (a->vy < 0) a->vy = 0;
        if (water) { crash(a, "Rolled into the water"); return; }
        if (!at_airport && slope_now > 0.3f && fabsf(a->u) > 5) { crash(a, "Ran into rough ground"); return; }
    } else if (a->on_ground && bottom > ground + 0.05) {
        a->on_ground = 0;
    }
    if (a->on_ground && a->vy < 0) a->vy = 0;
}
