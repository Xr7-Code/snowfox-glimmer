/* Glimmer Fox - an ASCII platformer in the dark, for SnowFoxOS. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "audio.h"
#include "draw.h"
#include "game.h"
#include "gfx.h"
#include "input.h"
#include "logo.h"

#define FADE 0.9f
#define LOGO_TIME 7.5f
#define CREDITS_TIME 6.0f

typedef enum { ST_LOGO, ST_CREDITS, ST_MENU, ST_PLAY, ST_PAUSE, ST_SUMMARY } State;

static State state = ST_LOGO, next_state;
static float state_t, trans = -1.0f;
static int best_depth = 1, total_gems, menu_sel;
static int fullscreen = 1, music_vol = 7, sound_vol = 8;
static bool running = true;
static int pending_depth;

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 120, 128, 145, 255 },
                       ACCENT = { 155, 89, 182, 255 }, ICE = { 136, 192, 208, 255 },
                       ORANGE = { 232, 140, 60, 255 }, GOLD = { 255, 215, 90, 255 };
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
    int d, g, p, full = 1, music = 7, sound = 8;
    if (fscanf(f, "%d %d %d %d %d %d", &d, &g, &p, &full, &music, &sound) >= 3 &&
        d >= 1 && d < 10000 && g >= 0 && p >= 1 && p <= MAX_PLAYERS) {
        best_depth = d;
        total_gems = g;
        n_players = p;
        fullscreen = full != 0;
        music_vol = SDL_clamp(music, 0, 10);
        sound_vol = SDL_clamp(sound, 0, 10);
    }
    fclose(f);
}

static void save_store(void)
{
    FILE *f = fopen(save_path(), "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d\n", best_depth, total_gems, n_players, fullscreen, music_vol, sound_vol);
    fclose(f);
}

static void apply_fullscreen(void)
{
    SDL_SetWindowFullscreen(SDL_RenderGetWindow(ren), fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static void go(State st)         /* change state with a snow transition */
{
    if (trans >= 0) return;
    next_state = st;
    trans = 0;
}

static void start_game(int d)
{
    if (trans >= 0) return;
    pending_depth = d;
    audio_sfx(SFX_DESCEND, 0);
    go(ST_PLAY);
}

