/* Glimmer Fox - an ASCII platformer in the dark, for SnowFoxOS. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "gfx.h"
#include "input.h"
#include "logo.h"
#include "world.h"

#define TILE 20
#define FADE 0.7f

typedef enum { ST_LOGO, ST_CREDITS, ST_MENU, ST_PLAY, ST_PAUSE } State;

typedef struct {
    Body body;
    int gems;
    float light, flash, camx, camy;
    bool jumped;            /* input latched until the next physics step */
    bool dashed;
} Player;

static State state = ST_LOGO, next_state;
static float state_t, trans = -1.0f, clock_s, banner_t;
static World world;
static Player pl[MAX_PLAYERS];
static int n_players = 2, depth = 1, best_depth = 1, total_gems, floor_gems;
static int menu_sel;
static bool running = true, fullscreen, pending_start;
static int pending_depth;
static float ambient;

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 120, 128, 145, 255 },
                       ACCENT = { 155, 89, 182, 255 }, ICE = { 136, 192, 208, 255 },
                       ORANGE = { 232, 140, 60, 255 };
static const SDL_Color FOX[MAX_PLAYERS] = {
    { 232, 140, 60, 255 }, { 110, 190, 255, 255 }, { 140, 220, 130, 255 }, { 225, 120, 200, 255 } };
static const SDL_Color ROCK[] = {
    { 130, 150, 190, 255 }, { 150, 120, 190, 255 }, { 100, 170, 160, 255 },
    { 190, 125, 120, 255 }, { 170, 165, 120, 255 } };

/* ── save file ─────────────────────────────────────────────── */
static const char *save_path(void)
{
    static char path[512];
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    char dir[480];
    if (data && *data) snprintf(dir, sizeof dir, "%s", data);
    else {
        snprintf(dir, sizeof dir, "%s/.local", home ? home : "/tmp");
        mkdir(dir, 0755);
        snprintf(dir, sizeof dir, "%s/.local/share", home ? home : "/tmp");
    }
    mkdir(dir, 0755);
    snprintf(path, sizeof path, "%s/snowfox-glimmer.save", dir);
    return path;
}

static void save_load(void)
{
    FILE *f = fopen(save_path(), "r");
    if (!f) return;
    int d, g, p;
    if (fscanf(f, "%d %d %d", &d, &g, &p) == 3 && d >= 1 && d < 10000 && g >= 0 &&
        p >= 1 && p <= MAX_PLAYERS) {
        best_depth = d;
        total_gems = g;
        n_players = p;
    }
    fclose(f);
}

static void save_store(void)
{
    FILE *f = fopen(save_path(), "w");
    if (!f) return;
    fprintf(f, "%d %d %d\n", best_depth, total_gems, n_players);
    fclose(f);
}

/* ── game flow ─────────────────────────────────────────────── */
static void spawn_player(int i)          /* side by side on the start floor */
{
    body_spawn(&pl[i].body, world.sx + 0.5f + (i - (n_players - 1) / 2.0f) * 1.4f, world.sy + 0.5f);
}

static void go(State s)          /* change state with a snow transition */
{
    if (trans >= 0) return;
    next_state = s;
    trans = 0;
}

static void load_floor(int d)
{
    depth = d;
    if (depth > best_depth) best_depth = depth;
    world_generate(&world, depth, (unsigned)time(NULL) * 2654435761u + (unsigned)d);
    floor_gems = 0;
    ambient = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &pl[i];
        memset(p, 0, sizeof *p);
        spawn_player(i);
        p->light = 3.5f;
        p->camx = p->body.x;
        p->camy = p->body.y;
    }
    banner_t = 3.0f;
    save_store();
}

static void start_game(int d)
{
    if (trans >= 0) return;
    pending_start = true;
    pending_depth = d;
    go(ST_PLAY);
}

