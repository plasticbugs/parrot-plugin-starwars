// starwars_dips.h -- made by tools/mkdips.py from MAME 0.288's starwars (Star Wars (set 1)); don't edit.
// Its ports: 0 DSW0, 1 DSW1.
// Command: tools/mkdips.py starwars --title 'STAR WARS' -o src/starwars_dips.h
#pragma once
#include "dips/dips.h"

static const dips_switch_t starwars_dips_sw[] = {
    {"SHIELDS", 0, 0x03, 0, 4},   // DSW0 Starting Shields
    {"DIFFICULTY", 0, 0x0c, 4, 4},   // DSW0 Difficulty
    {"BONUS SHLD", 0, 0x30, 8, 4},   // DSW0 Bonus Shields
    {"DEMO SOUNDS", 0, 0x40, 12, 2},   // DSW0 Demo Sounds
    {"COIN ADDER", 1, 0xe0, 14, 6},   // DSW1 Bonus Coin Adder
    {"COIN A", 1, 0x10, 20, 2},   // DSW1 Coin A
    {"COINAGE", 1, 0x03, 22, 4},   // DSW1 Coinage
};

static const dips_option_t starwars_dips_opt[] = {
    {0x00, DIPS_ALWAYS, 0, 0, "6"},
    {0x01, DIPS_ALWAYS, 0, 0, "7"},
    {0x02, DIPS_ALWAYS, 0, 0, "8"},
    {0x03, DIPS_ALWAYS, 0, 0, "9"},
    {0x00, DIPS_ALWAYS, 0, 0, "EASY"},
    {0x04, DIPS_ALWAYS, 0, 0, "MODERATE"},
    {0x08, DIPS_ALWAYS, 0, 0, "HARD"},
    {0x0c, DIPS_ALWAYS, 0, 0, "HARDEST"},
    {0x00, DIPS_ALWAYS, 0, 0, "0"},
    {0x10, DIPS_ALWAYS, 0, 0, "1"},
    {0x20, DIPS_ALWAYS, 0, 0, "2"},
    {0x30, DIPS_ALWAYS, 0, 0, "3"},
    {0x40, DIPS_ALWAYS, 0, 0, "OFF"},
    {0x00, DIPS_ALWAYS, 0, 0, "ON"},
    {0x20, DIPS_ALWAYS, 0, 0, "2 GIVES 1"},
    {0x60, DIPS_ALWAYS, 0, 0, "4 GIVES 2"},
    {0xa0, DIPS_ALWAYS, 0, 0, "3 GIVES 1"},
    {0x40, DIPS_ALWAYS, 0, 0, "4 GIVES 1"},
    {0x80, DIPS_ALWAYS, 0, 0, "5 GIVES 1"},
    {0x00, DIPS_ALWAYS, 0, 0, "NONE"},
    {0x00, DIPS_ALWAYS, 0, 0, "*1"},
    {0x10, DIPS_ALWAYS, 0, 0, "*2"},
    {0x03, DIPS_ALWAYS, 0, 0, "2 COINS/1 CREDIT"},
    {0x02, DIPS_ALWAYS, 0, 0, "1 COIN/1 CREDIT"},
    {0x01, DIPS_ALWAYS, 0, 0, "1 COIN/2 CREDITS"},
    {0x00, DIPS_ALWAYS, 0, 0, "FREE PLAY"},
};

static const dips_game_t starwars_dips = {
    "STAR WARS", "starwars", 2, 7, 0,
    {0x98, 0x02},
    {0x7f, 0xf3},
    starwars_dips_sw, starwars_dips_opt,
};
