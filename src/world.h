#ifndef WORLD_H
#define WORLD_H
#include <stdbool.h>

#define ROOM_W 20
#define ROOM_H 12
#define MAX_W (ROOM_W * 6 + 2)
#define MAX_H (ROOM_H * 5 + 2)
#define MAX_CRYSTALS 64
#define PHYS_DT (1.0f / 120.0f)

typedef struct {
    float x, y, vx, vy;      /* centre of the body, in tiles */
    bool ground;
    int wall;                /* -1 / 1 while touching a wall in the air */
    int air_jumps;
    bool can_dash;
    float dash_t, coyote, buffer, lock;
    int face;
    int events;              /* EV_* since the last look */
} Body;

enum { EV_JUMP = 1, EV_AIRJUMP = 2, EV_LAND = 4, EV_DASH = 8, EV_BOUNCE = 16 };

typedef struct {
    int move;                /* -1, 0, 1 */
    bool jump, jump_pressed, dash_pressed, down;
} Cmd;

typedef struct { int x, y; bool taken, star; } Crystal;

typedef struct {
    int w, h;
    char t[MAX_H][MAX_W];
    int sx, sy;              /* spawn */
    int gx, gy;              /* gate  */
    Crystal c[MAX_CRYSTALS];
    int n_crystals, need;
} World;

void world_generate(World *w, int depth, unsigned seed);
char world_tile(const World *w, int x, int y);
/* returns false if the body hit spikes */
bool body_step(const World *w, Body *b, const Cmd *c, float dt);
void body_spawn(Body *b, float x, float y);
#endif
