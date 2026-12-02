// starwars -- Atari's Star Wars (1983) on the ColecoVision: the cart runs
// the arcade board (../sw.c) from the user's own ROMs on the card and sends
// the picture and the sound to the console as the Game Boy kernel's frame
// lists (../swcv.c). RESET goes back to the menu.
//
//   core 1  serves the kernel and a list a TV frame (cvframes.c)
//   core 0  this loop: for each TV frame the console starts, a frame's worth
//           of both 6809s, the vector generator's newest picture drawn and
//           what changed of it, the sound, as the next list
//
// The ROMs (MAME's "starwars" set: NEEDS /ARCADE/starwars.zip) are read
// from the file the menu found (firmware 1.11), then the rest of its
// folder; under an older menu from /ARCADE/starwars.zip and its folder,
// then the card's /STARWARS folder, loose or zipped, or /STARWARS.ZIP;
// each known by its size and CRC-32. The game's high scores and settings
// (its X2212) are kept in starwars.nv beside the set (esb.nv for The
// Empire Strikes Back), with the yoke's way up as it was left.
//
// The picture is in colour, and up on the stick aims down (a flight
// stick's way), unless the option button turns that round.
//
// Controls (swpad.h): the yoke is a USB pad's left stick, or the
// controller's joystick; fire is any face button or trigger, or either fire
// button; coin is - or keypad * or #, start + or keypad 1. The option
// button, keypad 0 or the right stick's click (or capture): up and down the
// other way round.
//
// Keypad 3 (or a USB pad's Home) opens the settings page: the board's DIP
// switches by MAME's names (lib/dips, starwars_dips.h), kept in
// starwars.dip next to the set. The game takes its options from its own
// copy of the switches in the X2212 (swopts.h), so the page's go there too,
// and a change starts the board again (the high scores kept).
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/watchdog.h"

#include "cvdiag.h"
#include "cvframes.h"
#include "cvpad.h"
#include "cvsd.h"
#include "vdp.h"
#include "gbkernel.h"
#include "handoff.h"
#include "swcv.h"
#include "swpad.h"
#include "swcard.h"
#ifndef SW_ESB
#include "dips/dipscard.h"
#include "starwars_dips.h"
#include "swopts.h"
#endif

#define OPEN_US     20000           // serve the console this long before the card's (blocking) start
#define WATCHDOG_MS 4000            // a hang reboots into the menu
#define NOTE_US     1000000         // the menu's note is brought up to date this often
#define DRAW_BY_US  10500           // a new picture is drawn only if the board's frame was done by now
#define FILE_MAX    0xE000          // the largest file looked at (a zip of the set is 46K)
// SW_ESB: the same plugin as The Empire Strikes Back (../esb/CMakeLists.txt),
// from MAME's "esb" set (NEEDS /ARCADE/esb.zip)
#ifdef SW_ESB
#define GAME        "Empire"        // in the menu's notes
#define TITLE       "THE EMPIRE"
#define TITLE2      "STRIKES BACK"
#define TAG         "ESB"
#define ROMS_HINT   "PUT MAME'S ESB.ZIP", "IN /ARCADE ON THE CARD"
#define WRONG_SET   "THAT ISN'T THE ESB SET", "PICK IT AGAIN NEXT TIME"
#else
#define GAME        "Star Wars"
#define TITLE       "STAR WARS"
#define TAG         "SW"
#define ROMS_HINT   "PUT MAME'S STARWARS.ZIP", "IN /ARCADE ON THE CARD"
#define WRONG_SET   "THAT ISN'T THE STAR WARS SET", "PICK IT AGAIN NEXT TIME"
#endif

static swcv_t enc;
static uint8_t list[SWCV_LIST_MAX];
static size_t list_len;
static bool list_pending;                   // built, not published yet
static uint32_t seen_frames;
static fs_t fs;
static bool card_ok;
#ifdef SW_ESB
// A message's canvas is the ROMs' own room (the messages come before they
// are loaded, or when they can't be), and a file is read into the vectors'
// (sw.h): this game's ROMs leave no RAM for either.
#define CANVAS      (*(canvas_t *)(void *)sw_rom_store())
_Static_assert(sizeof(canvas_t) <= SW_ROM_STORE, "the canvas fits the ROMs' room");
#define FILE_BUF    sw_loader_scratch()
#undef FILE_MAX
#define FILE_MAX    SW_LOADER_SCRATCH
#else
// a message's canvas; while the ROMs load, the file being looked at
static union {
    canvas_t canvas;
    uint8_t file[FILE_MAX];
} big __attribute__((aligned(4)));
#define CANVAS      big.canvas
#define FILE_BUF    big.file
// The settings page's sector for starwars.dip: past the canvas, in the
// file's room, which no one uses then (at the start the ROMs are in; on
// the page the board is stopped and the page is on the canvas)
#define SECTOR      (big.file + sizeof(canvas_t))
_Static_assert(sizeof(canvas_t) % 4 == 0 && sizeof(canvas_t) + 512 <= FILE_MAX, "the sector fits after the canvas");
#endif

