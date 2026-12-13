/* planes.c - plane data and vector drawing */
#include <math.h>
#include "planes.h"

const PlaneSpec PLANES[NUM_PLANES] = {
    {   .name = "Sparrow", .role = "Two-seat trainer. Slow, forgiving, short range.",
        .length = 7.0f, .fus_h = 1.3f, .nose_len = 0.16f, .tail_len = 0.42f, .fin_h = 1.2f,
        .wing_x = 0.12f, .chord = 1.6f, .high_wing = 1, .engines = ENG_NOSE_PROP, .num_engines = 1,
        .windows = 0, .col_body = RGB(250, 200, 40), .col_stripe = RGB(30, 30, 30), .col_tail = RGB(200, 40, 30),
        .mass_empty = 430, .fuel_max = 40, .payload_max = 120, .seats = 1,
        .wing_area = 16.5f, .cl0 = 0.30f, .cla = 5.0f, .alpha_stall = 0.27f, .cd0 = 0.032f, .k_ind = 0.055f,
        .flap_cl = 0.5f, .flap_cd = 0.03f,
        .power = 60000, .thrust = 1700, .fuel_burn = 0.0055f,
        .vr = 20, .pitch_rate = 0.9f, .gear_h = 1.45f, .retract = 0, .runway_need = 250, .crash_vs = 3.8f,
        .cabin = 0, .cruise_alt = 600, .cruise_spd = 42, .climb_rate = 3.5f,
        .unlock_points = 0, .range_km = 300, .value = 40000 },
    {   .name = "Kestrel", .role = "Four-seat tourer. Faster and carries more.",
        .length = 8.6f, .fus_h = 1.5f, .nose_len = 0.17f, .tail_len = 0.40f, .fin_h = 1.4f,
        .wing_x = 0.10f, .chord = 1.5f, .high_wing = 1, .engines = ENG_NOSE_PROP, .num_engines = 1,
        .windows = 0, .col_body = RGB(240, 242, 245), .col_stripe = RGB(30, 90, 190), .col_tail = RGB(30, 90, 190),
        .mass_empty = 820, .fuel_max = 160, .payload_max = 360, .seats = 3,
        .wing_area = 16.2f, .cl0 = 0.30f, .cla = 5.0f, .alpha_stall = 0.27f, .cd0 = 0.027f, .k_ind = 0.05f,
        .flap_cl = 0.7f, .flap_cd = 0.04f,
        .power = 170000, .thrust = 3300, .fuel_burn = 0.016f,
        .vr = 27, .pitch_rate = 0.8f, .gear_h = 1.55f, .retract = 0, .runway_need = 450, .crash_vs = 3.5f,
        .cabin = 0, .cruise_alt = 1500, .cruise_spd = 62, .climb_rate = 4.0f,
        .unlock_points = 30, .range_km = 750, .value = 120000 },
    {   .name = "Otter", .role = "Rugged twin turboprop for bush cargo and 18 passengers.",
        .length = 15.8f, .fus_h = 2.0f, .nose_len = 0.13f, .tail_len = 0.36f, .fin_h = 3.2f,
        .wing_x = 0.08f, .chord = 2.0f, .high_wing = 1, .engines = ENG_WING_PROPS, .num_engines = 2,
        .windows = 1, .col_body = RGB(235, 235, 230), .col_stripe = RGB(200, 40, 40), .col_tail = RGB(200, 40, 40),
        .mass_empty = 3400, .fuel_max = 1150, .payload_max = 1800, .seats = 18,
        .wing_area = 39, .cl0 = 0.30f, .cla = 5.2f, .alpha_stall = 0.26f, .cd0 = 0.030f, .k_ind = 0.05f,
        .flap_cl = 0.8f, .flap_cd = 0.05f,
        .power = 900000, .thrust = 14000, .fuel_burn = 0.09f,
        .vr = 33, .pitch_rate = 0.6f, .gear_h = 2.0f, .retract = 0, .runway_need = 500, .crash_vs = 3.5f,
        .cabin = 0, .cruise_alt = 3000, .cruise_spd = 78, .climb_rate = 6.0f,
        .unlock_points = 120, .range_km = 1300, .value = 900000 },
    {   .name = "Comet", .role = "Business jet. High and fast, crosses oceans.",
        .length = 17.0f, .fus_h = 2.0f, .nose_len = 0.20f, .tail_len = 0.33f, .fin_h = 3.0f,
        .wing_x = -0.05f, .chord = 2.6f, .high_wing = 0, .engines = ENG_TAIL_JETS, .num_engines = 2,
        .windows = 1, .col_body = RGB(220, 224, 230), .col_stripe = RGB(200, 160, 50), .col_tail = RGB(40, 44, 60),
        .mass_empty = 6200, .fuel_max = 3000, .payload_max = 900, .seats = 8,
        .wing_area = 31, .cl0 = 0.20f, .cla = 5.5f, .alpha_stall = 0.24f, .cd0 = 0.022f, .k_ind = 0.045f,
        .flap_cl = 0.9f, .flap_cd = 0.06f,
        .power = 0, .thrust = 32000, .fuel_burn = 0.20f,
        .vr = 55, .pitch_rate = 0.45f, .gear_h = 1.9f, .retract = 1, .runway_need = 1300, .crash_vs = 3.2f,
        .cabin = 1, .cabin_front = 3.8f, .cabin_back = -4.6f,
        .cruise_alt = 11000, .cruise_spd = 215, .climb_rate = 12.0f,
        .unlock_points = 350, .range_km = 3500, .value = 9000000 },
    {   .name = "Albatross", .role = "70-seat turboprop airliner. Walk the cabin in flight.",
        .length = 27.2f, .fus_h = 2.8f, .nose_len = 0.12f, .tail_len = 0.30f, .fin_h = 4.5f,
        .wing_x = 0.02f, .chord = 2.6f, .high_wing = 1, .engines = ENG_WING_PROPS, .num_engines = 2,
        .windows = 1, .col_body = RGB(245, 246, 248), .col_stripe = RGB(20, 150, 150), .col_tail = RGB(20, 150, 150),
        .mass_empty = 13500, .fuel_max = 5000, .payload_max = 7400, .seats = 70,
        .wing_area = 61, .cl0 = 0.30f, .cla = 5.5f, .alpha_stall = 0.25f, .cd0 = 0.027f, .k_ind = 0.045f,
        .flap_cl = 1.0f, .flap_cd = 0.06f,
        .power = 4100000, .thrust = 62000, .fuel_burn = 0.26f,
        .vr = 52, .pitch_rate = 0.35f, .gear_h = 2.6f, .retract = 1, .runway_need = 1300, .crash_vs = 3.0f,
        .cabin = 1, .cabin_front = 8.0f, .cabin_back = -7.5f,
        .cruise_alt = 6500, .cruise_spd = 140, .climb_rate = 8.0f,
        .unlock_points = 800, .range_km = 1800, .value = 25000000 },
    {   .name = "Atlas 32", .role = "180-seat jet airliner. Needs a big runway.",
        .length = 37.6f, .fus_h = 4.0f, .nose_len = 0.10f, .tail_len = 0.28f, .fin_h = 6.0f,
        .wing_x = 0.0f, .chord = 4.5f, .high_wing = 0, .engines = ENG_WING_JETS, .num_engines = 2,
        .windows = 1, .col_body = RGB(246, 247, 250), .col_stripe = RGB(25, 45, 110), .col_tail = RGB(240, 120, 30),
        .mass_empty = 42000, .fuel_max = 19000, .payload_max = 18000, .seats = 180,
        .wing_area = 122, .cl0 = 0.25f, .cla = 5.7f, .alpha_stall = 0.24f, .cd0 = 0.021f, .k_ind = 0.043f,
        .flap_cl = 1.1f, .flap_cd = 0.07f,
        .power = 0, .thrust = 240000, .fuel_burn = 1.05f,
        .vr = 72, .pitch_rate = 0.25f, .gear_h = 3.4f, .retract = 1, .runway_need = 2000, .crash_vs = 3.0f,
        .cabin = 1, .cabin_front = 13.0f, .cabin_back = -12.5f,
        .cruise_alt = 11000, .cruise_spd = 230, .climb_rate = 12.0f,
        .unlock_points = 1800, .range_km = 5500, .value = 100000000 },
    {   .name = "Titan", .role = "Giant four-engine jet. Flies across the world.",
        .length = 70.6f, .fus_h = 6.5f, .nose_len = 0.09f, .tail_len = 0.24f, .fin_h = 12.0f,
        .wing_x = -0.02f, .chord = 8.5f, .high_wing = 0, .engines = ENG_WING_JETS, .num_engines = 4,
        .windows = 1, .col_body = RGB(248, 248, 250), .col_stripe = RGB(110, 50, 160), .col_tail = RGB(110, 50, 160),
        .mass_empty = 180000, .fuel_max = 170000, .payload_max = 110000, .seats = 416,
        .wing_area = 525, .cl0 = 0.25f, .cla = 5.7f, .alpha_stall = 0.24f, .cd0 = 0.021f, .k_ind = 0.043f,
        .flap_cl = 1.1f, .flap_cd = 0.07f,
        .power = 0, .thrust = 1080000, .fuel_burn = 4.2f,
        .vr = 82, .pitch_rate = 0.18f, .gear_h = 4.8f, .retract = 1, .runway_need = 3000, .crash_vs = 3.0f,
        .cabin = 1, .cabin_front = 27.0f, .cabin_back = -24.0f,
        .cruise_alt = 10500, .cruise_spd = 250, .climb_rate = 10.0f,
        .unlock_points = 4000, .range_km = 13000, .value = 350000000 },
};

