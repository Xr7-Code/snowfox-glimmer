/* Level generation and fox physics. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "rooms.h"

#define HW 0.38f             /* half width of the body  */
#define HH 0.45f             /* half height of the body */
#define GRAVITY 45.0f
#define RUN 9.0f
#define JUMP 17.0f
#define AIR_JUMP 14.0f

char world_tile(const World *w, int x, int y)
{
    if (x < 0 || y < 0 || x >= w->w || y >= w->h) return '#';
    return w->t[y][x];
}

void body_spawn(Body *b, float x, float y)
{
    memset(b, 0, sizeof *b);
    b->x = x;
    b->y = y;
    b->face = 1;
    b->air_jumps = 1;
    b->can_dash = true;
}

static bool solid_box(const World *w, float x, float y)
{
    for (int ty = (int)floorf(y - HH); ty <= (int)floorf(y + HH); ty++)
        for (int tx = (int)floorf(x - HW); tx <= (int)floorf(x + HW); tx++)
            if (world_tile(w, tx, ty) == '#') return true;
    return false;
}

/* one-way platforms only stop a falling body that was above them */
static bool platform_below(const World *w, float x, float old_y, float new_y)
{
    int row = (int)floorf(new_y + HH);
    if (old_y + HH > row + 0.001f) return false;
    for (int tx = (int)floorf(x - HW); tx <= (int)floorf(x + HW); tx++)
        if (world_tile(w, tx, row) == '-') return true;
    return false;
}

bool body_step(const World *w, Body *b, const Cmd *c, float dt)
{
    if (b->ground) { b->coyote = 0.1f; b->air_jumps = 1; b->can_dash = true; }
    else b->coyote -= dt;
    b->buffer = c->jump_pressed ? 0.12f : b->buffer - dt;
    b->lock -= dt;
    if (c->move && b->lock <= 0) b->face = c->move;

    if (c->dash_pressed && b->can_dash && b->dash_t <= 0) {
        b->dash_t = 0.16f;
        b->can_dash = false;
    }

    if (b->buffer > 0) {
        if (b->coyote > 0) {
            b->vy = -JUMP; b->coyote = 0; b->buffer = 0;
        } else if (b->wall) {
            b->vy = -16.0f; b->vx = -b->wall * 10.0f; b->face = -b->wall;
            b->lock = 0.18f; b->buffer = 0; b->can_dash = true;
        } else if (b->air_jumps > 0 && c->jump_pressed) {
            b->vy = -AIR_JUMP; b->air_jumps--; b->buffer = 0;
        }
    }

    if (b->dash_t > 0) {
        b->dash_t -= dt;
        b->vx = b->face * 22.0f;
        b->vy = 0;
    } else {
        if (b->lock <= 0) b->vx = c->move * RUN;
        float g = GRAVITY;
        if (b->vy < 0 && !c->jump) g *= 2.5f;       /* short hop */
        b->vy += g * dt;
        float max_fall = (b->wall && c->move == b->wall) ? 4.0f : 22.0f;
        if (b->vy > max_fall) b->vy = max_fall;
    }

    /* horizontal */
    float nx = b->x + b->vx * dt;
    if (!solid_box(w, nx, b->y)) b->x = nx;
    else b->vx = 0;

    /* vertical */
    float ny = b->y + b->vy * dt;
    b->ground = false;
    if (solid_box(w, b->x, ny)) {
        if (b->vy > 0) {
            b->y = floorf(ny + HH) - HH - 0.002f;
            b->ground = true;
        }
        b->vy = 0;
    } else if (b->vy >= 0 && !c->down && platform_below(w, b->x, b->y, ny)) {
        b->y = floorf(ny + HH) - HH - 0.002f;
        b->ground = true;
        b->vy = 0;
    } else {
        b->y = ny;
    }

    b->wall = 0;
    if (!b->ground) {
        if (solid_box(w, b->x + 0.06f, b->y)) b->wall = 1;
        else if (solid_box(w, b->x - 0.06f, b->y)) b->wall = -1;
    }

    return world_tile(w, (int)floorf(b->x), (int)floorf(b->y + HH * 0.6f)) != '^';
}