// ---- the console, a list a TV frame ------------------------------------------------
static void publish(void) {
    if (list_pending && cvf_publish(list, list_len)) list_pending = false;
}

// TV frames the console has started since the last call (0: none yet, or
// the last list isn't out)
static uint32_t new_frames(void) {
    cvpad_task();
    cvf_task(time_us_32());
    watchdog_update();
    publish();
    if (list_pending) return 0;
    uint32_t f = cvf_frames(), n = f - seen_frames;
    seen_frames = f;
    return n;
}

static void send(void) {
    list_len = swcv_tv_frame(&enc, list);
    list_pending = true;
    publish();
}

// ---- messages ---------------------------------------------------------------------
static void centre(int y, const char *s, uint8_t colour, int scale) {
    int w = (int)strlen(s) * 8 * scale;
    canvas_text(&CANVAS, w < VDP_W ? (VDP_W - w) / 2 : 0, y, s, colour, scale);
}

static void message(const char *head, const char *l1, const char *l2, const char *l3) {
    canvas_init(&CANVAS);
#ifdef TITLE2
    centre(16, TITLE, C_LYELLOW, 2);
    centre(40, TITLE2, C_LYELLOW, 2);
#else
    centre(32, TITLE, C_LYELLOW, 3);
#endif
    if (head) centre(80, head, C_WHITE, 1);
    if (l1) centre(100, l1, C_GRAY, 1);
    if (l2) centre(112, l2, C_GRAY, 1);
    if (l3) centre(124, l3, C_GRAY, 1);
    centre(176, "RESET: BACK TO THE MENU", C_LBLUE, 1);
    swcv_canvas(&enc, &CANVAS.px[0][0]);
}

// serve the console, a list a frame, for us microseconds (forever: 0)
static void serve_for(uint32_t us) {
    static const sw_pokeys_t quiet;
    uint32_t t0 = time_us_32();
    while (!us || time_us_32() - t0 < us) {
        if (!new_frames()) continue;
        swcv_sound(&enc, &quiet, NULL, 0, false);
        send();
    }
}

static void __attribute__((noreturn)) fail(const char *why, const char *l2, const char *l3, const char *menu_note) {
    message("IT CAN'T START", why, l2, l3);
    cvf_note(menu_note);
    serve_for(0);
    for (;;) tight_loop_contents();
}

// ---- the card: the ROMs, and the X2212's file -----------------------------------------
// between a file's sectors: the console keeps its picture
static void card_tick(void) {
    static const sw_pokeys_t quiet;
    if (!new_frames()) return;
    swcv_sound(&enc, &quiet, NULL, 0, false);
    send();
}

// on the way back to the menu: the high scores and settings, if the game
// stored any since they were read
static swpad_t pad_state;
static bool opts_changed;
static bool nv_set;                         // the settings page's switches went into the X2212
// opts[2] in SWCARD_NV: 2 from 0.1.1 on, where colour is always on and
// invert starts on; a file from 0.1.0 keeps its scores but not its choices
#define OPTS_FORMAT 2

static void going_back(void) {
    if (!card_ok || (!sw_nvram_dirty() && !opts_changed && !nv_set)) return;
    const uint8_t opts[SWCARD_OPTS] = {enc.colour, pad_state.invert, OPTS_FORMAT, 0};
    watchdog_update();
    fs_set_writer(&fs, cvsd_write);
    if (swcard_nv_save(&fs, opts) && sw_nvram_dirty()) cvf_note(GAME ": scores saved");
    watchdog_update();
}

// ---- the game -----------------------------------------------------------------------
static uint8_t last_key = SWKEY_NONE;
static uint32_t last_usb, seen_pic, cyc_frac;
static uint32_t late, us_max, pics, pics_at_note;
#ifdef CVF_SERVE2
static uint32_t put_offs;                   // pictures put off (the note)
#endif
static int16_t speech[SW_SPEECH_MAX];

