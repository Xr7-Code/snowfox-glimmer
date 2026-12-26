/* Drawing the floor, one view per player. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "draw.h"
#include "fx.h"
#include "game.h"
#include "gfx.h"

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 120, 128, 145, 255 },
                       ORANGE = { 232, 140, 60, 255 }, ACCENT = { 155, 89, 182, 255 },
                       GOLD = { 255, 215, 90, 255 }, WARM = { 255, 180, 110, 255 };
static const SDL_Color FOX[MAX_PLAYERS] = {
    { 232, 140, 60, 255 }, { 110, 190, 255, 255 }, { 140, 220, 130, 255 }, { 225, 120, 200, 255 } };

static unsigned hash(int x, int y)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    return (h ^ (h >> 13)) * 1274126177u;
}

static float pulse(int k) { return 0.5f + 0.5f * sinf(clock_s * 2.6f + k * 1.7f); }

static float light_at(float x, float y)
{
    float best = ambient;
    for (int i = 0; i < n_players; i++) {
        float r = pl[i].light + pl[i].flash * 3 + 0.12f * sinf(clock_s * 7 + i);
        float d = hypotf(x - pl[i].body.x, y - pl[i].body.y);
        if (d < r) best = fmaxf(best, fminf(1, (r - d) / (r * 0.45f)));
    }
    for (int k = 0; k < world.n_crystals; k++) {       /* crystals light the rock */
        if (world.c[k].taken) continue;
        float dx = x - world.c[k].x - 0.5f, dy = y - world.c[k].y - 0.5f;
        float r = 2.6f + pulse(k), d2 = dx * dx + dy * dy;
        if (d2 < r * r) best = fmaxf(best, (0.35f + 0.3f * pulse(k)) * (1 - d2 / (r * r)));
    }
    float gd = hypotf(x - world.gx - 0.5f, y - world.gy - 0.5f);
    if (floor_gems >= world.need && gd < 6) best = fmaxf(best, 1 - gd / 6);
    return best;
}

static SDL_Color mix(SDL_Color a, SDL_Color b, float k)
{
    return (SDL_Color){ (Uint8)(a.r + (b.r - a.r) * k), (Uint8)(a.g + (b.g - a.g) * k),
                        (Uint8)(a.b + (b.b - a.b) * k), 255 };
}

/* two characters that fill one square tile */
static void pair(int px, int py, int ts, const char *s, SDL_Color c)
{
    gfx_glyph(px, py, ts / 2, ts, s[0], c);
    gfx_glyph(px + ts / 2, py, ts / 2, ts, s[1], c);
}

/* drifting particles of the current biome, lit by whatever is near */
static void weather(const Theme *t, SDL_Rect v, float ox, float oy, int ts)
{
    int count = v.w * v.h / 9000;
    for (int i = 0; i < count; i++) {
        unsigned h = hash(i, 911);
        float depth_k = 0.5f + (h % 100) / 200.0f;                /* parallax */
        float x = (float)(h % 2000), y = (float)((h >> 11) % 2000), s = clock_s * (0.6f + (h % 7) * 0.12f);
        char ch = '.';
        SDL_Color c = t->edge;
        switch (t->air) {
        case AIR_SNOW:   y += s * 30; x += sinf(s + i) * 20; ch = i % 6 ? '.' : '*'; break;
        case AIR_SPORES: y += sinf(s * 0.7f + i) * 30 - s * 6; x += cosf(s * 0.5f + i) * 40; ch = i % 4 ? '.' : 'o'; break;
        case AIR_EMBERS: y -= s * 45; x += sinf(s * 2 + i) * 12; ch = i % 5 ? '.' : '\''; c = WARM; break;
        case AIR_MOTES:  y += sinf(s + i) * 18; x += s * 10; ch = i % 7 ? '.' : '+'; c = t->crystal; break;
        case AIR_DRIPS:  y += s * 130; ch = i % 3 ? '.' : ':'; c = t->water; break;
        }
        float sx = fmodf(x - ox * ts * depth_k, (float)v.w), sy = fmodf(y - oy * ts * depth_k, (float)v.h);
        if (sx < 0) sx += v.w;
        if (sy < 0) sy += v.h;
        float l = light_at(ox + sx / ts, oy + sy / ts);
        c.a = (Uint8)(30 + 170 * l);
        gfx_glyph((int)sx, (int)sy, ts / 2, ts, ch, c);
    }
}

