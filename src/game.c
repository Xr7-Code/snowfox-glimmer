/* Everything that happens on a floor. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "audio.h"
#include "fx.h"
#include "game.h"

World world;
Player pl[MAX_PLAYERS];
Shade shades[MAX_SHADES];
Fall falls[MAX_FALLS];
int n_players = 2, depth = 1, n_shades, n_falls, floor_gems;
float clock_s, banner_t, floor_time, ambient;

/* the next floor is built in the background, so descending does not stutter */
static World next_world;
static SDL_Thread *worker;
static int next_depth;
static unsigned next_seed;

static unsigned seed_for(int d) { return (unsigned)time(NULL) * 2654435761u + (unsigned)d * 7919u; }

static int build_next(void *unused)
{
    (void)unused;
    world_generate(&next_world, next_depth, next_seed);
    return 0;
}

void game_shutdown(void)
{
    if (worker) SDL_WaitThread(worker, NULL);
    worker = NULL;
}

const Theme *theme_of(int d) { return &THEMES[(d - 1) % THEME_COUNT]; }

static void spawn_player(int i)          /* side by side on the start floor */
{
    body_spawn(&pl[i].body, world.sx + 0.5f + (i - (n_players - 1) / 2.0f) * 1.4f, world.sy + 0.5f);
}

static bool open_air(int x, int y) { char t = world_tile(&world, x, y); return t == '.' || t == '~'; }

static void place_waterfalls(void)
{
    n_falls = 0;
    for (int tries = 0; tries < 3000 && n_falls < MAX_FALLS; tries++) {
        int x = 2 + rand() % (world.w - 4), y = 1 + rand() % (world.h - 3);
        if (world_tile(&world, x, y - 1) != '#' || !open_air(x, y)) continue;
        int b = y;
        while (open_air(x, b + 1)) b++;
        if (b - y < 4 || world_tile(&world, x, b + 1) != '#') continue;
        bool near = abs(x - world.sx) < 6 && abs(y - world.sy) < 8;
        for (int i = 0; i < n_falls; i++)
            if (abs(falls[i].x - x) < 8 && abs(falls[i].top - y) < 6) near = true;
        if (near) continue;
        falls[n_falls++] = (Fall){ x, y, b };
        for (int i = x - 2; i <= x + 2; i++)        /* a puddle at the foot */
            if (world.t[b][i] == '.' && world_tile(&world, i, b + 1) == '#') world.t[b][i] = '~';
    }
}

void game_load_floor(int d)
{
    depth = d;
    game_shutdown();                              /* wait for the worker */
    if (next_depth == d) world = next_world;
    else world_generate(&world, d, seed_for(d));
    srand((unsigned)time(NULL) + (unsigned)d);

    next_depth = d + 1;
    next_seed = seed_for(d + 1);
    worker = SDL_CreateThread(build_next, "level", NULL);
    if (!worker) next_depth = 0;

    place_waterfalls();
    fx_clear();
    floor_gems = 0;
    floor_time = 0;
    ambient = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &pl[i];
        memset(p, 0, sizeof *p);
        spawn_player(i);
        p->light = 3.5f;
        p->camx = p->body.x;
        p->camy = p->body.y;
    }
    n_shades = d < 2 ? 0 : d + 1 > MAX_SHADES ? MAX_SHADES : d + 1;
    for (int i = 0; i < n_shades; i++) {
        float x, y;
        do {
            x = 2 + rand() % (world.w - 4);
            y = 2 + rand() % (world.h - 4);
        } while (fabsf(x - world.sx) + fabsf(y - world.sy) < 20);
        shades[i] = (Shade){ x, y, 0, (float)i, true };
    }
    banner_t = 4.0f;
    audio_track(1 + (d - 1) % THEME_COUNT);
}

