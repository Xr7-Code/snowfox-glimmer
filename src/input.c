/* Controllers (hot-plug) and two keyboard layouts. */
#include <string.h>
#include "input.h"

static SDL_GameController *pad[MAX_PLAYERS];
static bool prev_jump[MAX_PLAYERS], prev_dash[MAX_PLAYERS];

static void pad_add(int index)
{
    if (!SDL_IsGameController(index)) return;
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
    if (SDL_GameControllerFromInstanceID(id)) return;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (!pad[i]) { pad[i] = SDL_GameControllerOpen(index); return; }
}

static void pad_remove(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad[i])) == id) {
            SDL_GameControllerClose(pad[i]);
            pad[i] = NULL;
        }
}

int input_pad_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) n += pad[i] != NULL;
    return n;
}

void input_rumble(int player, float strength, int ms)
{
    int seen = 0;
    Uint16 v = (Uint16)(strength * 0xffff);
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i] && seen++ == player) SDL_GameControllerRumble(pad[i], v, v, (Uint32)ms);
}

void input_close(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i]) SDL_GameControllerClose(pad[i]);
}

void input_poll(Menu *m)
{
    static int stick_x, stick_y;
    SDL_Event e;
    memset(m, 0, sizeof *m);
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: m->quit = true; break;
        case SDL_CONTROLLERDEVICEADDED: pad_add(e.cdevice.which); break;
        case SDL_CONTROLLERDEVICEREMOVED: pad_remove(e.cdevice.which); break;
        case SDL_KEYDOWN: {
            if (e.key.repeat) break;
            SDL_Scancode k = e.key.keysym.scancode;
            m->any = true;
            m->up    |= k == SDL_SCANCODE_UP || k == SDL_SCANCODE_W;
            m->down  |= k == SDL_SCANCODE_DOWN || k == SDL_SCANCODE_S;
            m->left  |= k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_A;
            m->right |= k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_D;
            m->ok    |= k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_SPACE;
            m->back  |= k == SDL_SCANCODE_ESCAPE;
            m->pause |= k == SDL_SCANCODE_ESCAPE;
            break;
        }
        case SDL_CONTROLLERBUTTONDOWN:
            m->any = true;
            switch (e.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP: m->up = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: m->down = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: m->left = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: m->right = true; break;
            case SDL_CONTROLLER_BUTTON_A: m->ok = true; break;
            case SDL_CONTROLLER_BUTTON_B: m->back = true; break;
            case SDL_CONTROLLER_BUTTON_START: m->pause = true; break;
            default: break;
            }
            break;
        case SDL_CONTROLLERAXISMOTION: {
            int v = e.caxis.value > 20000 ? 1 : e.caxis.value < -20000 ? -1 : 0;
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY && v != stick_y) {
                stick_y = v;
                m->up |= v < 0;
                m->down |= v > 0;
            }
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX && v != stick_x) {
                stick_x = v;
                m->left |= v < 0;
                m->right |= v > 0;
            }
            break;
        }
        }
    }
}

/* Controller i drives player i. The keyboard layouts go to the first two
 * players without a controller; if everyone has one, layout A helps player 1. */
void input_player(int p, int n, Cmd *c, bool *recall)
{
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    int left = 0, right = 0;
    bool jump = false, dash = false, down = false, back = false;
    int pads = input_pad_count(), seen = 0;
    SDL_GameController *own = NULL;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i] && seen++ == p) own = pad[i];

    if (own) {
        int x = SDL_GameControllerGetAxis(own, SDL_CONTROLLER_AXIS_LEFTX);
        int y = SDL_GameControllerGetAxis(own, SDL_CONTROLLER_AXIS_LEFTY);
#define BTN(b) SDL_GameControllerGetButton(own, SDL_CONTROLLER_BUTTON_##b)
        left = x < -10000 || BTN(DPAD_LEFT);
        right = x > 10000 || BTN(DPAD_RIGHT);
        down = y > 20000 || BTN(DPAD_DOWN);
        jump = BTN(A);
        dash = BTN(X) || BTN(B) || BTN(RIGHTSHOULDER);
        back = BTN(Y);
#undef BTN
    }
    int layout = p - pads;
    if (pads >= n && p == 0) layout = 0;
    if (layout == 0) {
        left |= k[SDL_SCANCODE_A];
        right |= k[SDL_SCANCODE_D];
        down |= k[SDL_SCANCODE_S];
        jump |= k[SDL_SCANCODE_SPACE] || k[SDL_SCANCODE_W];
        dash |= k[SDL_SCANCODE_LSHIFT];
        back |= k[SDL_SCANCODE_R];
    } else if (layout == 1) {
        left |= k[SDL_SCANCODE_LEFT];
        right |= k[SDL_SCANCODE_RIGHT];
        down |= k[SDL_SCANCODE_DOWN];
        jump |= k[SDL_SCANCODE_UP];
        dash |= k[SDL_SCANCODE_RCTRL] || k[SDL_SCANCODE_RSHIFT];
        back |= k[SDL_SCANCODE_BACKSPACE];
    }
    c->move = right - left;
    c->down = down;
    c->jump = jump;
    c->jump_pressed = jump && !prev_jump[p];
    c->dash_pressed = dash && !prev_dash[p];
    prev_jump[p] = jump;
    prev_dash[p] = dash;
    *recall = back;
}