static void draw_tiles(const Theme *t, float ox, float oy, float vw, float vh, int ts)
{
    for (int y = (int)floorf(oy); y <= (int)(oy + vh); y++)
        for (int x = (int)floorf(ox); x <= (int)(ox + vw); x++) {
            if (x < 0 || y < 0 || x >= world.w || y >= world.h) continue;
            float l = light_at(x + 0.5f, y + 0.5f);
            if (l < 0.02f) continue;
            int px = (int)floorf((x - ox) * ts), py = (int)floorf((y - oy) * ts);
            char c = world.t[y][x];
            unsigned h = hash(x, y);
            float near = l - ambient;
            if (c != '#' && near > 0.02f)
                gfx_rect(px, py, ts, ts, (SDL_Color){ 255, 190, 120, (Uint8)(near * 14) });
            if (c == '#') {
                gfx_rect(px, py, ts, ts, (SDL_Color){ t->rock.r, t->rock.g, t->rock.b, (Uint8)(l * 55) });
                if (world_tile(&world, x, y - 1) != '#') {
                    gfx_rect(px, py, ts, 3, gfx_shade(t->edge, l * 0.8f));
                    pair(px, py, ts, t->cap, gfx_shade(t->edge, l * 0.9f));
                } else
                    pair(px, py, ts, t->fill[h % 3], gfx_shade(t->rock, l * (0.45f + (h % 5) * 0.07f)));
                continue;
            }
            if (c == '-') {
                gfx_rect(px, py, ts, 3, gfx_shade(t->edge, l * 0.75f));
                pair(px, py - ts / 4, ts, "--", gfx_shade(t->edge, l));
            } else if (c == '^') {
                pair(px, py, ts, "/\\", gfx_shade((SDL_Color){ 235, 90, 90, 255 }, l));
            } else if (c == 'Y') {
                SDL_Color m = mix(t->crystal, WARM, 0.5f);
                gfx_glow(px + ts / 2, py + ts / 2, ts, m, l * 0.35f);
                pair(px, py - ts / 6, ts, "/\\", gfx_shade(m, l));
                pair(px, py + ts / 3, ts, "][", gfx_shade(WHITE, l * 0.8f));
            } else if (c == '~') {
                float wave = sinf(clock_s * 2.4f + x * 0.8f);
                SDL_Color w = gfx_shade(t->water, fminf(1, l + 0.15f));
                w.a = 110;
                gfx_rect(px, py + ts / 2 + (int)(wave * 2), ts, ts / 2 - (int)(wave * 2), w);
                w.a = 255;
                const char *s = ((int)(clock_s * 3 + x) % 3 == 0) ? "~-" : ((int)(clock_s * 3 + x) % 3 == 1) ? "-~" : "~~";
                pair(px, py + ts / 4 + (int)(wave * 2), ts, s, mix(w, WHITE, 0.25f * fmaxf(0, wave)));
            } else if (world_tile(&world, x, y + 1) == '#' && h % 4 == 0) {
                char deco = t->floor_deco[(h >> 8) % strlen(t->floor_deco)];
                gfx_glyph(px + (int)((h >> 4) % (ts / 2)) + (int)(sinf(clock_s + x) * 1.5f), py,
                          ts / 2, ts, deco, gfx_shade(t->edge, l * 0.65f));
            } else if (world_tile(&world, x, y - 1) == '#' && h % 4 == 1) {
                char deco = t->hang_deco[(h >> 8) % strlen(t->hang_deco)];
                gfx_glyph(px + (int)((h >> 4) % (ts / 2)), py - 2, ts / 2, ts, deco, gfx_shade(t->rock, l * 0.9f));
            } else if (h % 11 == 0) {
                gfx_glyph(px + (int)(h % ts / 2), py, ts / 2, ts, '.', gfx_shade(DIM, l * 0.7f));
            }
        }
}