static void update_play(float dt)
{
    static float acc;
    Cmd cmd[MAX_PLAYERS];
    for (int i = 0; i < n_players; i++) {
        bool recall;
        input_player(i, n_players, &cmd[i], &recall);
        pl[i].jumped |= cmd[i].jump_pressed;
        pl[i].dashed |= cmd[i].dash_pressed;
        if (recall) spawn_player(i);
    }
    if (trans >= 0) return;

    for (acc += dt; acc >= PHYS_DT; acc -= PHYS_DT) {
        for (int i = 0; i < n_players; i++) {
            Player *p = &pl[i];
            Cmd c = cmd[i];
            c.jump_pressed = p->jumped;
            c.dash_pressed = p->dashed;
            p->jumped = p->dashed = false;
            if (!body_step(&world, &p->body, &c, PHYS_DT)) {
                spawn_player(i);
                p->flash = 0.4f;
            }
            for (int k = 0; k < world.n_crystals; k++) {
                Crystal *g = &world.c[k];
                if (!g->taken && fabsf(p->body.x - g->x - 0.5f) < 0.8f &&
                    fabsf(p->body.y - g->y - 0.5f) < 0.8f) {
                    g->taken = true;
                    p->gems++;
                    p->flash = 0.6f;
                    floor_gems++;
                    total_gems++;
                }
            }
            if (floor_gems >= world.need && fabsf(p->body.x - world.gx - 0.5f) < 0.9f &&
                fabsf(p->body.y - world.gy - 0.5f) < 1.0f && trans < 0) {
                pending_start = true;
                pending_depth = depth + 1;
                go(ST_PLAY);
            }
        }
    }

    float target = world.n_crystals ? 0.55f * floor_gems / world.n_crystals : 0;
    ambient += (target - ambient) * fminf(1, dt * 1.5f);
    for (int i = 0; i < n_players; i++) {
        Player *p = &pl[i];
        float radius = 3.5f + p->gems * 1.0f;          /* the core of the game */
        p->light += (radius - p->light) * fminf(1, dt * 3);
        p->flash = fmaxf(0, p->flash - dt);
        p->camx += (p->body.x - p->camx) * fminf(1, dt * 8);
        p->camy += (p->body.y - p->camy) * fminf(1, dt * 8);
    }
    banner_t -= dt;
}

/* ── drawing the world ─────────────────────────────────────── */
static float light_at(float x, float y)
{
    float best = ambient;
    for (int i = 0; i < n_players; i++) {
        float dx = x - pl[i].body.x, dy = y - pl[i].body.y;
        float r = pl[i].light + pl[i].flash * 3 + 0.12f * sinf(clock_s * 7 + i);
        float d = sqrtf(dx * dx + dy * dy);
        if (d < r) {
            float l = fminf(1, (r - d) / (r * 0.45f));
            if (l > best) best = l;
        }
    }
    for (int k = 0; k < world.n_crystals; k++) {       /* crystals glow a bit */
        if (world.c[k].taken) continue;
        float dx = x - world.c[k].x - 0.5f, dy = y - world.c[k].y - 0.5f;
        float d2 = dx * dx + dy * dy;
        if (d2 < 4) {
            float l = 0.45f * (1 - d2 / 4);
            if (l > best) best = l;
        }
    }
    return best;
}