// the controller and a USB pad, once a list
typedef struct {
    uint8_t joy, fire, key;                 // cvf_input()'s
    bool have;                              // a USB pad, g
    gamepad_t g;
} controls_t;
// the settings page has just closed: nothing to the game till all is let
// go (the page closes when fire or 3 is let go, but keypad 0, the stick or
// a pad's button may still be held from it, and 0 swaps up and down)
static bool hold_off;

// the controls, and the settings page's keys from them (dips_keys(): the
// stick, the pad's d-pad or left stick; fire; keypad 3 or Home; keypad 0)
static unsigned controls(controls_t *c) {
    cvf_input(&c->joy, &c->fire, &c->key);
    c->have = cvpad_get(0, &c->g);
#ifdef SW_ESB
    return 0;
#else
    const uint32_t b = c->have ? c->g.buttons : 0;
    const int ax = c->have ? swpad_axis(c->g.lx) : 0, ay = c->have ? swpad_axis(c->g.ly) : 0;
    const bool up = !(c->joy & 1) || (b & GP_UP) || ay > 63, down = !(c->joy & 4) || (b & GP_DOWN) || ay < -63,
               left = !(c->joy & 8) || (b & GP_LEFT) || ax < -63, right = !(c->joy & 2) || (b & GP_RIGHT) || ax > 63,
               fire = (c->fire & 3) != 3 || (b & (GP_SOUTH | GP_EAST | GP_WEST | GP_NORTH | GP_L | GP_R | GP_ZL | GP_ZR));
    const int k = c->key == SWKEY_3 ? 3 : c->key == SWKEY_0 ? 0 : -1;
    return dips_keys(up, down, left, right, fire, k, -1, b & GP_HOME);
#endif
}

static void game_frame(uint32_t elapsed, controls_t c, unsigned keys) {
    uint32_t t0 = time_us_32();
    if (hold_off && !keys && c.key == SWKEY_NONE && !(c.have && c.g.buttons)) hold_off = false;
    if (hold_off) c = (controls_t){.joy = 0xff, .fire = 0xff, .key = SWKEY_NONE};
    const uint8_t joy = c.joy, fire = c.fire, key = c.key;
    const bool have = c.have;
    const gamepad_t g = c.g;
    bool flip = key == SWKEY_0 && last_key != SWKEY_0;     // the option button: up and down
    last_key = key;
    if (have) {
        if (g.buttons & ~last_usb & (GP_RSTICK | GP_CAPTURE)) flip = true;
        last_usb = g.buttons;
    } else last_usb = 0;
    if (flip) {
        pad_state.invert = !pad_state.invert;
        opts_changed = true;
    }
    sw_inputs_t in;
    swpad_frame(&pad_state, joy, fire, key, have ? &g : NULL, &in);
    sw_inputs(&in);

    // the board, for the frames since the last list (two at most: a slow
    // stretch slows the game rather than piling up)
    if (elapsed > 2) elapsed = 2;
    cyc_frac += SW_FRAME_CYCLES_Q8 * elapsed;
    sw_run(cyc_frac >> 8);
    cyc_frac &= 255;

    const sw_vec_t *v;
    int nv;
    uint32_t pic = sw_picture(&v, &nv);
    static uint8_t put_off;
    if (pic != seen_pic) {
        // a frame whose board took most of its time already (two vector
        // lists in it, say) leaves the drawing to the next, twice at most:
        // the list is out in time, and the console keeps the picture it has
        if (time_us_32() - t0 > DRAW_BY_US && put_off < 2) {
            put_off++;
#ifdef CVF_SERVE2
            put_offs++;
#endif
        } else {
            put_off = 0;
            pics += pic - seen_pic;
            seen_pic = pic;
            swcv_vectors(&enc, v, nv);
        }
    }
    bool talking;
    int ns = sw_speech(speech, SW_SPEECH_MAX, &talking);
    swcv_sound(&enc, sw_pokeys(), speech, ns, talking);
    send();
    uint32_t us = time_us_32() - t0;
    if (us > us_max) us_max = us;
}

#ifndef SW_ESB
// ---- the settings page (lib/dips's dips_frame()) ------------------------------------------
// The board stops while it's up. The page is drawn on a message's canvas,
// and its lists are a message's: no sound.
static dips_t dips;                         // the page, and the switches it sets