static void draw_falls(const Theme *t, float ox, float oy, int ts)
{
    for (int i = 0; i < n_falls; i++)
        for (int y = falls[i].top; y <= falls[i].bottom; y++) {
            float l = fmaxf(0.12f, light_at(falls[i].x + 0.5f, y + 0.5f));
            int px = (int)((falls[i].x - ox) * ts), py = (int)((y - oy) * ts);
            SDL_Color w = gfx_shade(t->water, l);
            w.a = 60;
            gfx_rect(px + ts / 6, py, ts * 2 / 3, ts, w);
            w.a = 255;
            for (int col = 0; col < 2; col++)
                for (int k = 0; k < 2; k++) {
                    float f = fmodf(clock_s * (5 + col) + k * 0.5f + col * 0.27f, 1.0f);
                    gfx_glyph(px + ts / 8 + col * ts * 3 / 8, py + (int)(f * ts) - ts / 2, ts / 2, ts,
                              "|:'|"[hash(i + col, k) % 4], mix(w, WHITE, k * 0.3f * l));
                }
            if (y == falls[i].bottom) gfx_glow(px + ts / 2, py + ts, ts * 2, t->water, 0.25f);
        }
}

static void draw_objects(const Theme *t, float ox, float oy, int ts)
{
    for (int k = 0; k < world.n_crystals; k++) {
        const Crystal *g = &world.c[k];
        if (g->taken) continue;
        float p = pulse(k);
        SDL_Color c = g->star ? GOLD : t->crystal;
        int cx = (int)((g->x + 0.5f - ox) * ts);
        int cy = (int)((g->y + 0.5f - oy) * ts + sinf(clock_s * 3 + k) * 3);
        /* its own heartbeat of light, visible even from the dark */
        gfx_glow(cx, cy, (int)(ts * (1.5f + p * 0.8f) * (g->star ? 1.6f : 1)), c, 0.25f + 0.35f * p);
        gfx_glow(cx, cy, ts * 2 / 3, c, 0.4f + 0.4f * p);
        pair(cx - ts / 2, cy - ts / 2, ts, g->star ? "**" : "<>", mix(c, WHITE, p * 0.6f));
        float a = clock_s * 1.8f + k;                       /* orbiting spark */
        SDL_Color s = c;
        s.a = (Uint8)(80 + 150 * p);
        gfx_glyph(cx + (int)(cosf(a) * ts * 0.8f) - ts / 4, cy + (int)(sinf(a) * ts * 0.5f) - ts / 2,
                  ts / 2, ts, '.', s);
    }

    {   /* the gate */
        bool open = floor_gems >= world.need;
        SDL_Color c = open ? GOLD : ACCENT;
        float l = open ? 1 : fmaxf(0.35f, light_at(world.gx + 0.5f, world.gy + 0.5f));
        int cx = (int)((world.gx + 0.5f - ox) * ts), py = (int)((world.gy - oy) * ts) - ts;
        gfx_glow(cx, py + ts, ts * (open ? 4 : 2), c, open ? 0.55f : 0.18f);
        const char *top = " __ ", *mid = open ? "|**|" : "|##|";
        for (int i = 0; i < 4; i++) {
            gfx_glyph(cx - ts + i * ts / 2, py, ts / 2, ts, top[i], gfx_shade(c, l));
            gfx_glyph(cx - ts + i * ts / 2, py + ts - 2, ts / 2, ts, mid[i], gfx_shade(c, l));
        }
    }

    for (int k = 0; k < n_shades; k++) {
        const Shade *s = &shades[k];
        if (!s->alive) continue;
        int cx = (int)((s->x - ox) * ts), cy = (int)((s->y - oy) * ts);
        SDL_Color body = { 170, 100, 220, (Uint8)(s->sleep > 0 ? 100 : 230) };
        gfx_glow(cx, cy, ts * 3 / 2, body, 0.22f);
        pair(cx - ts / 2, cy - ts / 2, ts, sinf(s->phase * 6) > 0 ? "{}" : "()", body);
        pair(cx - ts / 2, cy - ts / 2, ts, "\"\"", (SDL_Color){ 255, 80, 120, body.a });
    }
}