static void draw_view(int idx, SDL_Rect v)
{
    Player *p = &pl[idx];
    SDL_RenderSetViewport(ren, &v);
    float vw = (float)v.w / TILE, vh = (float)v.h / TILE;
    float ox = p->camx - vw / 2, oy = p->camy - vh / 2;
    if (vw >= world.w) ox = (world.w - vw) / 2;
    else ox = fmaxf(0, fminf(ox, world.w - vw));
    if (vh >= world.h) oy = (world.h - vh) / 2;
    else oy = fmaxf(0, fminf(oy, world.h - vh));
    SDL_Color rock = ROCK[(depth - 1) % 5];

    for (int y = (int)floorf(oy); y <= (int)(oy + vh); y++)
        for (int x = (int)floorf(ox); x <= (int)(ox + vw); x++) {
            if (x < 0 || y < 0 || x >= world.w || y >= world.h) continue;
            float l = light_at(x + 0.5f, y + 0.5f);
            if (l < 0.02f) continue;
            int px = (int)((x - ox) * TILE), py = (int)((y - oy) * TILE);
            char t = world.t[y][x];
            /* warm light shows the circle, also in empty air */
            float near = l - ambient;
            if (t != '#' && near > 0.02f)
                gfx_rect(px, py, TILE, TILE, (SDL_Color){ 255, 190, 120, (Uint8)(near * 16) });
            unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u;
            if (t == '#') {
                gfx_rect(px, py, TILE, TILE, gfx_shade(rock, l * 0.22f));
                bool top = world_tile(&world, x, y - 1) != '#';
                const char *s = top ? "==" : (h % 3 == 0 ? "##" : h % 3 == 1 ? "%#" : "#%");
                gfx_text(px, py, s, gfx_shade(top ? WHITE : rock, l * (top ? 0.85f : 0.7f)), 1);
            } else if (t == '-') {
                gfx_text(px, py - 6, "--", gfx_shade(ICE, l), 1);
            } else if (t == '^') {
                gfx_text(px, py, "/\\", gfx_shade((SDL_Color){ 220, 90, 90, 255 }, l), 1);
            } else {
                if (h % 7 == 0)
                    gfx_char(px + (int)(h % 11), py, '.', gfx_shade(DIM, l * 0.8f), 1);
            }
        }

    for (int k = 0; k < world.n_crystals; k++) {
        Crystal *g = &world.c[k];
        if (g->taken) continue;
        int px = (int)((g->x - ox) * TILE), py = (int)((g->y - oy) * TILE + sinf(clock_s * 3 + k) * 3);
        float tw = 0.75f + 0.25f * sinf(clock_s * 5 + k * 2);
        gfx_text(px, py, "<>", gfx_shade(ICE, tw), 1);
    }

    {   /* the gate */
        bool open = floor_gems >= world.need;
        SDL_Color c = open ? (SDL_Color){ 255, 215, 120, 255 } : ACCENT;
        float l = open ? 1 : light_at(world.gx + 0.5f, world.gy + 0.5f);
        int px = (int)((world.gx - ox) * TILE) - 10, py = (int)((world.gy - oy) * TILE) - 20;
        gfx_text(px, py, " __ ", gfx_shade(c, l), 1);
        gfx_text(px, py + 18, open ? "|**|" : "|##|", gfx_shade(c, l), 1);
    }

    for (int i = 0; i < n_players; i++) {
        Body *b = &pl[i].body;
        if (i != idx && light_at(b->x, b->y) < 0.02f) continue;
        int px = (int)((b->x - ox) * TILE), py = (int)((b->y - oy) * TILE) - 10;
        if (b->dash_t > 0) gfx_text(px - 15 - b->face * 24, py, "===", gfx_shade(FOX[i], 0.45f), 1);
        gfx_text(px - 15, py, b->face > 0 ? "~o>" : "<o~", FOX[i], 1);
        gfx_text(px - 15 + (b->face > 0 ? 10 : 0), py - 11, "^^", FOX[i], 1);
    }

    char hud[96];
    snprintf(hud, sizeof hud, " P%d  <> %d ", idx + 1, p->gems);
    gfx_rect(8, 8, (int)strlen(hud) * CW, CH, (SDL_Color){ 0, 0, 0, 170 });
    gfx_text(8, 8, hud, FOX[idx], 1);
    SDL_RenderSetViewport(ren, NULL);
}

static void draw_play(void)
{
    int w = SCREEN_W, h = SCREEN_H;
    if (n_players == 1) draw_view(0, (SDL_Rect){ 0, 0, w, h });
    else if (n_players == 2) {
        draw_view(0, (SDL_Rect){ 0, 0, w / 2, h });
        draw_view(1, (SDL_Rect){ w / 2, 0, w / 2, h });
        gfx_rect(w / 2 - 1, 0, 2, h, ACCENT);
    } else {
        for (int i = 0; i < n_players; i++)
            draw_view(i, (SDL_Rect){ (i % 2) * w / 2, (i / 2) * h / 2, w / 2, h / 2 });
        gfx_rect(w / 2 - 1, 0, 2, h, ACCENT);
        gfx_rect(0, h / 2 - 1, w, 2, ACCENT);
        if (n_players == 3) {
            gfx_text(w / 2 + 250, h / 2 + 140, "G L I M M E R", DIM, 1);
            gfx_text(w / 2 + 250, h / 2 + 180, "stay together", DIM, 1);
        }
    }

    char bar[128];
    bool open = floor_gems >= world.need;
    snprintf(bar, sizeof bar, open ? " DEPTH %d  -  the gate is open " : " DEPTH %d  -  crystals %d/%d ",
             depth, floor_gems, world.need);
    int bw = (int)strlen(bar) * CW;
    gfx_rect((w - bw) / 2, h - CH - 6, bw, CH, (SDL_Color){ 0, 0, 0, 190 });
    gfx_center(h - CH - 6, bar, open ? ORANGE : WHITE, 1);

    if (banner_t > 0) {
        SDL_Color c = WHITE;
        c.a = (Uint8)(255 * fminf(1, fminf(banner_t, (3 - banner_t) * 2)));
        snprintf(bar, sizeof bar, "DEPTH %d", depth);
        gfx_center(200, bar, c, 4);
        c.r = DIM.r; c.g = DIM.g; c.b = DIM.b;
        gfx_center(290, "collect the crystals to open the gate", c, 1);
    }
}