void xf_point(const PlaneXf *xf, float lx, float ly, float *ox, float *oy)
{
    float c = cosf(xf->pitch), s = sinf(xf->pitch);
    float wx = (lx * c - ly * s) * xf->fx;
    float wy = lx * s + ly * c;
    /* while turning, squash along the body but keep the height */
    *ox = xf->sx + wx * xf->scale;
    *oy = xf->sy - wy * xf->scale;
}

/* helpers that draw in the plane's own coordinates */
static const PlaneXf *X;
static float g_light = 1;

static u32 paint(u32 c) { return col_mul(c, g_light, g_light, g_light * 1.02f + 0.03f); }

static void lpoly(const float *pts, int n, u32 c)
{
    float s[32];
    for (int i = 0; i < n && i < 16; i++) xf_point(X, pts[i * 2], pts[i * 2 + 1], &s[i * 2], &s[i * 2 + 1]);
    gfx_poly(s, n, c);
}

static void lquad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, u32 c)
{
    float p[8] = {x0, y0, x1, y1, x2, y2, x3, y3};
    lpoly(p, 4, c);
}

static void lrect(float x0, float y0, float x1, float y1, u32 c) { lquad(x0, y0, x1, y0, x1, y1, x0, y1, c); }

static void lellipse(float cx, float cy, float rx, float ry, u32 c)
{
    float p[32];
    for (int i = 0; i < 16; i++) {
        float a = i * 6.2831853f / 16;
        p[i * 2] = cx + cosf(a) * rx;
        p[i * 2 + 1] = cy + sinf(a) * ry;
    }
    lpoly(p, 16, c);
}

