// swcard.h -- the plugin's files on the card, through fsro: the ROM set
// (the file the menu found for NEEDS, firmware 1.11, then the rest of its
// folder; under an older menu /ARCADE/starwars.zip and its folder, then
// loose files or a zip in /STARWARS, or /STARWARS.ZIP) and the game's
// X2212 (high scores, settings) in starwars.nv beside the set. Portable:
// the plugin and the Mac test (test/card.sh, on disk images) share it.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "../sdplayer/fsro.h"
#include "swroms.h"

#ifdef SW_ESB                           // The Empire Strikes Back: /ESB, /ESB.ZIP, esb.nv
#define SWCARD_HOME "/ESB"
#define SWCARD_ZIP  "/ESB.ZIP"
#define SWCARD_NV   "esb.nv"
#else
#define SWCARD_HOME "/STARWARS"
#define SWCARD_ZIP  "/STARWARS.ZIP"
#define SWCARD_NV   "starwars.nv"
#endif

// path's file f (the set where the menu found it: cvsd_need), then the
// other files in its folder that could be a ROM or a zip of them (f
// skipped by its first cluster: a parent set's zip beside it), until the
// set is whole. found: those found already, never taken twice. Each ROM
// to its place (sw_rom_place). buf: max bytes to read a file into (a file
// larger is passed over); tick: called between sectors (the plugin serves
// the console), or NULL. Returns swroms' found bits (SWROMS_ALL: the whole
// set).
// (SW_ESB: a zip is never read whole, as its 78K has nowhere to go: its
// directory, then each ROM's packed bytes into buf and unpacked straight to
// its place. buf must take a 16K ROM, or the most a zip packs one into.)
uint32_t swcard_load_here(fs_t *fs, const char *path, const fs_file_t *f, uint32_t found, uint8_t *buf, uint32_t max,
                          void (*tick)(void));
// Every file in SWCARD_HOME, then SWCARD_ZIP (where the set was before
// NEEDS), until the set is whole, as swcard_load_here.
uint32_t swcard_load_roms(fs_t *fs, uint32_t found, uint8_t *buf, uint32_t max, void (*tick)(void));

// The X2212 from SWCARD_NV beside the set (in the folder of the file the
// set's first ROM came from) into the machine (after sw_init), with the
// plugin's own settings (SWCARD_OPTS bytes: the picture's colour, the yoke's
// way up): false, and opts untouched, if there is no file or it isn't one.
#define SWCARD_OPTS 4
bool swcard_nv_load(fs_t *fs, uint8_t *opts);
// both to the file, made if it isn't there (fs needs its writer)
bool swcard_nv_save(fs_t *fs, const uint8_t *opts);
// the set's folder, where SWCARD_NV goes (and the settings page's file):
// the folder the set's first ROM came from, "/" the top ("": none found)
const char *swcard_folder(void);