static void page_open(void *ctx) {
    (void)ctx;
    canvas_init(&CANVAS);
}

static void page_text(void *ctx, int col, int row, const char *s, uint8_t colour) {
    (void)ctx;
    canvas_fill(&CANVAS, col * 8, row * 8, (int)strlen(s) * 8, 8, C_BLACK);
    canvas_text(&CANVAS, col * 8, row * 8, s, colour, 1);
}

static void page_list(void *ctx) {
    static const sw_pokeys_t quiet;
    (void)ctx;
    if (dips.dirty) {
        dips_draw(&dips, page_text, NULL);
        swcv_canvas(&enc, &CANVAS.px[0][0]);
    }
    swcv_sound(&enc, &quiet, NULL, 0, false);
    send();
}

// the page's switches into the board's ports and into both of the X2212's
// copies (swopts.h), where the game reads them
static void set_switches(void) {
    uint8_t d0, d1;
    sw_switches(&d0, &d1);
    d0 = dips_port(&dips, 0, d0);
    d1 = dips_port(&dips, 1, d1);
    sw_set_switches(d0, d1);
    if (swopts_put(sw_nvram(), d0, d1)) nv_set = true;      // (starwars.nv saved with them on the way back)
}

// The page closed. Changed (starwars.dip written already): the switches
// into the board and the X2212, and the board at power on again with its
// X2212, whose recall brings them to the game; the screen black till its
// first picture, and the yoke's range found again after the self-test, as
// at the start. Not changed: the board carries on, its picture drawn over
// the page.
static void page_back(void *ctx, bool changed) {
    (void)ctx;
    if (changed) {
        if (!dips.saved) cvf_note(GAME ": settings not saved");
        set_switches();
        sw_reset();
        seen_pic = cyc_frac = 0;
        pad_state = (swpad_t){.invert = pad_state.invert};
        swcv_vectors(&enc, NULL, 0);        // black, till the game's first picture
    } else {
        const sw_vec_t *v;
        int nv;
        sw_picture(&v, &nv);
        swcv_vectors(&enc, v, nv);
    }
    hold_off = true;
    seen_frames = cvf_frames();             // the late count from here
}

static const dips_calls_t page_calls = {page_open, page_list, page_back};

// At the start, with the X2212 read and before the board runs: a good
// starwars.dip's switches into the board and the X2212; without one (or
// the menu's empty one) the page shows the X2212's own copy, or MAME's
// defaults where it has none (the game would seed it from those).
static void settings_start(void) {
    dips_init(&dips, &starwars_dips);
    if (dips_load(&dips, &fs, swcard_folder(), SECTOR)) {
        set_switches();
        sw_nvram_recall();
    } else {
        uint8_t d[2];
        if (swopts_get(sw_nvram(), &d[0], &d[1])) {
            for (int p = 0; p < 2; p++) dips.port[p] = (uint8_t)((dips.port[p] & ~starwars_dips.shown[p]) | (d[p] & starwars_dips.shown[p]));
            memcpy(dips.edit, dips.port, sizeof dips.edit);
        }
        uint8_t d0, d1;
        sw_switches(&d0, &d1);
        sw_set_switches(dips_port(&dips, 0, d0), dips_port(&dips, 1, d1));
    }
    fs_set_writer(&fs, cvsd_write);         // (for the page's dips_save())
}
#endif

// the menu's bottom line, should RESET come: the game's pictures a second,
// TV frames the cart was late for, its slowest frame
static void update_note(void) {
    static uint32_t t_last, late_last;
    uint32_t t = time_us_32();
    if (t - t_last < NOTE_US) return;
    unsigned per_s = MIN(pics - pics_at_note, 99u), dl = MIN(late - late_last, 99u), ms = MIN(us_max / 1000, 99u),
             tenths = us_max / 100 % 10;
    char n[48];
#ifdef CVF_SERVE2
    // with cvfserve.S's loop: p, pictures put off in the last second; s and h,
    // addresses core 1 took for a select or the header on two samples and
    // then refused, since the start (the old loop would have stopped for each)
    static uint32_t put_last;
    uint32_t unsel, early, unhdr;
    cvf_bus_counts(&unsel, &early, &unhdr);
    snprintf(n, sizeof n, TAG " %u/s %uL %u.%ums p%u s%u h%u", per_s, dl, ms, tenths, (unsigned)MIN(put_offs - put_last, 99u),
             (unsigned)MIN(unsel, 9999u), (unsigned)MIN(unhdr, 9999u));
    put_last = put_offs;
#else
    snprintf(n, sizeof n, TAG " %s %u/s %uL %u.%ums", enc.colour ? "col" : "bw", per_s, dl, ms, tenths);
#endif
    cvf_note(n);
    t_last = t;
    late_last = late;
    pics_at_note = pics;
    us_max = 0;
}

