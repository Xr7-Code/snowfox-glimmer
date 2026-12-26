# Glimmer Fox

An ASCII platformer for SnowFoxOS. You are a fox in the dark. Every crystal you
collect widens your light and makes the world a little brighter.

- 1 to 4 players, local split screen
- Controller support (with rumble) and keyboard
- Its own calm, mysterious soundtrack and sound effects
- Eight biomes with waterfalls, pools and weather
- Endless floors, built from hand-made room pieces
- Written in C with SDL2

## Install

    sudo snowfox stash install snowfox-glimmer
    snowfox glimmer

Without SnowFoxOS (Debian): `sudo ./install.sh`

## How to play

Collect enough crystals (team total, about 60 %), then find the gate far away
to go one floor deeper. Your light radius is your own; the brightness of the world is shared.

| Action  | Controller  | Keyboard 1 | Keyboard 2  |
|---------|-------------|------------|-------------|
| Move    | stick/d-pad | A / D      | Left/Right  |
| Jump    | A           | Space / W  | Up          |
| Dash    | X, B, RB    | L-Shift    | R-Ctrl      |
| Drop    | down        | S          | Down        |
| Restart | Y           | R          | Backspace   |
| Pause   | Start       | Esc        | Esc         |

- **Golden star crystal:** one per floor, hidden far out, worth 4.
- **Mushrooms** (`/\` on `][`) bounce you high.
- **Shades** (from depth 2) drain your light. Dash through them to disperse them.

Jump twice for a double jump. Slide down a wall and jump to kick off it.

Controllers are assigned to players 1, 2, ... in order. The keyboard layouts
go to the next two players without a controller.

## Add rooms

Edit `src/rooms.h`: a room is 20x12 characters (`#` rock, `-` ledge, `.` air).
Run `make test` afterwards.

Glimmer Fox starts in fullscreen; turn it off in the menu or use `--windowed`.

## License

GPL-3.0, see `LICENSE`. All music and sound effects are original and generated
at run time by `src/audio.c`; the game ships no samples, sound fonts or fonts.
