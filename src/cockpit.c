/* cockpit.c - three kinds of cockpit (light planes, turboprops, jets) built from boxes, with
 * instruments drawn into small textures every frame and controls that move when used */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "cockpit.h"
#include "tex.h"
#include "scene.h"
#include "world.h"

#define PI_F 3.14159265f

enum { CK_GA, CK_TURBOPROP, CK_JET };
enum { I_ASI, I_ATT, I_ALT, I_TC, I_HDG, I_VSI, I_RPM, I_FUEL, I_PFD, I_ND, I_EICAS, I_APDISP, I_COUNT };
enum { K_SWITCH, K_BUTTON, K_KNOB, K_PLUNGER, K_LEVER, K_GEAR, K_FLAPSW, K_PULL };
enum { FR_PLANE, FR_PANEL, FR_PEDESTAL, FR_OVERHEAD };

typedef struct {
    int kind, action, frame;
    float pos[3];            /* in its frame */
    float anim, press;
    Xform base;              /* in plane space */
    float sx, sy;            /* on screen (960 x 544) last frame, sy < 0 if not seen */
    u32 col;
    int index;               /* which engine lever, for looks */
} Ctl;

typedef struct {
    int built, kind;
    Mesh fixed;              /* panel, frame, glareshield */
    Mesh inst[I_COUNT];      /* faces of the instruments */
    Ctl ctl[40];
    int nctl;
    Xform fr[4];             /* frames in plane space */
    float eye[3];
    float yoke[2][3];
    int nyoke;
} Cockpit;

static Cockpit g_ck[NUM_PLANES];
static R3DTex *g_tex[I_COUNT];
static Mesh m_bat, m_plate, m_btn, m_btn_lit, m_knob, m_plunger, m_lever_thr, m_lever_flap, m_lever_park, m_gear, m_pull, m_yoke_col, m_yoke_wheel, m_flapsw;
static int g_parts_built;

/* ---------------------------------------------------------------- small helpers */

static px16 C(int r, int g, int b) { return PX16(r, g, b); }

static void tick(R3DTex *t, float cx, float cy, float r0, float r1, float a, float w, px16 c)
{
    cv_line(t, cx + sinf(a) * r0, cy - cosf(a) * r0, cx + sinf(a) * r1, cy - cosf(a) * r1, w, c);
}

static void dial(R3DTex *t)
{
    float c = t->w * 0.5f;
    cv_clear(t, C(52, 52, 58));
    cv_circle(t, c - 0.5f, c - 0.5f, c - 1, C(18, 18, 20));
    cv_ring(t, c - 0.5f, c - 0.5f, c - 1, 2, C(90, 90, 96));
}

static void needle(R3DTex *t, float a, float len, float w, px16 col)
{
    float c = t->w * 0.5f - 0.5f;
    cv_line(t, c, c, c + sinf(a) * len, c - cosf(a) * len, w, col);
    cv_circle(t, c, c, 2.5f, C(60, 60, 60));
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float wrap2pi(float a)
{
    while (a < 0) a += 2 * PI_F;
    while (a >= 2 * PI_F) a -= 2 * PI_F;
    return a;
}

/* sky above, ground below, turned by bank and moved by pitch; only inside the given box/circle */
static void horizon(R3DTex *t, int x0, int y0, int x1, int y1, float cx, float cy, float rad, float pitch, float bank, float ppr)
{
    float sb = sinf(bank), cb = cosf(bank);
    px16 sky = C(60, 125, 215), sky2 = C(90, 160, 235), gnd = C(140, 90, 45), gnd2 = C(110, 70, 35), line = C(240, 240, 240);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            float dx = x - cx, dy = y - cy;
            if (rad > 0 && dx * dx + dy * dy > rad * rad) continue;
            /* turn the point into the horizon's frame */
            float hy = dx * sb + dy * cb + pitch * ppr;   /* below the horizon when > 0 */
            float hx = dx * cb - dy * sb;
            px16 c = hy > 0 ? (hy > 14 ? gnd2 : gnd) : (hy < -14 ? sky2 : sky);
            if (fabsf(hy) < 0.7f) c = line;
            /* pitch lines every 10 degrees */
            float step = ppr * 0.1745f;
            float m = fmodf(fabsf(hy), step);
            if (fabsf(hy) > 2 && (m < 0.8f || m > step - 0.2f) && fabsf(hx) < (fmodf(fabsf(hy) + 1, step * 2) < step ? 8 : 4)) c = line;
            t->pix[y * t->w + x] = c;
        }
}

/* ---------------------------------------------------------------- the instruments */

static void draw_asi(R3DTex *t, float kt, float vmax)
{
    dial(t);
    float c = 31.5f;
    for (int k = 0; k <= 10; k++) tick(t, c, c, 23, 29, -2.6f + 5.2f * k / 10, k % 2 ? 1 : 2, C(230, 230, 230));
    needle(t, -2.6f + 5.2f * clampf(kt / vmax, 0, 1.05f), 26, 2, C(250, 250, 250));
    char b[8];
    snprintf(b, sizeof b, "%d", (int)(kt + 0.5f));
    cv_rect(t, 18, 40, 28, 10, C(10, 10, 10));
    cv_text_c(t, 32, 42, 1, C(250, 250, 250), b);
    cv_text_c(t, 32, 14, 1, C(170, 170, 170), "KT");
}

static void draw_att(R3DTex *t, float pitch, float bank)
{
    dial(t);
    horizon(t, 3, 3, 61, 61, 31.5f, 31.5f, 27, pitch, bank, 70);
    px16 o = C(250, 170, 30);
    cv_line(t, 14, 32, 26, 32, 2, o);
    cv_line(t, 38, 32, 50, 32, 2, o);
    cv_circle(t, 31.5f, 32, 2, o);
    tick(t, 31.5f, 31.5f, 23, 28, 0, 2, C(250, 250, 250));
    tick(t, 31.5f, 31.5f, 24, 28, -bank, 3, o);
}

static void draw_alt(R3DTex *t, float ft)
{
    dial(t);
    for (int k = 0; k < 10; k++) tick(t, 31.5f, 31.5f, 23, 29, k * 0.6283f, 2, C(230, 230, 230));
    needle(t, fmodf(ft, 10000) / 10000 * 2 * PI_F, 15, 3, C(220, 220, 220));
    needle(t, fmodf(ft, 1000) / 1000 * 2 * PI_F, 26, 2, C(250, 250, 250));
    char b[10];
    snprintf(b, sizeof b, "%d", (int)(ft / 10) * 10);
    cv_rect(t, 14, 40, 36, 10, C(10, 10, 10));
    cv_text_c(t, 32, 42, 1, C(250, 250, 250), b);
}