static void collect(int i, Crystal *g)
{
    Player *p = &pl[i];
    const Theme *t = theme_of(depth);
    SDL_Color c = g->star ? (SDL_Color){ 255, 215, 90, 255 } : t->crystal;
    float x = g->x + 0.5f, y = g->y + 0.5f;
    g->taken = true;
    p->gems += g->star ? 4 : 1;
    p->floor_gems++;
    p->flash = g->star ? 1.4f : 0.6f;
    floor_gems++;
    fx_burst(x, y, g->star ? 46 : 18, g->star ? 11 : 7, "*+.'", c);
    fx_text(x, y, g->star ? "STAR +4" : "+1", c);
    audio_sfx(g->star ? SFX_STAR : SFX_CRYSTAL, floor_gems - 1);
    input_rumble(i, g->star ? 0.8f : 0.25f, g->star ? 350 : 90);
    if (floor_gems == world.need) {
        audio_sfx(SFX_GATE, 0);
        fx_text(x, y - 1.5f, "THE GATE IS OPEN", (SDL_Color){ 255, 215, 120, 255 });
    }
}

static void body_effects(int i)
{
    Player *p = &pl[i];
    Body *b = &p->body;
    SDL_Color dust = { 170, 180, 200, 180 };
    if (b->events & EV_JUMP) audio_sfx(SFX_JUMP, 0);
    if (b->events & EV_AIRJUMP) {
        audio_sfx(SFX_AIRJUMP, 0);
        fx_burst(b->x, b->y + 0.4f, 8, 3, ".'", dust);
    }
    if (b->events & EV_LAND) {
        audio_sfx(SFX_LAND, 0);
        for (int k = -2; k <= 2; k++)
            fx_spawn(b->x + k * 0.2f, b->y + 0.4f, k * 1.6f, -1, 3, 0.35f, '.', dust);
    }
    if (b->events & EV_DASH) audio_sfx(SFX_DASH, 0);
    if (b->events & EV_BOUNCE) {
        audio_sfx(SFX_BOUNCE, 0);
        fx_burst(b->x, b->y + 0.4f, 14, 5, "*'.", theme_of(depth)->edge);
    }
    b->events = 0;

    bool wet = world_tile(&world, (int)b->x, (int)(b->y + 0.3f)) == '~';
    if (wet && (!p->wet || (fabsf(b->vx) > 1 && rand() % 14 == 0))) {
        if (!p->wet) audio_sfx(SFX_SPLASH, 0);
        for (int k = 0; k < (p->wet ? 2 : 10); k++)
            fx_spawn(b->x, b->y + 0.3f, (rand() % 60 - 30) / 10.0f, -2 - rand() % 40 / 10.0f,
                     18, 0.5f, k % 2 ? '\'' : '.', theme_of(depth)->water);
    }
    p->wet = wet;
}

static void update_shades(float dt)
{
    for (int k = 0; k < n_shades; k++) {
        Shade *s = &shades[k];
        if (!s->alive) continue;
        s->phase += dt;
        s->sleep -= dt;
        Player *target = NULL;
        float best = 11;
        for (int i = 0; i < n_players; i++) {
            float d = hypotf(pl[i].body.x - s->x, pl[i].body.y - s->y);
            if (d < best) { best = d; target = &pl[i]; }
        }
        if (target && s->sleep <= 0) {
            float speed = fminf(1.6f + depth * 0.15f, 3.5f);
            s->x += (target->body.x - s->x) / (best + 0.01f) * speed * dt;
            s->y += (target->body.y - s->y) / (best + 0.01f) * speed * dt;
        }
        s->x += cosf(s->phase * 1.3f) * 0.5f * dt;
        s->y += sinf(s->phase * 2.1f) * 0.7f * dt;
        if (rand() % 12 == 0)
            fx_spawn(s->x, s->y, 0, 0.4f, -1, 0.8f, ':', (SDL_Color){ 150, 90, 190, 170 });

        for (int i = 0; i < n_players; i++) {
            Player *p = &pl[i];
            if (hypotf(p->body.x - s->x, p->body.y - s->y) > 0.9f) continue;
            if (p->body.dash_t > 0) {                /* a dash disperses it */
                s->alive = false;
                audio_sfx(SFX_SHADE, 0);
                fx_burst(s->x, s->y, 30, 8, "%&*:", (SDL_Color){ 210, 140, 255, 255 });
                fx_text(s->x, s->y, "dispersed", (SDL_Color){ 210, 140, 255, 255 });
                break;
            }
            if (s->sleep <= 0) {                     /* it eats your light  */
                s->sleep = 3.0f;
                p->dim = 5.0f;
                p->shake = 0.35f;
                p->body.vy = -9;
                audio_sfx(SFX_HURT, 0);
                input_rumble(i, 0.7f, 250);
                fx_text(p->body.x, p->body.y, "light drained", (SDL_Color){ 200, 130, 255, 255 });
            }
        }
    }
}

