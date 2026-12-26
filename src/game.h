/* state shared by the game logic, the renderer and the menus */
#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#include "input.h"
#include "theme.h"
#include "world.h"

#define MAX_SHADES 8
#define MAX_FALLS 10

typedef struct {
    Body body;
    int gems, floor_gems;
    float light, flash, dim, camx, camy, shake, trail;
    bool jumped, dashed;        /* input latched until the next physics step */
    bool wet;
} Player;

typedef struct { float x, y, sleep, phase; bool alive; } Shade;
typedef struct { int x, top, bottom; } Fall;

extern World world;
extern Player pl[MAX_PLAYERS];
extern Shade shades[MAX_SHADES];
extern Fall falls[MAX_FALLS];
extern int n_players, depth, n_shades, n_falls, floor_gems;
extern float clock_s, banner_t, floor_time, ambient;

const Theme *theme_of(int d);
void game_load_floor(int d);
/* returns true once a fox steps into the open gate */
bool game_update(float dt);
void game_shutdown(void);
#endif