static void draw_foxes(int view, float ox, float oy, int ts)
{
    for (int i = 0; i < n_players; i++) {
        const Body *b = &pl[i].body;
        if (i != view && light_at(b->x, b->y) < 0.02f) continue;
        int cx = (int)((b->x - ox) * ts), cy = (int)((b->y - oy) * ts);
        int w = ts / 2, x = cx - w * 3 / 2, y = cy - ts / 2;
        gfx_glow(cx, cy, ts * 3, WARM, 0.16f);
        const char *s = b->face > 0 ? "~o>" : "<o~";
        if (fabsf(b->vx) > 1 && b->ground && fmodf(clock_s * 8, 2) > 1) s = b->face > 0 ? "-o>" : "<o-";
        for (int k = 0; k < 3; k++) gfx_glyph(x + k * w, y, w, ts, s[k], FOX[i]);
        for (int k = 0; k < 2; k++)
            gfx_glyph(cx - (b->face > 0 ? w / 2 : w * 3 / 2) + k * w, y - ts / 2, w, ts, '^', FOX[i]);
        if (i != view) {
            char tag[16];
            snprintf(tag, sizeof tag, "P%d", i + 1);
            gfx_text(cx - CW, y - ts - 6, tag, FOX[i], 1);
        }
    }
}

static void draw_view(int idx, SDL_Rect v)
{
    Player *p = &pl[idx];
    const Theme *t = theme_of(depth);
    int ts = n_players <= 2 ? 28 : 22;
    SDL_RenderSetViewport(ren, &v);

    for (int i = 0; i < 24; i++)                              /* sky of the cave */
        gfx_rect(0, i * v.h / 24, v.w, v.h / 24 + 1, mix(t->bg_top, t->bg_bot, i / 23.0f));

    float vw = (float)v.w / ts, vh = (float)v.h / ts;
    float ox = p->camx - vw / 2, oy = p->camy - vh / 2;
    ox = vw >= world.w ? (world.w - vw) / 2 : fmaxf(0, fminf(ox, world.w - vw));
    oy = vh >= world.h ? (world.h - vh) / 2 : fmaxf(0, fminf(oy, world.h - vh));
    if (p->shake > 0) {
        ox += sinf(clock_s * 70) * p->shake * 0.5f;
        oy += cosf(clock_s * 55) * p->shake * 0.5f;
    }

    /* far pillars, scrolling slower than the level */
    for (int i = 0; i < v.w / 90 + 2; i++) {
        int x = (int)fmodf(i * 90 + (hash(i, 5) % 40) - ox * ts * 0.25f, (float)(v.w + 180));
        if (x < -90) x += v.w + 180;
        int len = 80 + (int)(hash(i, 7) % 200);
        SDL_Color c = t->rock;
        c.a = 16;
        gfx_rect(x, v.h - len, 24 + (int)(hash(i, 9) % 30), len, c);
        gfx_rect(x + 40, 0, 10 + (int)(hash(i, 11) % 20), len / 2, c);
    }

    draw_tiles(t, ox, oy, vw, vh, ts);
    draw_falls(t, ox, oy, ts);
    draw_objects(t, ox, oy, ts);
    draw_foxes(idx, ox, oy, ts);
    fx_draw(ox, oy, ts);
    weather(t, v, ox, oy, ts);

    char hud[96];
    snprintf(hud, sizeof hud, " P%d  <> %d %s", idx + 1, p->gems, p->dim > 0 ? " drained! " : "");
    gfx_rect(8, 8, (int)strlen(hud) * CW, CH, (SDL_Color){ 0, 0, 0, 170 });
    gfx_text(8, 8, hud, FOX[idx], 1);
    SDL_RenderSetViewport(ren, NULL);
}

void draw_play(void)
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
    snprintf(bar, sizeof bar, open ? " DEPTH %d - gate open - crystals %d/%d " : " DEPTH %d - crystals %d/%d for the gate ",
             depth, floor_gems, open ? world.n_crystals : world.need);
    int bw = (int)strlen(bar) * CW;
    gfx_rect((w - bw) / 2, h - CH - 6, bw, CH, (SDL_Color){ 0, 0, 0, 190 });
    gfx_center(h - CH - 6, bar, open ? ORANGE : WHITE, 1);

    if (banner_t > 0) {
        float a = fmaxf(0, fminf(1, fminf(banner_t, (4 - banner_t) * 1.5f)));
        SDL_Color c = theme_of(depth)->edge, d = WHITE, g = DIM;
        c.a = d.a = g.a = (Uint8)(255 * a);
        snprintf(bar, sizeof bar, "DEPTH %d", depth);
        gfx_center(150, bar, d, 2);
        gfx_center(200, theme_of(depth)->name, c, 4);
        gfx_center(290, depth == 1 ? "follow the glow - the gate is far away"
                       : depth == 2 ? "shades drain your light - dash through them"
                                    : "go deeper", g, 1);
    }
}