static void lline(float x0, float y0, float x1, float y1, float wm, u32 c)
{
    float a, b, d, e;
    xf_point(X, x0, y0, &a, &b);
    xf_point(X, x1, y1, &d, &e);
    float w = wm * X->scale;
    if (w < 1.2f) w = 1.2f;
    gfx_line(a, b, d, e, w, c);
}

static void lcircle(float cx, float cy, float r, u32 c)
{
    float a, b;
    xf_point(X, cx, cy, &a, &b);
    float rr = r * X->scale;
    gfx_circle(a, b, rr < 1.0f ? 1.0f : rr, c);
}

static void glow(float lx, float ly, float r_px, u32 c)
{
    float a, b;
    xf_point(X, lx, ly, &a, &b);
    gfx_circle(a, b, r_px * 2.6f, col_alpha(c, 50));
    gfx_circle(a, b, r_px, c);
}

/* fuselage outline used by both the outside and cabin views */
static void fuselage(const PlaneSpec *p, u32 body, u32 belly)
{
    float L = p->length, H = p->fus_h;
    float xb1 = L / 2 - L * p->nose_len, xb0 = -L / 2 + L * p->tail_len;
    /* main tube */
    lrect(xb0, -H / 2, xb1, H / 2, body);
    /* nose: half an ellipse, slightly drooped */
    float pts[24];
    int n = 0;
    float nl = L * p->nose_len;
    for (int i = 0; i <= 10; i++) {
        float a = -1.5707963f + i * 3.14159265f / 10;
        pts[n * 2] = xb1 + cosf(a) * nl;
        pts[n * 2 + 1] = sinf(a) * H / 2 - (1 - fabsf(sinf(a))) * H * 0.12f;
        n++;
    }
    pts[n * 2] = xb1; pts[n * 2 + 1] = H / 2; n++;
    /* fan from the middle of the nose base */
    for (int i = 0; i + 1 < n - 1; i++) {
        float tri[6] = {xb1, 0, pts[i * 2], pts[i * 2 + 1], pts[i * 2 + 2], pts[i * 2 + 3]};
        lpoly(tri, 3, body);
    }
    /* tail cone: top stays level, bottom sweeps up */
    lquad(xb0, H / 2, xb0, -H / 2, -L / 2, H * 0.22f, -L / 2, H * 0.5f, body);
    /* belly shade */
    lquad(xb0 + 0.3f, -H / 2, xb1, -H / 2, xb1, -H * 0.32f, xb0 + 0.3f, -H * 0.32f, belly);
}

