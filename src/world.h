/* world.h - the endless side-on world: land, oceans, mountains, airports, towns */
#ifndef WORLD_H
#define WORLD_H

#include <stdint.h>

#define AIRPORT_CELL 25000.0   /* at most one airport in each 25 km stretch */

enum { AP_STRIP, AP_REGIONAL, AP_INTERNATIONAL };

typedef struct {
    int valid;
    int64_t cell;
    double x;          /* middle of the runway */
    double elev;       /* height of the runway above sea level (m) */
    double len;        /* runway length (m) */
    int size;          /* AP_STRIP / AP_REGIONAL / AP_INTERNATIONAL */
    int island;        /* on a small island in the ocean */
    char name[28];
    char code[5];
} Airport;

void world_set_seed(uint32_t seed);
uint32_t world_seed(void);

double world_continent(double x);        /* above 0 = land, below 0 = ocean */
double world_height(double x);           /* ground height (m), negative = sea floor */
double world_surface(double x);          /* ground, or 0 over water */
int world_is_water(double x);

int airport_in_cell(int64_t cell, Airport *out);
int64_t world_cell(double x);
/* airport whose flat area contains x (runway plus the apron with buildings) */
int airport_at(double x, Airport *out);
/* the next airport from x going in direction dir (+1/-1), searching up to max_cells cells */
int airport_next(double x, int dir, int max_cells, Airport *out);
/* nearest airport within max_cells either way */
int airport_nearest(double x, int max_cells, Airport *out);
/* the left/right edges of the flat area and the apron (where planes park) */
double airport_zone_left(const Airport *a);
double airport_zone_right(const Airport *a);
double airport_runway_left(const Airport *a);
double airport_runway_right(const Airport *a);
/* buildings sit on the apron, left of the runway */
double airport_hangar_x(const Airport *a);
double airport_terminal_x(const Airport *a);
double airport_fuel_x(const Airport *a);
double airport_parking_x(const Airport *a);
const char *airport_size_name(int size);

/* the airport the game starts at */
int world_start_airport(Airport *out);

#endif