/* ── Reachability ────────────────────────────────────────────
 * Crystals and the gate are only placed where a fox can really get to
 * AND get back from. We find that out by playing the physics. */
#define NODES (MAX_W * MAX_H)
typedef struct { int from, to; } Edge;

static void simulate(const World *w, int node, Edge **edges, int *ne, int *cap,
                     int *touch_from, char *stamp)
{
    static const float air_at[] = { -1.0f, 0.20f, 0.34f };
    int ox = node % MAX_W, oy = node / MAX_W;
    for (int dir = -1; dir <= 1; dir++)
    for (int kind = 0; kind < 3; kind++)          /* walk, hop, jump */
    for (int aj = 0; aj < 3; aj++)
    for (int dash = 0; dash < 2; dash++) {
        if (kind < 2 && (aj || dash)) continue;
        if (kind == 0 && !dir) continue;
        Body b;
        body_spawn(&b, ox + 0.5f, oy + 1 - HH - 0.002f);
        b.ground = true;
        bool left_ground = false;
        for (int i = 0; i < 200; i++) {
            float t = i * PHYS_DT;
            Cmd c = { 0 };
            c.move = dir;
            c.jump = kind == 2 || (kind == 1 && t < 0.08f);
            c.jump_pressed = kind > 0 && i == 0;
            if (air_at[aj] > 0 && i == (int)(air_at[aj] / PHYS_DT))
                c.jump_pressed = true;
            c.dash_pressed = dash && i == (int)(0.45f / PHYS_DT);
            if (!body_step(w, &b, &c, PHYS_DT)) break;
            int tx = (int)b.x, ty = (int)b.y;
            if (!stamp[ty * MAX_W + tx]) {
                stamp[ty * MAX_W + tx] = 1;
                touch_from[ty * MAX_W + tx] = node;
            }
            if (!b.ground) left_ground = true;
            if (b.ground && (left_ground || tx != ox)) {
                int to = ty * MAX_W + tx;
                if (to != node) {
                    if (*ne == *cap) {
                        *cap = *cap ? *cap * 2 : 4096;
                        Edge *grown = realloc(*edges, sizeof(Edge) * (size_t)*cap);
                        if (!grown) abort();
                        *edges = grown;
                    }
                    (*edges)[(*ne)++] = (Edge){ node, to };
                }
                if (left_ground || kind) break;
            }
        }
    }
}

static bool standable(const World *w, int x, int y)
{
    char here = world_tile(w, x, y), below = world_tile(w, x, y + 1);
    return here != '#' && here != '^' && (below == '#' || below == '-');
}

/* fills `good` with all tiles a fox can touch and still return to spawn */
static int reachable(const World *w, char *good)
{
    static char fwd[NODES], back[NODES], stamp[NODES];
    static int queue[NODES], toucher[NODES];
    Edge *edges = NULL;
    int ne = 0, cap = 0, head = 0, tail = 0, count = 0;
    memset(fwd, 0, sizeof fwd);
    memset(stamp, 0, sizeof stamp);
    memset(good, 0, NODES);

    int start = w->sy * MAX_W + w->sx;
    fwd[start] = 1;
    queue[tail++] = start;
    while (head < tail) {
        int n = queue[head++], first = ne;
        simulate(w, n, &edges, &ne, &cap, toucher, stamp);
        for (int i = first; i < ne; i++)
            if (!fwd[edges[i].to]) {
                fwd[edges[i].to] = 1;
                queue[tail++] = edges[i].to;
            }
    }
    memset(back, 0, sizeof back);
    back[start] = 1;
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 0; i < ne; i++)
            if (back[edges[i].to] && !back[edges[i].from]) {
                back[edges[i].from] = 1;
                changed = true;
            }
    }
    for (int i = 0; i < NODES; i++)
        if (stamp[i] && back[toucher[i]] && fwd[toucher[i]]) {
            int x = i % MAX_W, y = i / MAX_W;
            if (world_tile(w, x, y) == '.') { good[i] = 1; count++; }
        }
    free(edges);
    return count;
}