void plane_draw(const PlaneSpec *p, const PlaneXf *xf, const PlaneLook *look)
{
    X = xf;
    g_light = 0.25f + 0.75f * look->light;
    float L = p->length, H = p->fus_h, C = p->chord;
    float xb1 = L / 2 - L * p->nose_len, xb0 = -L / 2 + L * p->tail_len;
    float wx = p->wing_x * L;
    u32 body = paint(p->col_body), stripe = paint(p->col_stripe), tail = paint(p->col_tail);
    u32 dark = paint(RGB(60, 64, 72)), belly = paint(col_mul(p->col_body, 0.82f, 0.82f, 0.85f));
    u32 glass = paint(RGB(40, 60, 90));
    u32 wingc = paint(col_mul(p->col_body, 0.75f, 0.75f, 0.78f));
    if (look->crashed) body = belly = paint(RGB(70, 66, 60)), stripe = tail = paint(RGB(40, 38, 36));

    /* gear (drawn first so the body covers the top of the struts) */
    if (look->gear > 0.02f) {
        float g = look->gear;
        float wheel = H * 0.22f + 0.15f;
        float main_x = wx - C * 0.25f;
        float top = -H * 0.3f;
        float bottom = -p->gear_h + wheel;
        float yb = top + (bottom - top) * g;
        lline(main_x, top, main_x, yb, 0.18f + H * 0.04f, dark);
        lcircle(main_x, yb, wheel, paint(RGB(25, 25, 28)));
        lcircle(main_x, yb, wheel * 0.45f, paint(RGB(150, 150, 155)));
        float nose_x = xb1 + L * p->nose_len * 0.25f;
        float nwheel = wheel * 0.8f;
        float nyb = top + (-p->gear_h + nwheel - top) * g;
        lline(nose_x, top, nose_x, nyb, 0.12f + H * 0.03f, dark);
        lcircle(nose_x, nyb, nwheel, paint(RGB(25, 25, 28)));
    }

    /* far-side wing (darker, behind the body) for low-wing planes */
    if (!p->high_wing) lellipse(wx, -H * 0.28f, C * 0.55f, C * 0.07f + 0.1f, col_mul(wingc, 0.7f, 0.7f, 0.7f));

    /* tail fin and stabiliser */
    float root = L * p->tail_len * 0.75f;
    lquad(-L / 2 + L * 0.01f, H / 2 - 0.05f, -L / 2 + root, H / 2 - 0.05f,
          -L / 2 + root * 0.45f, H / 2 + p->fin_h, -L / 2 + L * 0.005f, H / 2 + p->fin_h, tail);

    fuselage(p, body, belly);

    /* livery stripe */
    lquad(xb0 + 0.2f, -H * 0.12f, xb1 + L * p->nose_len * 0.6f, -H * 0.16f,
          xb1 + L * p->nose_len * 0.7f, -H * 0.02f, xb0 + 0.2f, H * 0.02f, stripe);
    lquad(xb0 - L * p->tail_len * 0.6f, H * 0.32f, xb0 + 0.2f, -H * 0.12f, xb0 + 0.2f, H * 0.02f,
          xb0 - L * p->tail_len * 0.7f, H * 0.42f, stripe);

    /* horizontal stabiliser */
    lellipse(-L / 2 + root * 0.45f, p->engines == ENG_TAIL_JETS ? H / 2 + p->fin_h * 0.9f : H * 0.3f,
             root * 0.5f, H * 0.07f + 0.05f, tail);

    /* windscreen */
    float ws0 = xb1 - L * 0.01f, ws1 = xb1 + L * p->nose_len * 0.55f;
    lquad(ws0, H * 0.18f, ws1, H * 0.12f, ws1 - L * p->nose_len * 0.25f, H * 0.42f, ws0, H * 0.46f, glass);

    /* windows */
    if (p->windows) {
        float pitch = H < 2.2f ? 0.9f : 0.55f + H * 0.06f;
        float wsz = H * 0.11f;
        for (float x = xb1 - pitch * 1.6f; x > xb0 + pitch * 0.4f; x -= pitch)
            lrect(x - wsz * 0.7f, H * 0.12f, x + wsz * 0.7f, H * 0.12f + wsz * 1.5f, glass);
        /* front door */
        lrect(xb1 - pitch * 1.4f, -H * 0.3f, xb1 - pitch * 0.6f, H * 0.36f, col_mul(body, 0.88f, 0.88f, 0.9f));
    } else {
        lquad(ws0 - L * 0.1f, H * 0.14f, ws0 - 0.05f, H * 0.14f, ws0 - 0.05f, H * 0.44f, ws0 - L * 0.1f, H * 0.44f, glass);
    }

    /* near-side wing */
    if (p->high_wing) {
        lellipse(wx, H / 2 + 0.05f, C * 0.55f, C * 0.07f + 0.08f, wingc);
        if (p->engines == ENG_NOSE_PROP) /* wing strut */
            lline(wx - C * 0.1f, H / 2, wx - C * 0.25f, -H * 0.35f, 0.08f, dark);
    } else {
        lellipse(wx, -H * 0.3f, C * 0.55f, C * 0.07f + 0.1f, wingc);
    }

    /* engines */
    float spin = look->prop_spin;
    int running = look->engine_on && look->throttle >= 0;
    if (p->engines == ENG_NOSE_PROP || p->engines == ENG_WING_PROPS) {
        float px, py, pr;
        if (p->engines == ENG_NOSE_PROP) {
            px = L / 2 + 0.05f; py = -H * 0.05f; pr = H * 0.75f;
        } else {
            float ny = p->high_wing ? H / 2 - 0.1f : -H * 0.4f;
            float nl = C * 1.4f, nr = H * 0.22f;
            lellipse(wx + C * 0.25f, ny, nl * 0.5f, nr, paint(RGB(200, 200, 205)));
            px = wx + C * 0.25f + nl * 0.5f + 0.1f; py = ny; pr = H * 0.6f;
        }
        lellipse(px - 0.08f, py, 0.22f + H * 0.04f, 0.18f + H * 0.04f, dark);
        if (running && look->throttle > 0.02f) {
            lellipse(px, py, 0.05f + H * 0.01f, pr, RGBA(200, 200, 210, 70));
        } else {
            float c = cosf(spin);
            lline(px, py - pr * c, px, py + pr * c, 0.12f, dark);
        }
    } else if (p->engines == ENG_TAIL_JETS) {
        float nl = L * 0.18f, nr = H * 0.22f;
        float cx = xb0 + nl * 0.2f, cy = H * 0.45f;
        lellipse(cx, cy, nl * 0.5f, nr, paint(RGB(190, 192, 198)));
        lellipse(cx + nl * 0.45f, cy, nr * 0.25f, nr * 0.85f, dark);
    } else {
        float nl = C * 0.75f, nr = H * 0.17f + 0.2f;
        int pairs = p->num_engines / 2;
        for (int i = pairs - 1; i >= 0; i--) {
            float cx = wx + C * 0.35f + i * C * 0.35f, cy = -H * 0.48f - nr * 0.55f + i * nr * 0.2f;
            u32 nc = paint(i ? RGB(180, 182, 188) : RGB(210, 212, 218));
            lellipse(cx, cy, nl * 0.5f, nr, nc);
            lellipse(cx + nl * 0.45f, cy, nr * 0.25f, nr * 0.85f, dark);
            lline(cx - nl * 0.1f, cy + nr * 0.9f, wx, -H * 0.3f, nr * 0.6f, wingc);
        }
    }

    /* flaps hanging down */
    if (look->flaps > 0) {
        float fa = look->flaps * 0.18f;
        float fy = p->high_wing ? H / 2 : -H * 0.3f;
        float fx0 = wx - C * 0.5f;
        lline(fx0, fy, fx0 - cosf(fa) * C * 0.35f, fy - sinf(fa) * C * 0.35f, C * 0.06f + 0.05f, wingc);
    }

    /* lights */
    if (look->night && !look->crashed) {
        float t = look->flash_t;
        float tipx = wx, tipy = p->high_wing ? H / 2 + 0.1f : -H * 0.3f;
        u32 nav = xf->fx > 0 ? RGB(255, 40, 40) : RGB(40, 255, 80);
        glow(tipx - C * 0.2f, tipy, 2.0f, nav);
        glow(-L / 2, H * 0.4f, 1.6f, RGB(255, 255, 255));
        if (fmodf(t, 1.2f) < 0.12f) glow(0, H / 2 + 0.05f, 3.0f, RGB(255, 30, 30));
        if (fmodf(t + 0.5f, 1.5f) < 0.06f) glow(tipx, tipy, 4.0f, RGB(255, 255, 255));
        if (look->gear > 0.5f) {
            float lx, ly, l2x, l2y, l3x, l3y;
            xf_point(xf, xb1, -H * 0.3f, &lx, &ly);
            float dirx = xf->fx > 0 ? 1.0f : -1.0f;
            float len = 260, spread = 40;
            float c = cosf(xf->pitch - 0.08f), s = sinf(xf->pitch - 0.08f);
            l2x = lx + dirx * c * len - s * spread * dirx * 0; l2y = ly - s * len - spread;
            l3x = lx + dirx * c * len; l3y = ly - s * len + spread;
            gfx_tri3(lx, ly, RGBA(255, 250, 220, 110), l2x, l2y, RGBA(255, 250, 220, 0), l3x, l3y, RGBA(255, 250, 220, 0));
        }
    }
}

