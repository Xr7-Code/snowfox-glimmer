# Glimmer Fox

An ASCII platformer for SnowFoxOS. You are a fox in the dark. Every crystal you
collect widens your light and makes the world a little brighter.

- 1 to 4 players, local split screen
- Controller and keyboard support
- Endless floors, built from hand-made room pieces
- Written in C with SDL2

## Install

    sudo snowfox stash install snowfox-glimmer
    snowfox glimmer

Without SnowFoxOS (Debian): `sudo ./install.sh`

## How to play

Collect enough crystals (team total), then reach the gate to go one floor
deeper. Your light radius is your own; the brightness of the world is shared.

| Action  | Controller  | Keyboard 1 | Keyboard 2  |
|---------|-------------|------------|-------------|
| Move    | stick/d-pad | A / D      | Left/Right  |
| Jump    | A           | Space / W  | Up          |
| Dash    | X, B, RB    | L-Shift    | R-Ctrl      |
| Drop    | down        | S          | Down        |
| Restart | Y           | R          | Backspace   |
| Pause   | Start       | Esc        | Esc         |

Jump twice for a double jump. Slide down a wall and jump to kick off it.

Controllers are assigned to players 1, 2, ... in order. The keyboard layouts
go to the next two players without a controller.

## Add rooms

Edit `src/rooms.h`: a room is 20x12 characters (`#` rock, `-` ledge, `.` air).
Run `make test` afterwards.