static void draw_tc(R3DTex *t, float turn, float slip)
{
    dial(t);
    float a = clampf(turn / 0.0524f, -1.6f, 1.6f) * 0.35f;   /* a standard turn tilts the plane by 20 degrees */
    float c = 31.5f;
    float ca = cosf(a), sa = sinf(a);
    cv_line(t, c - ca * 18, c - 2 - sa * 18, c + ca * 18, c - 2 + sa * 18, 3, C(250, 250, 250));
    cv_line(t, c, c - 2, c + sa * 7, c - 2 - ca * 7, 2, C(250, 250, 250));
    tick(t, c, c, 22, 28, -1.92f, 2, C(230, 230, 230));
    tick(t, c, c, 22, 28, 1.92f, 2, C(230, 230, 230));
    cv_rect(t, 18, 42, 28, 7, C(30, 30, 30));
    cv_circle(t, c + clampf(-slip * 40, -12, 12), 45.5f, 3, C(240, 240, 240));
}

static void draw_hdg(R3DTex *t, float hdg, float bug)
{
    dial(t);
    float c = 31.5f;
    for (int k = 0; k < 36; k++) {
        float a = k * 0.1745f - hdg;
        tick(t, c, c, k % 3 ? 25 : 22, 28, a, 1, C(230, 230, 230));
    }
    static const char *L[4] = {"N", "E", "S", "W"};
    for (int k = 0; k < 4; k++) {
        float a = k * PI_F * 0.5f - hdg;
        cv_text(t, (int)(c + sinf(a) * 17 - 2), (int)(c - cosf(a) * 17 - 3), 1, k ? C(240, 240, 240) : C(250, 160, 40), L[k]);
    }
    tick(t, c, c, 27, 31, bug - hdg, 3, C(250, 120, 40));
    /* the plane in the middle points up */
    cv_line(t, c, c - 8, c, c + 7, 2, C(250, 170, 30));
    cv_line(t, c - 6, c - 1, c + 6, c - 1, 2, C(250, 170, 30));
    tick(t, c, c, 26, 31, 0, 2, C(250, 170, 30));
}

static void draw_vsi(R3DTex *t, float fpm)
{
    dial(t);
    for (int k = -4; k <= 4; k++) tick(t, 31.5f, 31.5f, 23, 29, -PI_F / 2 + k * 0.38f, k % 2 ? 1 : 2, C(230, 230, 230));
    float a = -PI_F / 2 + clampf(fpm / 2000, -1, 1) * 1.52f;
    needle(t, a, 26, 2, C(250, 250, 250));
    cv_text(t, 36, 20, 1, C(160, 160, 160), "UP");
    cv_text(t, 36, 38, 1, C(160, 160, 160), "DN");
}

static void draw_small(R3DTex *t, float frac, const char *label, const char *val)
{
    dial(t);
    for (int k = 0; k <= 8; k++) tick(t, 31.5f, 31.5f, 22, 28, -2.2f + 4.4f * k / 8, 2, C(230, 230, 230));
    tick(t, 31.5f, 31.5f, 20, 28, -2.2f + 4.4f * 0.1f, 3, C(220, 40, 30));
    needle(t, -2.2f + 4.4f * clampf(frac, 0, 1.05f), 25, 2, C(250, 250, 250));
    cv_text_c(t, 32, 40, 1, C(170, 170, 170), label);
    cv_text_c(t, 32, 49, 1, C(240, 240, 240), val);
}

static void tape_num(R3DTex *t, int x, int y, px16 c, int v)
{
    char b[16];
    snprintf(b, sizeof b, "%d", v);
    cv_text(t, x, y, 1, c, b);
}

static void draw_pfd(R3DTex *t, const Aircraft *a, const CockpitInfo *in)
{
    cv_clear(t, C(8, 8, 12));
    horizon(t, 24, 12, 104, 100, 64, 56, 0, a->pitch, a->bank, 110);
    px16 o = C(250, 200, 40), w = C(240, 240, 240), g = C(60, 230, 90), m = C(220, 90, 230);
    cv_line(t, 38, 56, 56, 56, 3, o);
    cv_line(t, 72, 56, 90, 56, 3, o);
    cv_rect(t, 62, 54, 4, 4, o);
    /* flight path marker */
    float fpa = a->gs > 5 ? atan2f(a->vs, a->gs) : 0;
    float fy = 56 - (fpa - a->pitch) * 110;
    if (fy > 14 && fy < 98) cv_ring(t, 64, fy, 4, 1.5f, g);
    /* speed tape */
    float kt = a->ias * (in->metric ? 3.6f : 1.944f);
    cv_rect(t, 0, 12, 22, 88, C(40, 40, 48));
    for (int v = ((int)kt / 10 - 5) * 10; v <= kt + 50; v += 10) {
        float y = 56 - (v - kt) * 1.6f;
        if (y < 14 || y > 96 || v < 0) continue;
        cv_rect(t, 18, (int)y, 4, 1, w);
        if (v % 20 == 0) tape_num(t, 1, (int)y - 3, w, v);
    }
    if (a->ap_on) {
        float sy = 56 - (a->ap_spd * (in->metric ? 3.6f : 1.944f) - kt) * 1.6f;
        if (sy > 14 && sy < 96) cv_rect(t, 19, (int)sy - 2, 3, 5, m);
    }
    cv_rect(t, 0, 51, 24, 11, C(0, 0, 0));
    tape_num(t, 2, 53, w, (int)(kt + 0.5f));
    /* altitude tape */
    float alt = (float)a->y * (in->metric ? 1.0f : 3.281f);
    cv_rect(t, 106, 12, 22, 88, C(40, 40, 48));
    int st = in->metric ? 50 : 100;
    for (int v = ((int)alt / st - 5) * st; v <= alt + st * 6; v += st) {
        float y = 56 - (v - alt) * (8.0f / st);
        if (y < 14 || y > 96) continue;
        cv_rect(t, 106, (int)y, 4, 1, w);
        if (v % (st * 2) == 0) tape_num(t, 108, (int)y - 3, w, v / 10 * 10);
    }
    if (a->ap_on) {
        float ay = 56 - (a->ap_alt * (in->metric ? 1.0f : 3.281f) - alt) * (8.0f / st);
        ay = clampf(ay, 14, 96);
        cv_rect(t, 106, (int)ay - 2, 3, 5, m);
    }
    cv_rect(t, 104, 51, 24, 11, C(0, 0, 0));
    tape_num(t, 105, 53, w, (int)alt / 10 * 10);
    /* heading strip */
    float hd = a->heading * 57.2958f;
    cv_rect(t, 24, 104, 80, 24, C(40, 40, 48));
    for (int d = ((int)hd / 10 - 4) * 10; d <= hd + 40; d += 10) {
        float x = 64 + (d - hd) * 1.6f;
        if (x < 26 || x > 102) continue;
        cv_rect(t, (int)x, 104, 1, 4, w);
        int dd = ((d % 360) + 360) % 360;
        if (dd % 30 == 0) { char b[4]; snprintf(b, sizeof b, "%d", dd / 10); cv_text_c(t, (int)x, 110, 1, w, b); }
    }
    float bug = wrap2pi(a->ap_hdg) * 57.2958f - hd;
    if (bug > 180) bug -= 360;
    if (bug < -180) bug += 360;
    if (fabsf(bug) < 24) cv_rect(t, (int)(64 + bug * 1.6f) - 2, 104, 5, 3, m);
    cv_tri(t, 61, 100, 67, 100, 64, 105, o);
    /* modes */
    cv_rect(t, 0, 0, 128, 11, C(0, 0, 0));
    if (a->ap_on) {
        cv_text(t, 2, 2, 1, g, "AP");
        cv_text(t, 20, 2, 1, g, a->ap_mode == AP_NAV ? "NAV" : "HDG");
        cv_text(t, 46, 2, 1, g, fabsf(a->ap_alt - (float)a->y) < 30 ? "ALT" : "VS");
        cv_text(t, 70, 2, 1, g, "SPD");
    }
    if (in->tc > 1.5f) { char b[8]; snprintf(b, sizeof b, "%dX", (int)in->tc); cv_text(t, 100, 2, 1, o, b); }
    if (a->stall) cv_text_c(t, 64, 86, 1, C(250, 50, 40), "STALL");
}