float plane_cabin_floor(const PlaneSpec *p) { return -p->fus_h * 0.28f; }
float plane_cockpit_x(const PlaneSpec *p) { return p->cabin_front + 0.6f; }

void plane_draw_cabin(const PlaneSpec *p, const PlaneXf *xf, const PlaneLook *look, int seated, u32 window_col)
{
    X = xf;
    g_light = 0.5f + 0.5f * look->light;
    float L = p->length, H = p->fus_h;
    u32 shell = paint(col_mul(p->col_body, 0.75f, 0.75f, 0.78f));
    fuselage(p, shell, shell);
    float floor_y = plane_cabin_floor(p);
    float ceil_y = H * 0.40f;
    float f = p->cabin_front + 1.5f, b = p->cabin_back - 1.0f;
    /* inside walls */
    lrect(b, floor_y, f, ceil_y, paint(RGB(232, 226, 210)));
    lrect(b, ceil_y - H * 0.06f, f, ceil_y, paint(RGB(205, 200, 190)));
    /* floor and carpet */
    lrect(b, floor_y - H * 0.06f, f, floor_y, paint(RGB(70, 80, 110)));
    lrect(b, -H * 0.5f + 0.05f, f, floor_y - H * 0.06f, paint(RGB(120, 120, 128)));
    /* windows with the sky behind */
    float pitch = 0.55f + H * 0.06f;
    float wsz = H * 0.11f;
    for (float x = p->cabin_front - 0.4f; x > p->cabin_back + 0.2f; x -= pitch)
        lrect(x - wsz * 0.7f, H * 0.08f, x + wsz * 0.7f, H * 0.08f + wsz * 1.6f, window_col);
    /* overhead bins */
    lrect(p->cabin_back, ceil_y - H * 0.18f, p->cabin_front, ceil_y - H * 0.06f, paint(RGB(220, 215, 205)));
    /* seats and passengers */
    float seat_pitch = 0.82f;
    int rows = (int)((p->cabin_front - p->cabin_back) / seat_pitch);
    int per_row = p->seats / (rows > 0 ? rows : 1);
    if (per_row < 1) per_row = 1;
    int filled_rows = (seated + per_row - 1) / per_row;
    u32 seat_c = paint(RGB(40, 70, 140));
    for (int r = 0; r < rows; r++) {
        float sx = p->cabin_front - 0.5f - r * seat_pitch;
        int occupied = r < filled_rows;
        if (occupied) {
            /* a passenger: body and head, shirt colour varies */
            static const u32 shirts[] = {RGB(200, 60, 60), RGB(60, 140, 80), RGB(230, 180, 60), RGB(90, 90, 200), RGB(160, 90, 160), RGB(240, 240, 240)};
            u32 sc = paint(shirts[(r * 7) % 6]);
            float hip = floor_y + 0.45f;
            lrect(sx - 0.12f, hip, sx + 0.15f, hip + 0.55f, sc);
            lcircle(sx + 0.02f, hip + 0.72f, 0.13f, paint(RGB(225, 185, 150)));
            lrect(sx + 0.05f, hip - 0.02f, sx + 0.45f, hip + 0.1f, paint(RGB(50, 50, 70)));
        }
        /* seat back and cushion (drawn over the passenger's back) */
        lquad(sx - 0.28f, floor_y + 0.05f, sx - 0.15f, floor_y + 0.05f, sx - 0.12f, floor_y + 1.05f, sx - 0.26f, floor_y + 1.05f, seat_c);
        lrect(sx - 0.25f, floor_y + 0.38f, sx + 0.25f, floor_y + 0.5f, seat_c);
        lrect(sx - 0.05f, floor_y, sx + 0.0f, floor_y + 0.38f, paint(RGB(80, 80, 90)));
    }
    /* galley at the back and cockpit door at the front */
    lrect(p->cabin_back - 0.9f, floor_y, p->cabin_back - 0.1f, floor_y + 1.0f, paint(RGB(190, 190, 195)));
    lrect(p->cabin_back - 0.9f, floor_y + 1.0f, p->cabin_back - 0.1f, floor_y + 1.05f, paint(RGB(120, 120, 125)));
    float cx = plane_cockpit_x(p);
    lrect(cx + 0.3f, floor_y, cx + 0.4f, ceil_y - 0.05f, paint(RGB(150, 150, 160)));
    lrect(cx + 0.1f, floor_y + 0.9f, cx + 0.3f, floor_y + 1.0f, paint(RGB(100, 100, 110)));
    (void)L;
}

