/* game.h - the whole game state, shared by game.c (rules), render.c (world drawing) and ui.c (menus, HUD) */
#ifndef GAME_H
#define GAME_H

#include "platform.h"
#include "world.h"
#include "env.h"
#include "sim.h"

#ifndef GAME_VERSION
#define GAME_VERSION "dev"
#endif
#define SAVE_MAGIC 0x46533244u   /* "FS2D" */
#define SAVE_VERSION 1

typedef struct {
    int terrain_detail;   /* 0 low, 1 medium, 2 high */
    int clouds;           /* 0 off, 1 few, 2 many */
    int rain_fx;          /* 0 off, 1 light, 2 heavy */
    int stars;            /* 0/1 */
    int city_lights;      /* 0/1 */
    int scenery;          /* 0/1: trees and far mountains */
    int show_fps;         /* 0/1 */
    int day_len;          /* 0 = 12 min, 1 = 24 min, 2 = 48 min, 3 = 96 min per game day */
    int weather;          /* WX_* */
    int units;            /* 0 knots/feet, 1 km/h/metres */
    int invert_pitch;     /* 0/1 */
    int hud;              /* 0 full, 1 minimal */
    int sound_vol;        /* 0..10 */
    int music_vol;        /* 0..10 */
} Settings;

enum { JOB_PAX, JOB_CARGO, JOB_MAIL };

typedef struct {
    int active;
    int kind;
    int64_t from_cell, to_cell;
    double to_x;
    char to_name[28], to_code[5], from_code[5];
    int pax;
    float cargo_kg;
    int reward, points;
    float dist_km;
    float to_len;         /* destination runway length */
    int plane_tier;       /* the smallest plane this job is meant for */
} Job;

enum {
    M_TITLE, M_FLY, M_WALK, M_CABIN, M_PAUSE, M_JOBS, M_FUEL, M_HANGAR,
    M_MAP, M_SETTINGS, M_HELP, M_CRASH, M_CONFIRM_NEW
};

#define MAX_TOASTS 4
#define BOARD_SIZE 6
#define MAX_RAIN 260

typedef struct {
    /* ---- saved ---- */
    uint32_t seed;
    Aircraft ac;
    double env_time;
    int money, points, deliveries;
    unsigned unlocked;    /* bit per plane */
    Job job;
    int64_t home_cell;    /* last airport you parked at; crash recovery goes here */
    /* ---- not saved ---- */
    Env env;
    Settings set;
    int mode, back_mode;
    int tc_idx;           /* time compression level */
    float stick;
    /* walking */
    double walk_x;        /* on the ground: world x */
    float cabin_x;        /* in the cabin: x along the plane */
    int walk_face;
    float walk_phase;
    float walk_vy, walk_jump;
    /* menus */
    int cursor, cursor2;
    int title_cursor;
    Job board[BOARD_SIZE];
    int board_n;
    int64_t board_cell;
    int board_day;
    double map_center;
    int map_zoom;
    int fuel_choice;
    /* camera */
    double camx, camy;
    float scale, zoom_user;
    float look_dir;
    /* effects */
    float rain_x[MAX_RAIN], rain_y[MAX_RAIN];
    float time_real;
    float fps, fps_acc;
    int fps_frames;
    struct { char text[96]; float t; u32 col; } toast[MAX_TOASTS];
    int has_save;
    float chat_t;
    char chat[64];
    int low_fuel_warned;
    int unlock_flash;
    int walk_target;      /* what X would use while walking */
    char walk_prompt[48];
    float ap_warn_t;
    float tc_msg_t;
} Game;

extern Game G;

/* game.c */
void game_init(void);
void game_frame(const Input *in, float dt);
void toast(u32 col, const char *fmt, ...);
int game_at_airport(Airport *ap);            /* parked and stopped at an airport */
int game_can_walk(void);
float game_tc(void);
void game_refuel(float to_frac);
int game_switch_plane(int type);
void game_accept_job(int i);
void game_cancel_job(void);
void game_make_board(const Airport *ap);
int job_check(const Job *j, int type, char *why, int why_len);  /* 1 = this plane can do it */
void game_save(void);
int game_load(void);
void settings_save(void);
void game_new(void);
void game_recover(void);
float fuel_price(const Airport *ap);
int repair_cost(void);

/* render.c */
void render_world(void);
void world_to_screen(double wx, double wy, float *sx, float *sy);

/* ui.c */
void ui_hud(void);
void ui_draw_mode(void);
void ui_input(const Input *in);
void fmt_speed(char *buf, int n, float ms);
void fmt_alt(char *buf, int n, float m);
void fmt_vs(char *buf, int n, float ms);
void fmt_money(char *buf, int n, int money);
int ui_hud_touch(float x, float y);   /* 1 walk, 2 map, 3 menu, 0 none */
int ui_in_title_menus(void);          /* the title screen or a menu opened from it */

#endif
