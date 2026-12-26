CC      ?= cc
CFLAGS  ?= -O2
CFLAGS  += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra $(shell sdl2-config --cflags)
LDLIBS  += $(shell sdl2-config --libs) -lSDL2_ttf -lm
SRC      = src/main.c src/game.c src/draw.c src/world.c src/gfx.c src/input.c src/audio.c src/fx.c

snowfox-glimmer: $(SRC) $(wildcard src/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS) $(LDLIBS)

test: snowfox-glimmer
	./snowfox-glimmer --selftest

clean:
	rm -f snowfox-glimmer

.PHONY: test clean
