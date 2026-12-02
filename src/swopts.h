// swopts.h -- Star Wars' options, kept in the board's X2212 (sw_nvram()),
// for the settings page (starwars_dips.h). Portable.
//
// The game keeps a copy of its two DIP switch bytes in the X2212 and takes
// its options from that copy (shields, difficulty, bonus shields, demo
// sounds, the coins), not from the switches, which seed the copy only when
// it's bad. So a page that only set the switches would change nothing once
// starwars.nv is there. The X2212's 256 nibbles (a byte each in
// sw_nvram(), the low four bits) are in blocks, by the table at ROM $C7B6,
// each with a checksum in its last two nibbles:
//
//   $00-$07  DSW1 (its high nibble first), DSW0, 0, 0, the checksum
//   $08-$33  the high scores
//   $34-$8F  the bookkeeping
//   $90-$97  the switches' copy again (the one the game trusts first)
//
// The checksum ($C2C3): the block's six nibbles added with an 8-bit add
// with carry, starting with the carry set, then the last carry added in;
// stored high nibble first. At power on ($C347) a good $90 block is copied
// over a $00 block that is bad or has another checksum; a bad $90 block is
// copied from a good $00 one; with both bad, the switches seed both
// ($C24E). The game's 6809 reads the X2212's RAM, which the reset's recall
// fills from its EEPROM (sw_nvram()), so the EEPROM is where these go.
//
// The page's ports are the switches as stored (MAME's DSW0 and DSW1). At
// the start, after swcard_nv_load() and before the board runs:
//   dips_load() found a good file: swopts_put(), the page's switches into both copies
//   else (none, or the menu's empty one): swopts_get(), the page shows the X2212's
// A change on the page: swopts_put(), then sw_reset(), whose recall brings
// the EEPROM's copies to the game.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// the switches' copy in nv (the $90 block, else the $00 one, whichever has
// a good checksum first, as the game takes them) into *dsw0 and *dsw1:
// false, and both untouched, if neither is good
bool swopts_get(const uint8_t nv[256], uint8_t *dsw0, uint8_t *dsw1);

// dsw0 and dsw1 into both copies, each with its checksum, as the game
// stores them: true if that changed nv
bool swopts_put(uint8_t nv[256], uint8_t dsw0, uint8_t dsw1);