static void draw_nd(R3DTex *t, const Aircraft *a, const CockpitInfo *in)
{
    cv_clear(t, C(6, 8, 12));
    px16 w = C(230, 230, 230), g = C(60, 230, 90), m = C(220, 90, 230), cy = C(80, 220, 230);
    float cx = 64, cyy = 108, r = 88;
    float hd = a->heading;
    for (int k = 0; k < 72; k++) {
        float ang = k * (PI_F / 36) - hd;
        if (fabsf(wrap2pi(ang + PI_F) - PI_F) > 1.0f) continue;
        tick(t, cx, cyy, k % 2 ? r - 4 : r - 7, r, ang, 1, w);
        if (k % 6 == 0) {
            char b[4];
            snprintf(b, sizeof b, "%d", k / 2);
            cv_text_c(t, (int)(cx + sinf(ang) * (r - 14)), (int)(cyy - cosf(ang) * (r - 14)) - 3, 1, w, b);
        }
    }
    cv_ring(t, cx, cyy, r * 0.5f, 1, C(80, 80, 90));
    /* the plane */
    cv_tri(t, cx - 5, cyy + 6, cx + 5, cyy + 6, cx, cyy - 6, C(250, 250, 250));
    /* where we're going */
    double range_m = 80000;
    if (in->has_dest) {
        double dx = in->dest_x - a->x, dz = in->dest_z - a->z;
        double dist = sqrt(dx * dx + dz * dz);
        float brg = atan2f((float)dx, (float)dz) - hd;
        float rr = (float)(dist / range_m) * r;
        float ex = cx + sinf(brg) * fminf(rr, r - 2), ey = cyy - cosf(brg) * fminf(rr, r - 2);
        cv_line(t, cx, cyy, ex, ey, 1.5f, m);
        if (rr < r) { cv_ring(t, ex, ey, 4, 1.5f, m); cv_text(t, (int)ex + 5, (int)ey - 3, 1, m, in->dest_code); }
        char b[24];
        float nm = (float)dist / (in->metric ? 1000.0f : 1852.0f);
        snprintf(b, sizeof b, "%s %.0f%s", in->dest_code, nm, in->metric ? "KM" : "NM");
        cv_text(t, 72, 2, 1, m, b);
    }
    /* heading bug and wind */
    float bug = a->ap_hdg - hd;
    tick(t, cx, cyy, r - 2, r + 4, bug, 3, m);
    char b[24];
    snprintf(b, sizeof b, "GS%d", (int)(a->gs * (in->metric ? 3.6f : 1.944f)));
    cv_text(t, 2, 2, 1, w, b);
    float ws = sqrtf(a->wind_x * a->wind_x + a->wind_z * a->wind_z);
    snprintf(b, sizeof b, "W%d", (int)(ws * (in->metric ? 3.6f : 1.944f)));
    cv_text(t, 2, 12, 1, cy, b);
    if (ws > 0.5f) {
        float wa = atan2f(a->wind_x, a->wind_z) - hd;
        cv_line(t, 28, 16, 28 + sinf(wa) * 8, 16 - cosf(wa) * 8, 1.5f, cy);
    }
    cv_text(t, 2, 118, 1, g, "80");
}

static void draw_eicas(R3DTex *t, const Aircraft *a, int engines)
{
    cv_clear(t, C(6, 8, 12));
    px16 w = C(230, 230, 230), g = C(60, 230, 90), am = C(250, 170, 40);
    cv_text(t, 2, 2, 1, w, "N1");
    for (int e = 0; e < engines && e < 4; e++) {
        int x = 6 + e * (52 / engines);
        int h = (int)(a->engine_rpm * 56);
        cv_rect(t, x, 14, 8, 58, C(40, 40, 48));
        cv_rect(t, x, 72 - h, 8, h, a->engine_on ? g : am);
    }
    char b[16];
    snprintf(b, sizeof b, "%d%%", (int)(a->engine_rpm * 100));
    cv_text(t, 4, 76, 1, w, b);
    snprintf(b, sizeof b, "F%.0fT", a->fuel / 1000.0f);
    if (a->fuel < 1000) snprintf(b, sizeof b, "F%dKG", (int)a->fuel);
    cv_text(t, 4, 88, 1, a->fuel_out ? am : w, b);
    snprintf(b, sizeof b, "FLP %d", a->flaps);
    cv_text(t, 4, 100, 1, w, b);
    const char *gs = a->gear > 0.99f ? "GEAR DN" : a->gear < 0.01f ? "GEAR UP" : "GEAR ..";
    cv_text(t, 4, 112, 1, a->gear > 0.99f ? g : a->gear < 0.01f ? w : am, gs);
}

static void draw_apdisp(R3DTex *t, const Aircraft *a, const CockpitInfo *in)
{
    cv_clear(t, C(8, 10, 8));
    px16 g = a->ap_on ? C(90, 250, 120) : C(60, 130, 70);
    char b[40];
    int spd = (int)(a->ap_spd * (in->metric ? 3.6f : 1.944f) + 0.5f);
    int hdg = ((int)(wrap2pi(a->ap_hdg) * 57.2958f + 0.5f)) % 360;
    if (hdg == 0) hdg = 360;
    int alt = (int)(a->ap_alt * (in->metric ? 1.0f : 3.281f) + 0.5f);
    alt = (alt + 50) / 100 * 100;
    snprintf(b, sizeof b, "%3d %s%03d %5d", spd, a->ap_mode == AP_NAV ? "N" : "H", hdg, alt);
    cv_text(t, 2, 4, 1, g, b);
}

/* ---------------------------------------------------------------- building */

static void glow_all(Mesh *m)
{
    mesh_glow_last(m, m->nv);
}