/* ── intro ─────────────────────────────────────────────────── */
static float ramp(float t, float in, float hold_end, float out)
{
    float a = fminf(t / in, 1);
    if (t > hold_end) a = 1 - (t - hold_end) / out;
    return fmaxf(0, fminf(a, 1));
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

static void draw_logo(void)
{
    int rows = (int)(sizeof LOGO / sizeof *LOGO);
    float a = ramp(state_t, 1.5f, LOGO_TIME - 1.5f, 1.5f);
    draw_snow();
    gfx_glow(SCREEN_W / 2, 310, 420, ORANGE, 0.14f * a);
    for (int r = 0; r < rows; r++) {
        float reveal = fmaxf(0, fminf(1, state_t * 0.9f - r * 0.1f));
        gfx_text((SCREEN_W - 80 * CW) / 2, 140 + r * CH, LOGO[r], gfx_shade(ORANGE, a * reveal), 1);
    }
    float late = fmaxf(0, fminf(1, state_t - 2.2f));
    gfx_center(140 + rows * CH + 40, "S N O W F O X   O S", gfx_shade(WHITE, a * late), 2);
    gfx_center(680, "press any button to skip", gfx_shade(DIM, a * 0.5f), 1);
}

static void draw_credits(void)
{
    float a = ramp(state_t, 1.4f, CREDITS_TIME - 1.3f, 1.3f);
    draw_snow();
    gfx_glow(SCREEN_W / 2, 350, 380, ACCENT, 0.18f * a);
    gfx_center(270, "a game by", gfx_shade(DIM, a), 1);
    gfx_center(315, "Alexander Valentin Ludwig", gfx_shade(WHITE, a * fmaxf(0, fminf(1, state_t - 0.6f))), 2);
    gfx_center(375, "Xr7-Code", gfx_shade(ACCENT, a * fmaxf(0, fminf(1, state_t - 1.4f))), 2);
}

/* ── menu, pause, summary ──────────────────────────────────── */
static void draw_items(const char (*items)[48], int n, int y, int gap)
{
    for (int i = 0; i < n; i++) {
        char line[64];
        snprintf(line, sizeof line, i == menu_sel ? ">  %s  <" : "%s", items[i]);
        if (i == menu_sel) gfx_glow(SCREEN_W / 2, y + i * gap + 16, 150, ICE, 0.16f);
        gfx_center(y + i * gap, line, i == menu_sel ? WHITE : DIM, i == menu_sel ? 2 : 1);
    }
}

#define MENU_ITEMS 7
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
        gfx_glow(x + 25, 270, 150, (SDL_Color){ 255, 180, 90, 255 }, 0.3f * flick);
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
    snprintf(items[3], sizeof items[3], "Music  < %d >", music_vol);
    snprintf(items[4], sizeof items[4], "Sound  < %d >", sound_vol);
    snprintf(items[5], sizeof items[5], "Fullscreen  %s", fullscreen ? "on" : "off");
    snprintf(items[6], sizeof items[6], "Quit");
    draw_items((const char (*)[48])items, MENU_ITEMS, 362, 36);
    char info[128];
    snprintf(info, sizeof info, "controllers: %d    crystals collected: %d", input_pad_count(), total_gems);
    gfx_center(625, info, DIM, 1);
    gfx_center(660, "P1: A/D, SPACE jump, L-SHIFT dash, R restart    P2: arrows, R-CTRL dash", DIM, 1);
    gfx_center(685, "Controller: stick move, A jump, X dash, Y restart, START pause", DIM, 1);
}

static bool adjust(const Menu *m, int *value)
{
    int d = m->right - m->left;
    if (!d) return false;
    *value = SDL_clamp(*value + d, 0, 10);
    audio_volume(music_vol, sound_vol);
    audio_sfx(SFX_MOVE, 0);
    save_store();
    return true;
}

static void update_menu(const Menu *m)
{
    if (m->up) menu_sel = (menu_sel + MENU_ITEMS - 1) % MENU_ITEMS;
    if (m->down) menu_sel = (menu_sel + 1) % MENU_ITEMS;
    if (m->up || m->down) audio_sfx(SFX_MOVE, 0);
    if (menu_sel == 2 && (m->left || m->right || m->ok)) {
        n_players = m->left ? (n_players > 1 ? n_players - 1 : MAX_PLAYERS) : n_players % MAX_PLAYERS + 1;
        audio_sfx(SFX_MOVE, 0);
        save_store();
        return;
    }
    if (menu_sel == 3) adjust(m, &music_vol);
    if (menu_sel == 4) adjust(m, &sound_vol);
    if (!m->ok) return;
    if (menu_sel < 2) audio_sfx(SFX_SELECT, 0);
    if (menu_sel == 0) start_game(1);
    if (menu_sel == 1) start_game(best_depth);
    if (menu_sel == 5) {
        fullscreen = !fullscreen;
        apply_fullscreen();
        save_store();
    }
    if (menu_sel == 6) running = false;
}

#define PAUSE_ITEMS 4
static void draw_pause(void)
{
    char items[PAUSE_ITEMS][48];
    snprintf(items[0], sizeof items[0], "Resume");
    snprintf(items[1], sizeof items[1], "Music  < %d >", music_vol);
    snprintf(items[2], sizeof items[2], "Sound  < %d >", sound_vol);
    snprintf(items[3], sizeof items[3], "Main Menu");
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, (SDL_Color){ 0, 0, 0, 190 });
    gfx_center(220, "PAUSED", ICE, 3);
    draw_items((const char (*)[48])items, PAUSE_ITEMS, 330, 48);
}