int main(void) {
    static const cvf_config_t cfg = {gbkernel_bin, GBKERNEL_BIN_LEN, handoff_bin, HANDOFF_BIN_LEN};
    cvf_start(&cfg);
    cvd_start();
    cvd_stage(1);
    cvpad_init();
    swcv_init(&enc);
    swcv_set_colour(&enc, true);            // always in colour
    pad_state.invert = true;                // up aims down, until the option button
    message("LOOKING FOR THE ROMS", "ON THE CARD", NULL, NULL);
    serve_for(OPEN_US);

    if (!cvsd_card_in() || !cvsd_init()) fail(cvsd_card_in() ? "THE CARD DIDN'T ANSWER" : "NO CARD IN THE SLOT", NULL, NULL, GAME ": no card");
    if (fs_mount(&fs, cvsd_read) != FS_OK) fail("NO FAT OR EXFAT ON THE CARD", NULL, NULL, GAME ": the card didn't mount");
    card_ok = true;
    cvd_stage(2);
    watchdog_enable(WATCHDOG_MS, true);
    // The set where the menu found it (NEEDS), then the rest of its
    // folder. From an older menu: CVPLUGIN_NEED0 and its folder, then
    // where it was before.
    fs_file_t f;
    const char *path = cvsd_need(0, &f);
    const bool menu = path != NULL;
    if (!menu && fs_find(&fs, CVPLUGIN_NEED0, &f) == FS_OK && !f.is_dir) path = CVPLUGIN_NEED0;
    uint32_t found = 0;
    if (path) found = swcard_load_here(&fs, path, &f, found, FILE_BUF, FILE_MAX, card_tick);
    if (!menu) found = swcard_load_roms(&fs, found, FILE_BUF, FILE_MAX, card_tick);
    cvd_stage(3);
    if (found != SWROMS_ALL) {
        int missing = 0;
        const char *first = "";
        for (int i = 0; i < SW_ROM_FILES; i++)
            if (!(found & 1u << i)) { if (!missing++) first = sw_rom_files[i].name; }
        char l2[40], note[33];
#ifdef SW_ESB
        if (!found) snprintf(l2, sizeof l2, "NONE OF ITS 14 FILES IS THERE");
        else snprintf(l2, sizeof l2, "%d OF 14 MISSING: %.14s", missing, first);
#else
        if (!found) snprintf(l2, sizeof l2, "NONE OF ITS 13 FILES IS THERE");
        else snprintf(l2, sizeof l2, "%d OF 13 MISSING: %.14s", missing, first);
#endif
        for (char *c = l2; *c; c++)
            if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
#ifdef SW_ESB
        snprintf(note, sizeof note, GAME ": %d of 14 ROMs missing", missing);
#else
        snprintf(note, sizeof note, "Star Wars: %d of 13 ROMs missing", missing);
#endif
        if (menu) {                         // the set the menu gave: it asks for another next time
            cvsd_need_bad(0);
            fail(WRONG_SET, l2, note);
        }
        fail(ROMS_HINT, l2, note);
    }
    sw_init();
    uint8_t opts[SWCARD_OPTS] = {0};
    if (swcard_nv_load(&fs, opts)) {        // the scores, and how it was last played
        if (opts[2] == OPTS_FORMAT) pad_state.invert = opts[1] != 0;
    }
#ifndef SW_ESB
    settings_start();
#endif
    cvf_on_exit(going_back);
    cvd_stage(4);
    cvf_note(GAME);

    for (;;) {
        uint32_t n = new_frames();
        if (!n) continue;
        controls_t c;
        const unsigned keys = controls(&c);
#ifndef SW_ESB
        if (dips_frame(&dips, keys, &fs, swcard_folder(), SECTOR, &page_calls, NULL))
#endif
        {
            if (n > 1) late += n - 1;
            game_frame(n, c, keys);
        }
        update_note();
    }
}