static void build_parts(void)
{
    u32 metal = RGB(185, 185, 190), black = RGB(25, 25, 28);
    mesh_init(&m_bat, NULL, 0);
    mesh_box(&m_bat, 0, 0, -0.022f, 0.005f, 0.005f, 0.022f, metal);
    mesh_box(&m_bat, 0, 0, -0.045f, 0.007f, 0.007f, 0.004f, RGB(230, 230, 235));
    mesh_init(&m_plate, NULL, 0);
    mesh_box(&m_plate, 0, 0, -0.003f, 0.014f, 0.02f, 0.003f, RGB(30, 30, 34));
    mesh_init(&m_btn, NULL, 0);
    mesh_box(&m_btn, 0, 0, -0.008f, 0.018f, 0.012f, 0.008f, RGB(70, 70, 76));
    mesh_init(&m_btn_lit, NULL, 0);
    mesh_box(&m_btn_lit, 0, 0, -0.008f, 0.018f, 0.012f, 0.008f, RGB(90, 255, 130));
    glow_all(&m_btn_lit);
    mesh_init(&m_knob, NULL, 0);
    {
        float z[3] = {0, -0.012f, -0.022f}, y[3] = {0, 0, 0}, r[3] = {0.017f, 0.016f, 0.013f};
        mesh_tube(&m_knob, 3, z, y, r, r, 8, 0, RGB(40, 40, 44), NULL, 1);
        mesh_box(&m_knob, 0, 0.009f, -0.023f, 0.002f, 0.006f, 0.002f, RGB(230, 230, 230));   /* pointer line */
    }
    mesh_init(&m_plunger, NULL, 0);
    mesh_box(&m_plunger, 0, 0, -0.04f, 0.004f, 0.004f, 0.04f, metal);
    mesh_box(&m_plunger, 0, 0, -0.085f, 0.016f, 0.016f, 0.01f, black);
    mesh_init(&m_lever_thr, NULL, 0);
    mesh_box(&m_lever_thr, 0, 0.09f, 0, 0.005f, 0.09f, 0.006f, metal);
    mesh_box(&m_lever_thr, 0, 0.185f, 0, 0.014f, 0.014f, 0.02f, black);
    mesh_init(&m_lever_flap, NULL, 0);
    mesh_box(&m_lever_flap, 0, 0.07f, 0, 0.004f, 0.07f, 0.005f, metal);
    mesh_box(&m_lever_flap, 0, 0.145f, 0, 0.018f, 0.008f, 0.02f, RGB(230, 230, 230));
    mesh_init(&m_lever_park, NULL, 0);
    mesh_box(&m_lever_park, 0, 0.05f, 0, 0.004f, 0.05f, 0.005f, metal);
    mesh_box(&m_lever_park, 0, 0.105f, 0, 0.012f, 0.012f, 0.012f, RGB(200, 40, 30));
    mesh_init(&m_gear, NULL, 0);
    mesh_box(&m_gear, 0, 0, -0.035f, 0.005f, 0.005f, 0.035f, metal);
    {
        float z[2] = {-0.07f, -0.085f}, y[2] = {0, 0}, r[2] = {0.016f, 0.016f};
        mesh_tube(&m_gear, 2, z, y, r, r, 8, 0, RGB(235, 235, 235), NULL, 1);
    }
    mesh_init(&m_flapsw, NULL, 0);
    mesh_box(&m_flapsw, 0, 0, -0.025f, 0.005f, 0.005f, 0.025f, metal);
    mesh_box(&m_flapsw, 0, 0, -0.05f, 0.016f, 0.006f, 0.008f, RGB(235, 235, 235));
    mesh_init(&m_pull, NULL, 0);
    mesh_box(&m_pull, 0, 0, -0.02f, 0.004f, 0.004f, 0.02f, metal);
    mesh_box(&m_pull, 0, 0, -0.045f, 0.025f, 0.008f, 0.006f, RGB(200, 40, 30));
    mesh_init(&m_yoke_col, NULL, 0);
    mesh_box(&m_yoke_col, 0, 0, 0.12f, 0.012f, 0.012f, 0.12f, RGB(40, 40, 44));
    mesh_init(&m_yoke_wheel, NULL, 0);
    mesh_box(&m_yoke_wheel, 0, 0, 0, 0.1f, 0.012f, 0.012f, RGB(30, 30, 33));
    mesh_box(&m_yoke_wheel, -0.1f, 0.035f, 0, 0.013f, 0.045f, 0.014f, RGB(30, 30, 33));
    mesh_box(&m_yoke_wheel, 0.1f, 0.035f, 0, 0.013f, 0.045f, 0.014f, RGB(30, 30, 33));
    mesh_box(&m_yoke_wheel, 0, 0.0f, -0.013f, 0.022f, 0.014f, 0.004f, RGB(170, 160, 140));
    Mesh *all[] = {&m_bat, &m_plate, &m_btn, &m_knob, &m_plunger, &m_lever_thr, &m_lever_flap, &m_lever_park, &m_gear, &m_flapsw, &m_pull, &m_yoke_col, &m_yoke_wheel};
    for (unsigned i = 0; i < sizeof all / sizeof all[0]; i++) glow_all(all[i]);
    int sizes[I_COUNT][2] = {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {7, 7}, {7, 7}, {6, 7}, {7, 4}};
    for (int i = 0; i < I_COUNT; i++) g_tex[i] = tex_new(sizes[i][0], sizes[i][1]);
    g_parts_built = 1;
}

static Xform frame_tilt(float ox, float oy, float oz, float t)
{
    Xform x;
    xf_identity(&x);
    x.x = ox; x.y = oy; x.z = oz;
    x.rot[0] = 1; x.rot[1] = 0; x.rot[2] = 0;
    x.rot[3] = 0; x.rot[4] = cosf(t); x.rot[5] = sinf(t);
    x.rot[6] = 0; x.rot[7] = -sinf(t); x.rot[8] = cosf(t);
    return x;
}