static void update_pause(const Menu *m)
{
    if (m->up) menu_sel = (menu_sel + PAUSE_ITEMS - 1) % PAUSE_ITEMS;
    if (m->down) menu_sel = (menu_sel + 1) % PAUSE_ITEMS;
    if (m->up || m->down) audio_sfx(SFX_MOVE, 0);
    if (menu_sel == 1) adjust(m, &music_vol);
    if (menu_sel == 2) adjust(m, &sound_vol);
    if (m->back || (m->ok && menu_sel == 0)) state = ST_PLAY;
    else if (m->ok && menu_sel == 3 && trans < 0) { save_store(); menu_sel = 0; go(ST_MENU); }
}

static void draw_summary(void)
{
    static const char *names[] = { "Player 1", "Player 2", "Player 3", "Player 4" };
    char line[96];
    draw_snow();
    gfx_glow(SCREEN_W / 2, 200, 450, theme_of(depth)->crystal, 0.16f);
    snprintf(line, sizeof line, "DEPTH %d CLEARED", depth);
    gfx_center(110, line, WHITE, 3);
    gfx_center(185, theme_of(depth)->name, theme_of(depth)->edge, 2);
    float count = fminf(1, state_t / 1.5f);                 /* count up */
    snprintf(line, sizeof line, "crystals  %d / %d", (int)(floor_gems * count + 0.5f), world.n_crystals);
    gfx_center(270, line, ICE, 2);
    snprintf(line, sizeof line, "time  %d:%02d", (int)floor_time / 60, (int)floor_time % 60);
    gfx_center(315, line, DIM, 2);
    if (floor_gems == world.n_crystals)
        gfx_center(370, "* * *  EVERY CRYSTAL FOUND  * * *", gfx_shade(GOLD, 0.7f + 0.3f * sinf(clock_s * 5)), 2);
    if (n_players > 1) {
        int best = 0;
        for (int i = 0; i < n_players; i++)
            if (pl[i].floor_gems > best) best = pl[i].floor_gems;
        for (int i = 0; i < n_players; i++) {
            snprintf(line, sizeof line, "%s   %2d crystals %s", names[i], pl[i].floor_gems,
                     pl[i].floor_gems == best && best ? " <- best finder" : "");
            gfx_center(430 + i * 30, line, pl[i].floor_gems == best ? GOLD : DIM, 1);
        }
    }
    if (state_t > 1.5f) gfx_center(600, "press jump to go deeper", gfx_shade(WHITE, 0.6f + 0.4f * sinf(clock_s * 3)), 1);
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
            if (next_state == ST_PLAY) {
                game_load_floor(pending_depth);
                if (depth > best_depth) best_depth = depth;
                save_store();
            }
            if (next_state == ST_MENU) audio_track(0);
            state = next_state;
            state_t = 0;
        }
        if (trans >= FADE) trans = -1;
    }

    switch (state) {
    case ST_LOGO:
        if ((m->any && state_t > 0.3f) || state_t > LOGO_TIME) { state = ST_CREDITS; state_t = 0; }
        break;
    case ST_CREDITS:
        if ((m->any && state_t > 0.3f) || state_t > CREDITS_TIME) go(ST_MENU);
        break;
    case ST_MENU:
        if (trans < 0) update_menu(m);
        break;
    case ST_PLAY:
        if (m->pause && trans < 0) { state = ST_PAUSE; menu_sel = 0; }
        else if (trans < 0 && game_update(dt)) {
            total_gems += floor_gems;
            audio_sfx(SFX_DESCEND, 0);
            go(ST_SUMMARY);
        }
        break;
    case ST_PAUSE:
        update_pause(m);
        break;
    case ST_SUMMARY:
        if (trans < 0 && state_t > 1.5f && (m->ok || state_t > 15)) {
            pending_depth = depth + 1;
            audio_sfx(SFX_SELECT, 0);
            go(ST_PLAY);
        }
        break;
    }

    SDL_SetRenderDrawColor(ren, 6, 7, 12, 255);
    SDL_RenderClear(ren);
    if (state == ST_LOGO) draw_logo();
    else if (state == ST_CREDITS) draw_credits();
    else if (state == ST_MENU) draw_menu();
    else if (state == ST_SUMMARY) draw_summary();
    else {
        draw_play();
        if (state == ST_PAUSE) draw_pause();
    }
    draw_transition();
}

