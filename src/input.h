#ifndef INPUT_H
#define INPUT_H
#include <SDL.h>
#include <stdbool.h>
#include "world.h"

#define MAX_PLAYERS 4

/* edge-triggered menu buttons, from any keyboard or controller */
typedef struct { bool up, down, left, right, ok, back, pause, any, quit; } Menu;

void input_poll(Menu *m);
void input_player(int player, int n_players, Cmd *out, bool *recall);
int input_pad_count(void);
void input_rumble(int player, float strength, int ms);
void input_close(void);
#endif
