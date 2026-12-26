/* ASCII renderer: every printable glyph is rasterised once, then tinted. */
#include <SDL_ttf.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"

SDL_Renderer *ren;
static SDL_Window *win;
static SDL_Texture *glyph[95];

static TTF_Font *open_font(void)
{
    const char *paths[] = {
        "/usr/local/share/fonts/JetBrainsMono/JetBrainsMonoNerdFont-Regular.ttf",
        "/usr/local/share/fonts/JetBrainsMonoNerdFont-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    };
    const char *env = SDL_getenv("GLIMMER_FONT");
    TTF_Font *f = env ? TTF_OpenFont(env, 32) : NULL;
    for (size_t i = 0; !f && i < sizeof paths / sizeof *paths; i++)
        f = TTF_OpenFont(paths[i], 32);
    if (!f) {
        char path[512] = "";
        FILE *p = popen("fc-match -f '%{file}' monospace 2>/dev/null", "r");
        if (p) {
            if (fgets(path, sizeof path, p)) f = TTF_OpenFont(path, 32);
            pclose(p);
        }
    }
    return f;
}

bool gfx_init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) || TTF_Init()) {
        fprintf(stderr, "glimmer: %s\n", SDL_GetError());
        return false;
    }
    win = SDL_CreateWindow("Glimmer Fox", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                           SCREEN_W, SCREEN_H, SDL_WINDOW_RESIZABLE);
    if (win) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    if (win && !ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        fprintf(stderr, "glimmer: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_RenderSetLogicalSize(ren, SCREEN_W, SCREEN_H);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_ShowCursor(SDL_DISABLE);

    TTF_Font *font = open_font();
    if (!font) {
        fprintf(stderr, "glimmer: no monospace font found (set GLIMMER_FONT=/path.ttf)\n");
        return false;
    }
    for (int i = 0; i < 95; i++) {
        SDL_Color white = { 255, 255, 255, 255 };
        SDL_Surface *s = TTF_RenderGlyph_Blended(font, (Uint16)(32 + i), white);
        if (s) {
            glyph[i] = SDL_CreateTextureFromSurface(ren, s);
            SDL_FreeSurface(s);
        }
    }
    TTF_CloseFont(font);
    return true;
}

void gfx_quit(void)
{
    for (int i = 0; i < 95; i++) SDL_DestroyTexture(glyph[i]);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    TTF_Quit();
    SDL_Quit();
}

void gfx_char(int px, int py, char ch, SDL_Color c, int scale)
{
    int i = (unsigned char)ch - 32;
    if (i <= 0 || i >= 95 || !glyph[i] || c.a == 0) return;
    SDL_Rect dst = { px, py, CW * scale, CH * scale };
    SDL_SetTextureColorMod(glyph[i], c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(glyph[i], c.a);
    SDL_RenderCopy(ren, glyph[i], NULL, &dst);
}

void gfx_text(int px, int py, const char *s, SDL_Color c, int scale)
{
    for (; *s; s++, px += CW * scale) gfx_char(px, py, *s, c, scale);
}

void gfx_center(int py, const char *s, SDL_Color c, int scale)
{
    gfx_text((SCREEN_W - (int)strlen(s) * CW * scale) / 2, py, s, c, scale);
}

void gfx_rect(int x, int y, int w, int h, SDL_Color c)
{
    SDL_Rect r = { x, y, w, h };
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren, &r);
}

SDL_Color gfx_shade(SDL_Color c, float k)
{
    if (k < 0) k = 0;
    if (k > 1) k = 1;
    return (SDL_Color){ (Uint8)(c.r * k), (Uint8)(c.g * k), (Uint8)(c.b * k), c.a };
}