/* ── intro, menu, pause ────────────────────────────────────── */
static float ramp(float t, float in, float hold_end, float out)
{
    float a = fminf(t / in, 1);
    if (t > hold_end) a = 1 - (t - hold_end) / out;
    return fmaxf(0, fminf(a, 1));
}

static void draw_logo(void)
{
    int rows = (int)(sizeof LOGO / sizeof *LOGO);
    float a = ramp(state_t, 1.2f, 3.0f, 0.8f);
    for (int r = 0; r < rows; r++) {
        float reveal = fmaxf(0, fminf(1, state_t * 2.2f - r * 0.1f));
        gfx_text((SCREEN_W - 80 * CW) / 2, 140 + r * CH, LOGO[r], gfx_shade(ORANGE, a * reveal), 1);
    }
    gfx_center(140 + rows * CH + 40, "S N O W F O X   O S", gfx_shade(WHITE, a), 2);
}

static void draw_credits(void)
{
    float a = ramp(state_t, 0.9f, 2.6f, 0.7f);
    gfx_center(270, "a game by", gfx_shade(DIM, a), 1);
    gfx_center(315, "Alexander Valentin Ludwig", gfx_shade(WHITE, a), 2);
    gfx_center(375, "Xr7-Code", gfx_shade(ACCENT, a), 2);
}

static void draw_snow(void)
{
    for (int i = 0; i < 140; i++) {
        float speed = 18 + (i % 7) * 9;
        int x = (int)(fmodf(i * 193.7f + sinf(clock_s * 0.6f + i) * 24 + 1280, 1280));
        int y = (int)fmodf(i * 87.3f + clock_s * speed, 740) - 20;
        gfx_char(x, y, i % 5 == 0 ? '*' : '.', gfx_shade(WHITE, 0.15f + (i % 7) * 0.07f), 1);
    }
}

