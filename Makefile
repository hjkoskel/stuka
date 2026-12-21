# Stuka - a side-view dive bomber game.
# Copyright (C) 2026  Stuka authors
# Licensed under the GNU GPL version 3 or later; see COPYING.

CC      ?= cc
OPT     ?= -O2 -g
# Game code is strict C89. Only the raylib platform file is C99.
VERSION := $(shell head -n 1 VERSION 2>/dev/null || echo dev)
CFLAGS_GAME = -std=c89 -pedantic -Wall -Wextra -Wdeclaration-after-statement \
              -Wno-overlength-strings $(OPT) -DSTUKA_VERSION='"$(VERSION)"'
CFLAGS_PLAT = -std=c99 -Wall $(OPT)
RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib 2>/dev/null)
RAYLIB_LIBS   := $(shell pkg-config --libs raylib 2>/dev/null || echo -lraylib)
LIBS    = $(RAYLIB_LIBS) -lm

BUILD   = build
GAME_SRC = $(filter-out src/plat_%.c src/trig_tab.c,$(wildcard src/*.c)) src/trig_tab.c
GAME_OBJ = $(patsubst src/%.c,$(BUILD)/%.o,$(GAME_SRC))

all: stuka stuka_headless

stuka: $(GAME_OBJ) $(BUILD)/plat_raylib.o
	$(CC) -o $@ $^ $(LIBS)

stuka_headless: $(GAME_OBJ) $(BUILD)/plat_null.o
	$(CC) -o $@ $^ $(LIBS)

$(BUILD)/plat_%.o: src/plat_%.c src/plat.h src/types.h src/config.h | $(BUILD)
	$(CC) $(CFLAGS_PLAT) $(RAYLIB_CFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c $(wildcard src/*.h) VERSION | $(BUILD)
	$(CC) $(CFLAGS_GAME) -c $< -o $@

src/trig_tab.c: $(BUILD)/gentrig
	$(BUILD)/gentrig $@

$(BUILD)/gentrig: tools/gentrig.c | $(BUILD)
	$(CC) -O2 -o $@ $< -lm

data/gfx/sprites.spr: tools/mksprites.py
	python3 tools/mksprites.py $@

sprites: data/gfx/sprites.spr

$(BUILD):
	mkdir -p $(BUILD)

TEST_OBJ = $(filter-out $(BUILD)/main.o,$(GAME_OBJ))

$(BUILD)/test_flight: tests/test_flight.c $(TEST_OBJ) $(BUILD)/plat_null.o
	$(CC) $(CFLAGS_GAME) -o $@ $^ $(LIBS)

$(BUILD)/test_game: tests/test_game.c $(TEST_OBJ) $(BUILD)/plat_null.o
	$(CC) $(CFLAGS_GAME) -o $@ $^ $(LIBS)

# Unit tests, then scripted flights. A script states its expected result
# on a line "#expect <text>" that must appear in the final status line,
# and may give extra command line options on a line "#args <options>" and
# a run length on a line "#ticks <n>" (default 2400).
test: $(BUILD)/test_flight $(BUILD)/test_game stuka_headless
	$(BUILD)/test_flight
	$(BUILD)/test_game
	@for s in tests/*.script; do \
	    exp=$$(sed -n 's/^#expect //p' $$s); \
	    args=$$(sed -n 's/^#args //p' $$s); \
	    ticks=$$(sed -n 's/^#ticks //p' $$s); \
	    out=$$(./stuka_headless $$args --script $$s --ticks $${ticks:-2400} | tail -1); \
	    for e in $$exp; do \
	        case "$$out" in *"$$e"*) ;; *) echo "FAIL $$s: expected $$e, got: $$out"; exit 1;; esac; \
	    done; \
	    echo "ok   $$s"; \
	done
	@for r in tests/replays/*.rep data/demos/*.rep; do \
	    out=$$(./stuka_headless --replay $$r | tail -1); \
	    case "$$out" in *replay=ok*) echo "ok   $$r";; *) echo "FAIL $$r: $$out"; exit 1;; esac; \
	done

# Record the regression replays and the demos again, after a deliberate
# change to the simulation (a replay keeps a checksum of its final state).
replays: stuka_headless
	sh tools/mkreplays.sh

# Release packages in dist/ (see tools/release.sh): the tests first, then
# Linux, Windows and the web.
release: test
	sh tools/release.sh all

release-linux:
	sh tools/release.sh linux

release-windows:
	sh tools/release.sh windows

release-web:
	sh tools/release.sh web

# Play the web build: http://localhost:8000/ (Ctrl-C stops the server)
# (docs/ is what GitHub Pages publishes)
serve-web:
	@test -f docs/index.html || sh tools/release.sh web
	@echo "Stuka at http://localhost:8000/ - Ctrl-C to stop"
	python3 -m http.server 8000 --bind 127.0.0.1 -d docs

# build/deps/ (the downloaded raylib source and emscripten cache) is kept
clean:
	find $(BUILD) -mindepth 1 -maxdepth 1 ! -name deps -exec rm -rf {} + 2>/dev/null || true
	rm -rf stuka stuka_headless

distclean: clean
	rm -rf $(BUILD) dist

.PHONY: all clean distclean test sprites replays release release-linux release-windows release-web serve-web