/* ── Generation ─────────────────────────────────────────────── */
static unsigned rng_state;
static int rnd(int n)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (int)(rng_state % (unsigned)n);
}

static void build(World *w, int rx, int ry)
{
    memset(w, 0, sizeof *w);
    w->w = rx * ROOM_W + 2;
    w->h = ry * ROOM_H + 2;
    for (int y = 0; y < w->h; y++)
        for (int x = 0; x < w->w; x++)
            w->t[y][x] = (x == 0 || y == 0 || x == w->w - 1 || y == w->h - 1) ? '#' : '.';

    int start_room = rnd(rx);
    for (int j = 0; j < ry; j++)
        for (int i = 0; i < rx; i++) {
            bool start = (j == 0 && i == start_room);
            const char *const *room = start ? START_ROOM : ROOMS[rnd(ROOM_COUNT)];
            bool mirror = !start && rnd(2);
            for (int y = 0; y < ROOM_H; y++)
                for (int x = 0; x < ROOM_W; x++)
                    w->t[1 + j * ROOM_H + y][1 + i * ROOM_W + x] =
                        room[y][mirror ? ROOM_W - 1 - x : x];
        }
    w->sx = 1 + start_room * ROOM_W + ROOM_W / 2;
    w->sy = ROOM_H - 2;
}

void world_generate(World *w, int depth, unsigned seed)
{
    static char good[NODES];
    static int cells[NODES];
    int rx = 3 + (depth > 2) + (depth > 6);
    int ry = 2 + (depth > 1) + (depth > 4);
    int want = 12 + depth * 2;
    if (want > 40) want = 40;
    rng_state = seed ? seed : 1;

    int n = 0;
    for (int attempt = 0; attempt < 8; attempt++) {
        build(w, rx, ry);
        /* deeper floors: more spikes on open floor */
        int spikes = (depth * 3 < 40 ? depth * 3 : 40) * (8 - attempt) / 8;
        for (int k = 0; k < spikes; k++) {
            int x = 1 + rnd(w->w - 2), y = 1 + rnd(w->h - 2);
            if (w->t[y][x] == '.' && world_tile(w, x, y + 1) == '#' &&
                abs(x - w->sx) + abs(y - w->sy) > 8)
                w->t[y][x] = '^';
        }
        reachable(w, good);
        n = 0;
        for (int i = 0; i < NODES; i++)
            if (good[i] && abs(i % MAX_W - w->sx) + abs(i / MAX_W - w->sy) > 5)
                cells[n++] = i;
        if (n > want * 6) break;
    }

    /* the gate goes far away from the spawn, on solid footing */
    int best = -1, bx = w->sx, by = w->sy;
    for (int i = 0; i < n; i++) {
        int x = cells[i] % MAX_W, y = cells[i] / MAX_W;
        int d = abs(x - w->sx) + 2 * abs(y - w->sy) + rnd(8);
        if (standable(w, x, y) && d > best) { best = d; bx = x; by = y; }
    }
    w->gx = bx;
    w->gy = by;

    /* crystals: spread out */
    for (int tries = 0; tries < 4000 && w->n_crystals < want && n; tries++) {
        int cell = cells[rnd(n)], x = cell % MAX_W, y = cell / MAX_W;
        int min_d = tries < 2000 ? 6 : 2;
        bool ok = abs(x - w->gx) + abs(y - w->gy) >= 3;
        for (int i = 0; ok && i < w->n_crystals; i++)
            if (abs(x - w->c[i].x) + abs(y - w->c[i].y) < min_d) ok = false;
        if (ok) w->c[w->n_crystals++] = (Crystal){ x, y, false };
    }
    w->need = (w->n_crystals * 2 + 2) / 3;
}