bool game_update(float dt)
{
    static float acc;
    Cmd cmd[MAX_PLAYERS];
    bool through = false;
    for (int i = 0; i < n_players; i++) {
        bool recall;
        input_player(i, n_players, &cmd[i], &recall);
        pl[i].jumped |= cmd[i].jump_pressed;
        pl[i].dashed |= cmd[i].dash_pressed;
        if (recall) spawn_player(i);
    }

    for (acc += dt; acc >= PHYS_DT; acc -= PHYS_DT) {
        for (int i = 0; i < n_players; i++) {
            Player *p = &pl[i];
            Cmd c = cmd[i];
            c.jump_pressed = p->jumped;
            c.dash_pressed = p->dashed;
            p->jumped = p->dashed = false;
            if (!body_step(&world, &p->body, &c, PHYS_DT)) {
                fx_burst(p->body.x, p->body.y, 22, 8, "x*.", (SDL_Color){ 235, 100, 90, 255 });
                audio_sfx(SFX_HURT, 0);
                input_rumble(i, 0.9f, 250);
                spawn_player(i);
                p->shake = 0.35f;
            }
            body_effects(i);
            for (int k = 0; k < world.n_crystals; k++) {
                Crystal *g = &world.c[k];
                if (!g->taken && fabsf(p->body.x - g->x - 0.5f) < 0.85f &&
                    fabsf(p->body.y - g->y - 0.5f) < 0.85f)
                    collect(i, g);
            }
            if (floor_gems >= world.need && fabsf(p->body.x - world.gx - 0.5f) < 0.9f &&
                fabsf(p->body.y - world.gy - 0.5f) < 1.0f)
                through = true;
        }
    }
    update_shades(dt);

    float target = world.n_crystals ? 0.5f * floor_gems / world.n_crystals : 0;
    ambient += (target - ambient) * fminf(1, dt * 1.5f);
    for (int i = 0; i < n_players; i++) {
        Player *p = &pl[i];
        /* the heart of the game: every crystal widens your light */
        float radius = fminf(3.5f + p->gems * 0.7f, 17);
        if (p->dim > 0) { radius *= 0.55f; p->dim -= dt; }
        p->light += (radius - p->light) * fminf(1, dt * 3);
        p->flash = fmaxf(0, p->flash - dt);
        p->shake = fmaxf(0, p->shake - dt);
        p->camx += (p->body.x - p->camx) * fminf(1, dt * 7);
        p->camy += (p->body.y - p->camy) * fminf(1, dt * 7);
        p->trail -= dt;
        if (p->body.dash_t > 0 && p->trail <= 0) {
            p->trail = 0.02f;
            fx_spawn(p->body.x - p->body.face * 0.4f, p->body.y, 0, 0, 0, 0.3f, '=',
                     (SDL_Color){ 255, 255, 255, 130 });
        }
    }

    /* gate sparks and water spray */
    if (floor_gems >= world.need && rand() % 5 == 0)
        fx_spawn(world.gx + (rand() % 100) / 100.0f, world.gy + 1.0f, 0, -2, -1, 1.2f, '*',
                 (SDL_Color){ 255, 215, 120, 255 });
    for (int i = 0; i < n_falls; i++)
        if (rand() % 6 == 0)
            fx_spawn(falls[i].x + 0.5f, falls[i].bottom + 0.7f, (rand() % 50 - 25) / 10.0f,
                     -1.5f - rand() % 25 / 10.0f, 14, 0.45f, '.', theme_of(depth)->water);
    fx_update(dt);
    banner_t -= dt;
    floor_time += dt;
    return through;
}