#define MENU_ITEMS 5
static void draw_menu(void)
{
    draw_snow();
    static const char *title[] = {
        "  ____ _     ___ __  __ __  __ _____ ____    _____ _____  __",
        " / ___| |   |_ _|  \\/  |  \\/  | ____|  _ \\  |  ___/ _ \\ \\/ /",
        "| |  _| |    | || |\\/| | |\\/| |  _| | |_) | | |_ | | | \\  / ",
        "| |_| | |___ | || |  | | |  | | |___|  _ <  |  _|| |_| /  \\ ",
        " \\____|_____|___|_|  |_|_|  |_|_____|_| \\_\\ |_|   \\___/_/\\_\\" };
    for (int i = 0; i < 5; i++) {
        float glow = 0.8f + 0.2f * sinf(clock_s * 1.5f + i * 0.5f);
        gfx_text((SCREEN_W - 62 * CW) / 2, 70 + i * CH, title[i], gfx_shade(ICE, glow), 1);
    }

    /* lanterns and a fox that blinks */
    float flick = 0.85f + 0.1f * sinf(clock_s * 11) + 0.05f * sinf(clock_s * 23);
    for (int side = 0; side < 2; side++) {
        int x = side ? 1010 : 230;
        gfx_text(x, 240, " _|_ ", DIM, 1);
        gfx_text(x, 260, "[ * ]", gfx_shade((SDL_Color){ 255, 200, 110, 255 }, flick), 1);
        for (int y = 280; y < 400; y += CH) gfx_text(x + 2 * CW, y, "|", DIM, 1);
        gfx_text(x - 2 * CW, 400, "===^=====", DIM, 1);
    }
    bool blink = fmodf(clock_s, 4.0f) > 3.85f;
    gfx_center(215, " /\\_/\\  ", ORANGE, 2);
    gfx_center(255, blink ? "( -.- ) " : "( o.o ) ", ORANGE, 2);
    gfx_center(295, fmodf(clock_s, 2) > 1 ? " > ^ < ~" : " > ^ < _", ORANGE, 2);

    char items[MENU_ITEMS][48];
    snprintf(items[0], sizeof items[0], "New Game");
    snprintf(items[1], sizeof items[1], "Continue  (depth %d)", best_depth);
    snprintf(items[2], sizeof items[2], "Players  < %d >", n_players);
    snprintf(items[3], sizeof items[3], "Fullscreen  %s", fullscreen ? "on" : "off");
    snprintf(items[4], sizeof items[4], "Quit");
    for (int i = 0; i < MENU_ITEMS; i++) {
        char line[64];
        snprintf(line, sizeof line, i == menu_sel ? ">  %s  <" : "%s", items[i]);
        gfx_center(400 + i * 40, line, i == menu_sel ? WHITE : DIM, i == menu_sel ? 2 : 1);
    }
    char info[128];
    snprintf(info, sizeof info, "controllers: %d    crystals collected: %d", input_pad_count(), total_gems);
    gfx_center(630, info, DIM, 1);
    gfx_center(665, "P1: A/D, SPACE jump, L-SHIFT dash, R restart    P2: arrows, R-CTRL dash", DIM, 1);
    gfx_center(690, "Controller: stick move, A jump, X dash, Y restart, START pause", DIM, 1);
}