/* generate many floors and check they are worth playing */
static int selftest(void)
{
    int bad = 0;
    for (int d = 1; d <= 9; d++)
        for (unsigned seed = 1; seed <= 3; seed++) {
            world_generate(&world, d, seed * 7919u + (unsigned)d);
            int want = 16 + d * 2, far = 0;
            float gate = hypotf((float)(world.gx - world.sx), (float)(world.gy - world.sy));
            for (int k = 0; k < world.n_crystals; k++)
                far += abs(world.c[k].x - world.sx) + abs(world.c[k].y - world.sy) > 25;
            bool fail = world.n_crystals * 10 < want * 8 || gate < world.w * 0.35f || far * 3 < world.n_crystals;
            printf("depth %d seed %u  %3dx%-2d crystals %2d/%-2d (%2d far)  gate %.0f tiles%s\n",
                   d, seed, world.w, world.h, world.n_crystals, want, far, gate, fail ? "  <-- FAIL" : "");
            bad += fail;
        }
    printf("selftest: %d of 27 floors failed\n", bad);
    return bad != 0;
}

/* render fixed scenes to BMP files (used for testing without a display) */
static int screenshots(const char *dir)
{
    static const struct { State s; float t; int players, gems, floor; const char *name; } shot[] = {
        { ST_LOGO, 4, 2, 0, 1, "logo" }, { ST_MENU, 1, 2, 0, 1, "menu" },
        { ST_PLAY, 5, 1, 0, 1, "start" }, { ST_PLAY, 5, 2, 14, 2, "two" },
        { ST_PLAY, 5, 4, 10, 4, "four" }, { ST_SUMMARY, 3, 4, 10, 3, "summary" } };
    Menu none = { 0 };
    for (int i = 0; i < 6; i++) {
        n_players = shot[i].players;
        game_load_floor(shot[i].floor);
        banner_t = 0;
        state = shot[i].s;
        state_t = shot[i].t;
        trans = -1;
        for (int p = 0; p < n_players; p++) {
            pl[p].gems = shot[i].gems;
            pl[p].light = 3.5f + shot[i].gems * 0.7f;
        }
        floor_gems = shot[i].gems;
        ambient = 0.5f * floor_gems / world.n_crystals;
        if (shot[i].gems && n_falls) {          /* look at a waterfall */
            pl[0].body.x = pl[0].camx = falls[0].x + 3.5f;
            pl[0].body.y = pl[0].camy = falls[0].bottom + 0.5f;
        }
        frame(&none, 0.001f);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.bmp", dir, shot[i].name);
        if (!s || SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) ||
            SDL_SaveBMP(s, path)) return 1;
        SDL_FreeSurface(s);
    }
    game_shutdown();
    return 0;
}

int main(int argc, char **argv)
{
    bool windowed = false;
    if (argc > 1 && !strcmp(argv[1], "--selftest")) return selftest();
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("usage: snowfox-glimmer [--windowed | --fullscreen | --selftest | --help]");
        return 0;
    }
    if (!gfx_init()) return 1;
    if (argc > 2 && !strcmp(argv[1], "--screenshots")) {
        int rc = screenshots(argv[2]);
        gfx_quit();
        return rc;
    }
    save_load();
    if (argc > 1 && !strcmp(argv[1], "--windowed")) windowed = true;
    if (argc > 1 && !strcmp(argv[1], "--fullscreen")) fullscreen = 1;
    if (!windowed) apply_fullscreen();
    audio_init();
    audio_volume(music_vol, sound_vol);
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
    game_shutdown();
    audio_quit();
    input_close();
    gfx_quit();
    return 0;
}