void draw_person(float sx, float sy, float s, int facing, float walk, u32 shirt, float light)
{
    float k = 0.3f + 0.7f * light;
    u32 skin = col_mul(RGB(230, 190, 150), k, k, k);
    u32 pants = col_mul(RGB(30, 35, 55), k, k, k);
    u32 sh = col_mul(shirt, k, k, k);
    float leg = sinf(walk) * 0.35f;
    float hip_y = sy - 0.9f * s;
    /* legs */
    gfx_line(sx, hip_y, sx + leg * s * facing, sy, 0.16f * s, pants);
    gfx_line(sx, hip_y, sx - leg * s * facing, sy, 0.16f * s, pants);
    /* body */
    gfx_rect(sx - 0.18f * s, sy - 1.5f * s, 0.36f * s, 0.65f * s, sh);
    /* arms */
    gfx_line(sx, sy - 1.42f * s, sx - leg * 0.8f * s * facing, sy - 0.95f * s, 0.11f * s, sh);
    /* head and cap */
    gfx_circle(sx, sy - 1.7f * s, 0.16f * s, skin);
    gfx_rect(sx - 0.17f * s, sy - 1.9f * s, 0.34f * s, 0.1f * s, col_mul(RGB(20, 30, 70), k, k, k));
    gfx_rect(sx + (facing > 0 ? 0.1f : -0.3f) * s, sy - 1.82f * s, 0.2f * s, 0.05f * s, col_mul(RGB(20, 30, 70), k, k, k));
}