static void update_menu(const Menu *m)
{
    if (m->up) menu_sel = (menu_sel + MENU_ITEMS - 1) % MENU_ITEMS;
    if (m->down) menu_sel = (menu_sel + 1) % MENU_ITEMS;
    if (menu_sel == 2) {
        if (m->left) n_players = n_players > 1 ? n_players - 1 : MAX_PLAYERS;
        if (m->right || m->ok) n_players = n_players % MAX_PLAYERS + 1;
        if (m->left || m->right || m->ok) save_store();
        return;
    }
    if (!m->ok) return;
    if (menu_sel == 0) start_game(1);
    if (menu_sel == 1) start_game(best_depth);
    if (menu_sel == 3) {
        fullscreen = !fullscreen;
        SDL_SetWindowFullscreen(SDL_RenderGetWindow(ren), fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    }
    if (menu_sel == 4) running = false;
}

static void draw_transition(void)
{
    if (trans < 0) return;
    float cover = trans < FADE / 2 ? trans / (FADE / 2) : (FADE - trans) / (FADE / 2);
    static const char flakes[] = "*.+:'";
    for (int y = 0; y < SCREEN_H / CH; y++)
        for (int x = 0; x < SCREEN_W / (CW * 2); x++) {
            unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            float th = (h % 1000) / 1000.0f * 0.6f;
            if (cover > th) {
                Uint8 a = (Uint8)(255 * fminf(1, (cover - th) / 0.35f));
                gfx_rect(x * CW * 2, y * CH, CW * 2, CH, (SDL_Color){ 6, 7, 12, a });
                if (cover - th < 0.3f) gfx_char(x * CW * 2 + 5, y * CH, flakes[h % 5], WHITE, 1);
            }
        }
}

static void frame(const Menu *m, float dt)
{
    clock_s += dt;
    state_t += dt;
    if (trans >= 0) {
        float before = trans;
        trans += dt;
        if (before < FADE / 2 && trans >= FADE / 2) {     /* screen covered */
            if (pending_start) { load_floor(pending_depth); pending_start = false; }
            state = next_state;
            state_t = 0;
        }
        if (trans >= FADE) trans = -1;
    }

    switch (state) {
    case ST_LOGO:
        if (m->any || state_t > 3.8f) { state = ST_CREDITS; state_t = 0; }
        break;
    case ST_CREDITS:
        if (m->any || state_t > 3.3f) go(ST_MENU);
        break;
    case ST_MENU:
        if (trans < 0) update_menu(m);
        break;
    case ST_PLAY:
        if (m->pause && trans < 0) { state = ST_PAUSE; menu_sel = 0; }
        else update_play(dt);
        break;
    case ST_PAUSE:
        if (m->up || m->down) menu_sel = !menu_sel;
        if (m->back || (m->ok && menu_sel == 0)) state = ST_PLAY;
        else if (m->ok && trans < 0) { save_store(); menu_sel = 0; go(ST_MENU); }
        break;
    }

    SDL_SetRenderDrawColor(ren, 6, 7, 12, 255);
    SDL_RenderClear(ren);
    if (state == ST_LOGO) draw_logo();
    else if (state == ST_CREDITS) draw_credits();
    else if (state == ST_MENU) draw_menu();
    else {
        draw_play();
        if (state == ST_PAUSE) {
            gfx_rect(0, 0, SCREEN_W, SCREEN_H, (SDL_Color){ 0, 0, 0, 190 });
            gfx_center(250, "PAUSED", ICE, 3);
            gfx_center(360, menu_sel == 0 ? "> Resume <" : "Resume", menu_sel == 0 ? WHITE : DIM, 2);
            gfx_center(410, menu_sel == 1 ? "> Main Menu <" : "Main Menu", menu_sel == 1 ? WHITE : DIM, 2);
        }
    }
    draw_transition();
}

/* generate many floors and check they can be finished */
static int selftest(void)
{
    int bad = 0;
    for (int d = 1; d <= 12; d++)
        for (unsigned s = 1; s <= 4; s++) {
            world_generate(&world, d, s * 7919u + (unsigned)d);
            int want = 12 + d * 2;
            if (world.n_crystals * 10 < (want > 40 ? 40 : want) * 8 || (world.gx == world.sx && world.gy == world.sy)) {
                printf("depth %d seed %u: %d/%d crystals\n", d, s, world.n_crystals, want);
                bad++;
            }
        }
    printf("selftest: %d of 48 floors failed\n", bad);
    return bad != 0;
}

/* render fixed scenes to BMP files (used for testing without a display) */
static int screenshots(const char *dir)
{
    static const struct { State s; float t; int players, gems; const char *name; } shot[] = {
        { ST_LOGO, 2.4f, 2, 0, "logo" }, { ST_MENU, 1, 2, 0, "menu" },
        { ST_PLAY, 5, 2, 0, "start" }, { ST_PLAY, 5, 4, 8, "four" } };
    Menu none = { 0 };
    for (int i = 0; i < 4; i++) {
        n_players = shot[i].players;
        load_floor(1);
        banner_t = 0;
        state = shot[i].s;
        state_t = shot[i].t;
        trans = -1;
        for (int p = 0; p < n_players; p++) {
            pl[p].gems = shot[i].gems;
            pl[p].light = 3.5f + shot[i].gems;
        }
        floor_gems = shot[i].gems;
        ambient = 0.55f * floor_gems / world.n_crystals;
        frame(&none, 0.001f);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.bmp", dir, shot[i].name);
        if (!s || SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) ||
            SDL_SaveBMP(s, path)) return 1;
        SDL_FreeSurface(s);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--selftest")) return selftest();
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("usage: snowfox-glimmer [--fullscreen | --selftest | --help]");
        return 0;
    }
    if (!gfx_init()) return 1;
    if (argc > 2 && !strcmp(argv[1], "--screenshots")) {
        int rc = screenshots(argv[2]);
        gfx_quit();
        return rc;
    }
    save_load();
    if (argc > 1 && !strcmp(argv[1], "--fullscreen")) {
        fullscreen = true;
        SDL_SetWindowFullscreen(SDL_RenderGetWindow(ren), SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    Uint64 last = SDL_GetPerformanceCounter();
    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        Menu m;
        input_poll(&m);
        if (m.quit) running = false;
        frame(&m, dt);
        SDL_RenderPresent(ren);
        if (dt < 0.004f) SDL_Delay(4);
    }
    save_store();
    input_close();
    gfx_quit();
    return 0;
}