/* add a box given in a frame to the fixed mesh (in plane space) */
static void fbox(Cockpit *ck, int fr, float cx, float cy, float cz, float hx, float hy, float hz, u32 col)
{
    const Xform *f = &ck->fr[fr];
    float c[8][3];
    for (int k = 0; k < 8; k++) {
        float lx = cx + ((k & 1) ? hx : -hx), ly = cy + ((k & 2) ? hy : -hy), lz = cz + ((k & 4) ? hz : -hz);
        c[k][0] = (float)f->x + f->rot[0] * lx + f->rot[3] * ly + f->rot[6] * lz;
        c[k][1] = (float)f->y + f->rot[1] * lx + f->rot[4] * ly + f->rot[7] * lz;
        c[k][2] = (float)f->z + f->rot[2] * lx + f->rot[5] * ly + f->rot[8] * lz;
    }
    float mid[3] = {0, 0, 0};
    for (int k = 0; k < 8; k++) for (int i = 0; i < 3; i++) mid[i] += c[k][i] / 8;
    static const int F[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
    for (int f6 = 0; f6 < 6; f6++) mesh_quad(&ck->fixed, c[F[f6][0]], c[F[f6][1]], c[F[f6][2]], c[F[f6][3]], mid, NULL, col);
}

/* a solid between two points (a beam), square section of half size h */
static void beam(Cockpit *ck, const float *a, const float *b, float h, u32 col)
{
    float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float s[3] = {0, 1, 0};
    if (fabsf(d[1]) > fabsf(d[0]) + fabsf(d[2])) { s[0] = 1; s[1] = 0; }
    float u[3], v[3];
    v3_cross(u, d, s); v3_norm(u);
    v3_cross(v, d, u); v3_norm(v);
    float p[4][3];
    for (int k = 0; k < 4; k++) {
        float su = (k == 1 || k == 2) ? h : -h, sv = (k >= 2) ? h : -h;
        for (int i = 0; i < 3; i++) p[k][i] = a[i] + u[i] * su + v[i] * sv;
    }
    mesh_slab(&ck->fixed, p, d, col);
}

/* an instrument face: a square (w x h) on a frame at (cx, cy), facing the pilot */
static void face(Cockpit *ck, int fr, int inst, float cx, float cy, float w, float h)
{
    const Xform *f = &ck->fr[fr];
    float lp[4][2] = {{cx - w / 2, cy - h / 2}, {cx + w / 2, cy - h / 2}, {cx + w / 2, cy + h / 2}, {cx - w / 2, cy + h / 2}};
    float p[4][3];
    for (int k = 0; k < 4; k++) {
        float lz = -0.002f;
        p[k][0] = (float)f->x + f->rot[0] * lp[k][0] + f->rot[3] * lp[k][1] + f->rot[6] * lz;
        p[k][1] = (float)f->y + f->rot[1] * lp[k][0] + f->rot[4] * lp[k][1] + f->rot[7] * lz;
        p[k][2] = (float)f->z + f->rot[2] * lp[k][0] + f->rot[5] * lp[k][1] + f->rot[8] * lz;
    }
    float behind[3] = {(float)f->x + f->rot[6], (float)f->y + f->rot[7], (float)f->z + f->rot[8]};
    float uv[8] = {0, 1, 1, 1, 1, 0, 0, 0};
    Mesh *m = &ck->inst[inst];
    if (!m->tex) mesh_init(m, g_tex[inst], R3D_TEX);
    /* the face looks away from a point behind the panel, so toward the pilot */
    float mid[3] = {(p[0][0] + p[2][0]) / 2, (p[0][1] + p[2][1]) / 2, (p[0][2] + p[2][2]) / 2};
    float in[3] = {mid[0] + (behind[0] - (float)f->x), mid[1] + (behind[1] - (float)f->y), mid[2] + (behind[2] - (float)f->z)};
    mesh_quad(m, p[0], p[1], p[2], p[3], in, uv, RGB(128, 128, 128));
    mesh_glow_last(m, 4);
}

static void add_ctl(Cockpit *ck, int kind, int action, int fr, float x, float y, float z, int index)
{
    if (ck->nctl >= 40) return;
    Ctl *c = &ck->ctl[ck->nctl++];
    memset(c, 0, sizeof *c);
    c->kind = kind; c->action = action; c->frame = fr;
    c->pos[0] = x; c->pos[1] = y; c->pos[2] = z;
    c->index = index;
    Xform l;
    xf_identity(&l);
    l.x = x; l.y = y; l.z = z;
    xf_mul(&c->base, &ck->fr[fr], &l);
    if (kind == K_SWITCH || kind == K_FLAPSW) fbox(ck, fr, x, y, z - 0.003f, 0.014f, 0.02f, 0.003f, RGB(30, 30, 34));
    if (kind == K_KNOB) fbox(ck, fr, x, y, z - 0.002f, 0.022f, 0.022f, 0.002f, RGB(35, 35, 38));
}

static void build(Cockpit *ck, int type)
{
    const PlaneSpec *s = &PLANES[type];
    if (!g_parts_built) build_parts();
    tex_init();
    memset(ck, 0, sizeof *ck);
    ck->kind = s->engines == ENG_NOSE_PROP ? CK_GA : s->engines == ENG_WING_PROPS ? CK_TURBOPROP : CK_JET;
    mesh_init(&ck->fixed, NULL, 0);
    ac_eye(type, ck->eye);
    const float *E = ck->eye;
    float W = s->fus_h * (ck->kind == CK_GA ? 0.9f : 0.95f);
    float cw = fminf(W * 0.48f, 1.3f);       /* half width of the cockpit */
    int ga = ck->kind == CK_GA, jet = ck->kind == CK_JET;
    float pd = ga ? 0.6f : jet ? 0.72f : 0.7f;   /* eye to panel */
    float py0 = ga ? -0.30f : -0.33f;
    ck->fr[FR_PLANE] = (Xform){0, 0, 0, {1, 0, 0, 0, 1, 0, 0, 0, 1}};
    ck->fr[FR_PANEL] = frame_tilt(0, E[1] + py0, E[2] + pd, ga ? 0.2f : 0.14f);
    ck->fr[FR_PEDESTAL] = frame_tilt(0, E[1] - 0.52f, E[2] + 0.32f, -0.15f);
    ck->fr[FR_OVERHEAD] = frame_tilt(0, E[1] + 0.33f, E[2] + 0.12f, -1.25f);
    float hw = ga ? W * 0.46f : fminf(W * 0.42f, 0.95f);
    u32 panel = RGB(58, 58, 64), frame = RGB(70, 72, 78), dark = RGB(30, 30, 34), wall = RGB(110, 108, 104);

    /* panel and glareshield */
    fbox(ck, FR_PANEL, 0, -0.03f, 0.015f, hw, 0.19f, 0.015f, panel);
    fbox(ck, FR_PANEL, 0, 0.175f, -0.06f, hw, 0.015f, 0.09f, dark);
    /* below the panel, so no gap shows at the floor */
    fbox(ck, FR_PANEL, 0, -0.42f, 0.1f, hw, 0.2f, 0.1f, RGB(40, 40, 44));
    /* walls, floor, roof and window posts (plane space) */
    float zb = E[2] - 0.9f, zf = E[2] + pd + 0.05f;
    float ytop = E[1] + (ga ? 0.27f : 0.3f);
    float ysill = E[1] - (ga ? 0.16f : 0.22f);
    fbox(ck, FR_PLANE, -cw, (E[1] - 0.95f + ysill) / 2, (zb + zf) / 2, 0.03f, (ysill - (E[1] - 0.95f)) / 2, (zf - zb) / 2, wall);
    fbox(ck, FR_PLANE, cw, (E[1] - 0.95f + ysill) / 2, (zb + zf) / 2, 0.03f, (ysill - (E[1] - 0.95f)) / 2, (zf - zb) / 2, wall);
    fbox(ck, FR_PLANE, 0, E[1] - 0.97f, (zb + zf) / 2, cw, 0.02f, (zf - zb) / 2, RGB(50, 50, 55));
    fbox(ck, FR_PLANE, 0, ytop + 0.03f, (zb + E[2] + 0.25f) / 2, cw, 0.03f, (E[2] + 0.25f - zb) / 2, wall);
    {
        /* panel top corners to the roof */
        const Xform *p = &ck->fr[FR_PANEL];
        float topy = 0.19f;
        for (int side = -1; side <= 1; side += 2) {
            float a[3] = {side * hw * 0.98f, (float)p->y + p->rot[4] * topy, (float)p->z + p->rot[5] * topy};
            float b[3] = {side * cw * 0.95f, ytop, E[2] + 0.22f};
            beam(ck, a, b, 0.035f, frame);
            /* the post behind the side window */
            float c0[3] = {side * cw * 0.97f, ysill, E[2] - 0.35f}, c1[3] = {side * cw * 0.97f, ytop, E[2] - 0.35f};
            beam(ck, c0, c1, 0.04f, frame);
            /* window sill */
            float d0[3] = {side * cw * 0.97f, ysill, E[2] - 0.9f}, d1[3] = {side * cw * 0.97f, ysill, a[2]};
            beam(ck, d0, d1, 0.03f, frame);
        }
        if (!ga) {
            float a[3] = {0, (float)p->y + p->rot[4] * topy, (float)p->z + p->rot[5] * topy - 0.05f};
            float b[3] = {0, ytop, E[2] + 0.2f};
            beam(ck, a, b, 0.03f, frame);
        }
        /* the back wall */
        fbox(ck, FR_PLANE, 0, (E[1] - 0.95f + ytop) / 2, zb, cw, (ytop - (E[1] - 0.95f)) / 2, 0.03f, wall);
    }
    /* yokes */
    ck->yoke[0][0] = E[0]; ck->yoke[0][1] = E[1] - 0.43f; ck->yoke[0][2] = E[2] + (ga ? 0.4f : 0.47f);
    ck->nyoke = 1;
    if (!ga) {
        ck->yoke[1][0] = -E[0]; ck->yoke[1][1] = ck->yoke[0][1]; ck->yoke[1][2] = ck->yoke[0][2];
        ck->nyoke = 2;
    }

    if (ga) {
        float gx = E[0], r = 0.105f;
        int six[6] = {I_ASI, I_ATT, I_ALT, I_TC, I_HDG, I_VSI};
        for (int i = 0; i < 6; i++) face(ck, FR_PANEL, six[i], gx + (i % 3 - 1) * 0.115f, i < 3 ? 0.07f : -0.05f, r, r);
        face(ck, FR_PANEL, I_RPM, gx + 0.24f, 0.07f, 0.08f, 0.08f);
        face(ck, FR_PANEL, I_FUEL, gx + 0.24f, -0.05f, 0.08f, 0.08f);
        float ax = fminf(hw - 0.17f, gx + 0.47f);
        face(ck, FR_PANEL, I_APDISP, ax, 0.105f, 0.26f, 0.034f);
        add_ctl(ck, K_BUTTON, ACT_AP, FR_PANEL, ax - 0.1f, 0.05f, 0, 0);
        add_ctl(ck, K_BUTTON, ACT_AP_NAV, FR_PANEL, ax - 0.04f, 0.05f, 0, 0);
        add_ctl(ck, K_KNOB, ACT_HDG, FR_PANEL, ax + 0.03f, 0.05f, 0, 0);
        add_ctl(ck, K_KNOB, ACT_ALT, FR_PANEL, ax + 0.1f, 0.05f, 0, 0);
        add_ctl(ck, K_KNOB, ACT_SPD, FR_PANEL, ax + 0.1f, -0.01f, 0, 0);
        int sw[5] = {ACT_ENGINE, ACT_LT_NAV, ACT_LT_BCN, ACT_LT_STROBE, ACT_LT_LAND};
        for (int i = 0; i < 5; i++) add_ctl(ck, K_SWITCH, sw[i], FR_PANEL, gx - 0.14f + i * 0.065f, -0.165f, 0, 0);
        add_ctl(ck, K_PLUNGER, ACT_THROTTLE, FR_PANEL, gx + 0.25f, -0.15f, 0, 0);
        add_ctl(ck, K_FLAPSW, ACT_FLAPS, FR_PANEL, gx + 0.36f, -0.15f, 0, 0);
        add_ctl(ck, K_PULL, ACT_PARK, FR_PANEL, -hw + 0.06f, -0.17f, 0, 0);
    } else {
        /* pilot and copilot instruments */
        for (int side = -1; side <= 1; side += 2) {
            float gx = side * -E[0];
            if (jet) {
                face(ck, FR_PANEL, I_PFD, gx + side * 0.105f, 0.02f, 0.19f, 0.19f);
                face(ck, FR_PANEL, I_ND, gx + side * -0.105f, 0.02f, 0.19f, 0.19f);
            } else {
                int six[6] = {I_ASI, I_ATT, I_ALT, I_TC, I_HDG, I_VSI};
                for (int i = 0; i < 6; i++) face(ck, FR_PANEL, six[i], gx + (i % 3 - 1) * 0.125f, i < 3 ? 0.075f : -0.055f, 0.115f, 0.115f);
            }
        }
        if (jet) face(ck, FR_PANEL, I_EICAS, 0, 0.02f, 0.11f, 0.21f);
        else {
            face(ck, FR_PANEL, I_RPM, 0, 0.075f, 0.1f, 0.1f);
            face(ck, FR_PANEL, I_FUEL, 0, -0.04f, 0.1f, 0.1f);
        }
        /* the autopilot panel on top of the glareshield */
        fbox(ck, FR_PANEL, 0, 0.215f, -0.075f, 0.3f, 0.03f, 0.04f, RGB(48, 50, 56));
        face(ck, FR_PANEL, I_APDISP, 0, 0.226f, 0.3f, 0.035f);
        /* move those instrument faces to the front of the AP panel */
        {
            Mesh *m = &ck->inst[I_APDISP];
            const Xform *f = &ck->fr[FR_PANEL];
            for (int k = 0; k < m->nv; k++)
                for (int i = 0; i < 3; i++) m->v[k].p[i] += f->rot[6 + i] * -0.116f;
        }
        float mz = -0.116f;
        add_ctl(ck, K_BUTTON, ACT_AP, FR_PANEL, -0.25f, 0.215f, mz, 0);
        add_ctl(ck, K_BUTTON, ACT_AP_NAV, FR_PANEL, 0.25f, 0.215f, mz, 0);
        add_ctl(ck, K_KNOB, ACT_SPD, FR_PANEL, -0.1f, 0.198f, mz, 0);
        add_ctl(ck, K_KNOB, ACT_HDG, FR_PANEL, 0.0f, 0.198f, mz, 0);
        add_ctl(ck, K_KNOB, ACT_ALT, FR_PANEL, 0.1f, 0.198f, mz, 0);
        if (s->retract) add_ctl(ck, K_GEAR, ACT_GEAR, FR_PANEL, jet ? 0.0f : 0.1f, jet ? -0.135f : -0.12f, 0, 0);
        int sw[5] = {ACT_ENGINE, ACT_LT_NAV, ACT_LT_BCN, ACT_LT_STROBE, ACT_LT_LAND};
        if (jet) {
            fbox(ck, FR_OVERHEAD, 0, 0, 0.02f, 0.3f, 0.2f, 0.02f, panel);
            for (int i = 0; i < 5; i++) add_ctl(ck, K_SWITCH, sw[i], FR_OVERHEAD, -0.2f + i * 0.1f, 0.05f, 0, 0);
        } else {
            for (int i = 0; i < 5; i++) add_ctl(ck, K_SWITCH, sw[i], FR_PANEL, -0.16f + i * 0.08f, -0.175f, 0, 0);
        }
        /* the pedestal between the seats */
        fbox(ck, FR_PEDESTAL, 0, -0.25f, 0, 0.13f, 0.25f, 0.28f, RGB(45, 45, 50));
        int ne = s->num_engines;
        for (int e = 0; e < ne; e++) add_ctl(ck, K_LEVER, ACT_THROTTLE, FR_PEDESTAL, (e - (ne - 1) * 0.5f) * 0.038f, 0, 0.02f, e);
        add_ctl(ck, K_LEVER, ACT_FLAPS, FR_PEDESTAL, 0.1f, 0, -0.06f, 100);
        add_ctl(ck, K_LEVER, ACT_PARK, FR_PEDESTAL, -0.1f, 0, -0.1f, 200);
    }
    ck->built = 1;
}

static Cockpit *get(int type)
{
    if (type < 0 || type >= NUM_PLANES) type = 0;
    if (!g_ck[type].built) build(&g_ck[type], type);
    return &g_ck[type];
}

void cockpit_eye(int type, float *eye) { ac_eye(type, eye); }

/* ---------------------------------------------------------------- drawing */

static float target_of(const Ctl *c, const Aircraft *a)
{
    switch (c->action) {
    case ACT_THROTTLE: return a->throttle;
    case ACT_FLAPS: return a->flaps / 3.0f;
    case ACT_GEAR: return a->gear_down ? 1.0f : 0.0f;
    case ACT_PARK: return a->park_brake ? 1.0f : 0.0f;
    case ACT_ENGINE: return a->engine_on ? 1.0f : 0.0f;
    case ACT_LT_NAV: return (a->lights & LT_NAV) ? 1.0f : 0.0f;
    case ACT_LT_BCN: return (a->lights & LT_BEACON) ? 1.0f : 0.0f;
    case ACT_LT_STROBE: return (a->lights & LT_STROBE) ? 1.0f : 0.0f;
    case ACT_LT_LAND: return (a->lights & LT_LANDING) ? 1.0f : 0.0f;
    case ACT_HDG: return a->ap_hdg * 4.0f;
    case ACT_ALT: return a->ap_alt / 30.48f * 0.25f;
    case ACT_SPD: return a->ap_spd * 0.25f;
    }
    return 0;
}

static int lit_of(const Ctl *c, const Aircraft *a)
{
    if (c->action == ACT_AP) return a->ap_on;
    if (c->action == ACT_AP_NAV) return a->ap_mode == AP_NAV;
    return 0;
}

static int g_type_drawn = -1;

void cockpit_draw(const Aircraft *a, const Xform *plane, const CockpitInfo *in, float dt)
{
    Cockpit *ck = get(a->type);
    const PlaneSpec *s = &PLANES[a->type];
    g_type_drawn = a->type;
    int metric = in->metric;
    /* instruments */
    float kt = a->ias * (metric ? 3.6f : 1.944f);
    float vmax = (s->power > 0 ? s->cruise_spd * 1.6f : 300) * (metric ? 3.6f : 1.944f);
    if (s->power > 0 && s->cabin == 0 && s->num_engines == 1) vmax = s->cruise_spd * 1.8f * (metric ? 3.6f : 1.944f);
    if (ck->inst[I_ASI].nv) draw_asi(g_tex[I_ASI], kt, vmax);
    if (ck->inst[I_ATT].nv) draw_att(g_tex[I_ATT], a->pitch, a->bank);
    if (ck->inst[I_ALT].nv) draw_alt(g_tex[I_ALT], (float)a->y * (metric ? 1.0f : 3.281f));
    if (ck->inst[I_TC].nv) draw_tc(g_tex[I_TC], a->rate[2] * cosf(a->bank) + a->rate[0] * sinf(a->bank), a->slip);
    if (ck->inst[I_HDG].nv) draw_hdg(g_tex[I_HDG], a->heading, a->ap_hdg);
    if (ck->inst[I_VSI].nv) draw_vsi(g_tex[I_VSI], a->vs * 196.85f);
    if (ck->inst[I_RPM].nv) {
        char b[8];
        snprintf(b, sizeof b, "%d", (int)(a->engine_rpm * (s->power > 0 && s->num_engines == 1 ? 2700 : 100)));
        draw_small(g_tex[I_RPM], a->engine_rpm, s->num_engines == 1 ? "RPM" : "TQ%", b);
    }
    if (ck->inst[I_FUEL].nv) {
        char b[10];
        snprintf(b, sizeof b, "%d", (int)(a->fuel * (s->fuel_max < 500 ? 1.0f / 0.72f : 1.0f)));
        draw_small(g_tex[I_FUEL], a->fuel / s->fuel_max, s->fuel_max < 500 ? "FUEL L" : "FUEL KG", b);
    }
    if (ck->inst[I_PFD].nv) draw_pfd(g_tex[I_PFD], a, in);
    if (ck->inst[I_ND].nv) draw_nd(g_tex[I_ND], a, in);
    if (ck->inst[I_EICAS].nv) draw_eicas(g_tex[I_EICAS], a, s->num_engines);
    draw_apdisp(g_tex[I_APDISP], a, in);

    float light = 0.3f + 0.7f * in->daylight;
    float inst_light = fmaxf(light, 0.85f);
    mesh_draw_ex(&ck->fixed, plane, NULL, 0, light);
    for (int i = 0; i < I_COUNT; i++)
        if (ck->inst[i].nv) mesh_draw_ex(&ck->inst[i], plane, g_tex[i], R3D_TEX, inst_light);

    /* yokes: pull back for nose up, turn for bank */
    for (int y = 0; y < ck->nyoke; y++) {
        Xform yk = *plane, w;
        float lz = ck->yoke[y][2] - a->elev * 0.06f;
        yk.x += plane->rot[0] * ck->yoke[y][0] + plane->rot[3] * ck->yoke[y][1] + plane->rot[6] * lz;
        yk.y += plane->rot[1] * ck->yoke[y][0] + plane->rot[4] * ck->yoke[y][1] + plane->rot[7] * lz;
        yk.z += plane->rot[2] * ck->yoke[y][0] + plane->rot[5] * ck->yoke[y][1] + plane->rot[8] * lz;
        mesh_draw_ex(&m_yoke_col, &yk, NULL, 0, light);
        xf_local(&w, &yk, 0, 0, 0, 2, a->ail * 0.8f);
        mesh_draw_ex(&m_yoke_wheel, &w, NULL, 0, light);
    }

    /* controls: ease toward what the plane is set to, then draw */
    float k = fminf(1, dt * 10);
    for (int i = 0; i < ck->nctl; i++) {
        Ctl *c = &ck->ctl[i];
        float tgt = target_of(c, a);
        if (c->kind == K_KNOB) {
            float d = tgt - c->anim;
            if (fabsf(d) > 6) c->anim = tgt;   /* big jump: no spinning */
            else c->anim += d * k;
        } else {
            c->anim += (tgt - c->anim) * fminf(1, dt * 7);
        }
        c->press -= dt * 4;
        if (c->press < 0) c->press = 0;
        Xform b, m;
        xf_mul(&b, plane, &c->base);
        const Mesh *mesh = NULL;
        switch (c->kind) {
        case K_SWITCH:
            xf_local(&m, &b, 0, 0, 0, 0, -(c->anim * 2 - 1) * 0.45f);
            mesh = &m_bat;
            break;
        case K_FLAPSW:
            xf_local(&m, &b, 0, 0, 0, 0, (c->anim - 0.5f) * 0.9f);
            mesh = &m_flapsw;
            break;
        case K_BUTTON:
            m = b;
            {
                float d = sinf(fminf(c->press, 1) * PI_F) * 0.007f;
                m.x += b.rot[6] * d; m.y += b.rot[7] * d; m.z += b.rot[8] * d;
            }
            mesh = lit_of(c, a) ? &m_btn_lit : &m_btn;
            break;
        case K_KNOB:
            xf_local(&m, &b, 0, 0, 0, 2, c->anim);
            {
                float d = sinf(fminf(c->press, 1) * PI_F) * 0.004f;
                m.x += b.rot[6] * d; m.y += b.rot[7] * d; m.z += b.rot[8] * d;
            }
            mesh = &m_knob;
            break;
        case K_PLUNGER:
            m = b;
            {
                float d = (1 - c->anim) * 0.06f;   /* pushed in = full power */
                m.x -= b.rot[6] * d; m.y -= b.rot[7] * d; m.z -= b.rot[8] * d;
            }
            mesh = &m_plunger;
            break;
        case K_PULL:
            m = b;
            {
                float d = c->anim * 0.05f;
                m.x -= b.rot[6] * d; m.y -= b.rot[7] * d; m.z -= b.rot[8] * d;
            }
            mesh = &m_pull;
            break;
        case K_GEAR:
            xf_local(&m, &b, 0, 0, 0, 0, (c->anim - 0.5f) * 0.9f);
            mesh = &m_gear;
            break;
        case K_LEVER: {
            float ang = c->action == ACT_FLAPS ? (c->anim - 0.5f) * 0.9f : -(c->anim - 0.5f) * 0.9f;
            xf_local(&m, &b, 0, 0, 0, 0, ang);
            mesh = c->action == ACT_THROTTLE ? &m_lever_thr : c->action == ACT_FLAPS ? &m_lever_flap : &m_lever_park;
            break;
        }
        }
        if (mesh) mesh_draw_ex(mesh, &m, NULL, 0, mesh == &m_btn_lit ? 1.0f : light);
        /* remember where it is on the screen, for touching */
        float sx, sy, dep;
        if (r3d_project(b.x, b.y, b.z, &sx, &sy, &dep) && dep > 0.05f) {
            c->sx = sx * (960.0f / R3D_W);
            c->sy = sy * (544.0f / R3D_H);
        } else {
            c->sx = -1000;
            c->sy = -1000;
        }
    }
}

/* ---------------------------------------------------------------- touching */

static int g_active = -1;
static float g_hold, g_label_t;
static int g_label_ctl = -1;

static int find(float tx, float ty)
{
    if (g_type_drawn < 0) return -1;
    Cockpit *ck = get(g_type_drawn);
    int best = -1;
    float bd = 40 * 40;
    for (int i = 0; i < ck->nctl; i++) {
        Ctl *c = &ck->ctl[i];
        float dx = c->sx - tx, dy = c->sy - ty, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int act_of(Ctl *c, float tx, float ty, int *delta)
{
    *delta = 0;
    switch (c->kind) {
    case K_KNOB: *delta = tx < c->sx ? -1 : 1; break;
    case K_PLUNGER: *delta = ty < c->sy ? 1 : -1; break;
    case K_LEVER:
        if (c->action == ACT_THROTTLE) *delta = ty < c->sy - 6 ? 1 : -1;
        else if (c->action == ACT_FLAPS) *delta = ty < c->sy - 6 ? -1 : 1;
        break;
    case K_FLAPSW: *delta = ty < c->sy ? -1 : 1; break;
    }
    c->press = 1;
    return c->action;
}

int cockpit_touch(int tapped, int touching, float tx, float ty, float dt, int *delta)
{
    *delta = 0;
    g_label_t -= dt;
    if (!touching) { g_active = -1; return ACT_NONE; }
    if (g_type_drawn < 0) return ACT_NONE;
    Cockpit *ck = get(g_type_drawn);
    if (tapped) {
        g_active = find(tx, ty);
        g_hold = 0;
        if (g_active < 0) return ACT_NONE;
        g_label_ctl = g_active;
        g_label_t = 2.0f;
        return act_of(&ck->ctl[g_active], tx, ty, delta);
    }
    if (g_active < 0) return ACT_NONE;
    Ctl *c = &ck->ctl[g_active];
    g_label_t = 2.0f;
    /* knobs and throttles repeat while held */
    int repeats = c->kind == K_KNOB || c->kind == K_PLUNGER || (c->kind == K_LEVER && c->action == ACT_THROTTLE);
    if (!repeats) return ACT_NONE;
    float before = g_hold;
    g_hold += dt;
    float start = 0.35f, step = g_hold > 1.5f ? 0.04f : 0.09f;
    if (g_hold > start && floorf((g_hold - start) / step) != floorf((before - start) / step)) return act_of(c, tx, ty, delta);
    return ACT_NONE;
}

static const char *NAMES[ACT_COUNT] = {"", "Throttle", "Flaps", "Landing gear", "Parking brake", "Engine",
    "Navigation lights", "Beacon", "Strobe lights", "Landing lights", "Autopilot", "Autopilot NAV (fly to job)",
    "Autopilot heading", "Autopilot altitude", "Autopilot speed"};

const char *cockpit_label(const Aircraft *a)
{
    static char buf[64];
    if (g_label_t <= 0 || g_label_ctl < 0 || g_type_drawn != a->type) return NULL;
    Cockpit *ck = get(a->type);
    if (g_label_ctl >= ck->nctl) return NULL;
    const Ctl *c = &ck->ctl[g_label_ctl];
    const char *n = NAMES[c->action];
    switch (c->action) {
    case ACT_THROTTLE: snprintf(buf, sizeof buf, "%s %d%%", n, (int)(a->throttle * 100 + 0.5f)); break;
    case ACT_FLAPS: snprintf(buf, sizeof buf, "%s %d", n, a->flaps); break;
    case ACT_GEAR: snprintf(buf, sizeof buf, "%s %s", n, a->gear_down ? "DOWN" : "UP"); break;
    case ACT_HDG: snprintf(buf, sizeof buf, "%s %03d", n, ((int)(wrap2pi(a->ap_hdg) * 57.2958f + 0.5f)) % 360); break;
    case ACT_ALT: snprintf(buf, sizeof buf, "%s", n); break;
    case ACT_SPD: snprintf(buf, sizeof buf, "%s", n); break;
    case ACT_AP: snprintf(buf, sizeof buf, "%s %s", n, a->ap_on ? "ON" : "OFF"); break;
    case ACT_AP_NAV: snprintf(buf, sizeof buf, "%s %s", n, a->ap_mode == AP_NAV ? "ON" : "OFF"); break;
    default: snprintf(buf, sizeof buf, "%s %s", n, target_of(c, a) > 0.5f ? "ON" : "OFF"); break;
    }
    return buf;
}

void cockpit_pressed(int action)
{
    if (g_type_drawn < 0) return;
    Cockpit *ck = get(g_type_drawn);
    for (int i = 0; i < ck->nctl; i++)
        if (ck->ctl[i].action == action) ck->ctl[i].press = 1;
}
