#!/bin/sh
# test/run.sh -- the plugin on a Mac: its own code (src/) run against the
# starter kit's models of the console, the card and the pads (the kit's
# test/host), with a script of inputs, then the lists it sent played to the
# SDK's real frame kernel in headless MAME, whose picture must be the
# model's.
#
#   PARROTCART_KIT=path/to/kit STARWARS_ZIP=path/to/starwars.zip test/run.sh [test ...]
#
#   starwars        no card; then the set, a coin, a game
#   starwars-dips   the settings page (keypad 3): starwars.dip, the X2212's copies
#   starwars-mame   MAME's own Star Wars with the X2212 the plugin wrote
#
# PARROTCART_KIT is the starter kit (https://github.com/plasticbugs/parrot-plugin-template),
# with lib/dips: its test/host builds this plugin for the Mac, its
# tools/mkcard.sh makes the card images (a Mac's hdiutil) and its
# tools/mame-replay.sh plays the lists. STARWARS_ZIP is MAME's starwars.zip,
# which never goes in the repository. The MAME steps need mame, sjasmplus
# and MAME_ROMPATH, a folder with the ColecoVision's BIOS, coleco.zip
# (NO_MAME=1 skips them). Output in $TMPDIR/parrotcart-test.
#
# The board's code from MAME's (sw.c, tms5220.c) is built as someone else's,
# without UBSan: the release's shifts of negative numbers and a wrapping
# counter there are what the M33 does as meant.
set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/.." && pwd)
kit=${PARROTCART_KIT:?set PARROTCART_KIT to the starter kit folder}
kit=$(cd "$kit" && pwd)
[ -f "$kit/test/host/build.sh" ] && [ -f "$kit/lib/dips/dips.h" ] || { echo "test/run.sh: $kit isn't the kit, with lib/dips" >&2; exit 2; }
out=${TMPDIR:-/tmp}/parrotcart-test
mkdir -p "$out"
names=$(sed -n 's/^if wanted \([A-Za-z0-9_-]*\);.*/\1/p' "$0" | sort -u)
for want in "$@"; do
    printf '%s\n' "$names" | grep -qx -- "$want" || { echo "test/run.sh: no test \"$want\". The tests:" $names >&2; exit 2; }
done
wanted() { [ -z "$ONLY" ] && return 0; case " $ONLY " in *" $1 "*) return 0 ;; esac; return 1; }
ONLY="$*"
status=0
have_mame=1
[ -z "${NO_MAME:-}" ] && command -v mame >/dev/null 2>&1 && command -v sjasmplus >/dev/null 2>&1 && [ -n "${MAME_ROMPATH:-}" ] || have_mame=0
[ $have_mame = 1 ] || echo "(no MAME step: NO_MAME is set, mame or sjasmplus isn't here, or MAME_ROMPATH isn't set)"

# The Mac build takes the kit's lib/dips, as CMakeLists.txt names it
# (${PARROTCART_DIR}/lib): it must be this copy, byte for byte
for f in "$top"/lib/dips/*; do
    cmp -s "$f" "$kit/lib/dips/$(basename "$f")" || { echo "test/run.sh: the kit's lib/dips/$(basename "$f") isn't this repository's copy" >&2; exit 2; }
done

# the plugin for the Mac: src/ as the cart builds it (CMakeLists.txt's
# NEEDS, lib/dips), the board's MAME ports as someone else's (no UBSan)
bin=$out/starwars-host/run
mkdir -p "$out/starwars-host"
"$kit/test/host/build.sh" "$top/src" "$bin" --vendor sw.c --vendor tms5220.c --include ../test/host \
    2>"$out/starwars-host/build.log" || { echo "the Mac build FAILED:"; head -20 "$out/starwars-host/build.log"; exit 1; }
if grep -v '^ld: warning' "$out/starwars-host/build.log" | grep -q 'warning:'; then
    echo "FAIL: warnings:"; grep 'warning:' "$out/starwars-host/build.log" | head; status=1
fi

# run NAME [patterns] -- the plugin on the models, with PC_* set by the
# caller (the lists back to back, as the speech sends them); the log must
# match each pattern (grep -E), and MAME's kernel show the same picture
run() {
    name=$1; shift
    o=$out/$name
    rm -rf "$o"; mkdir -p "$o"
    echo "$name"
    PC_OUT=$o PC_BACK_TO_BACK=1 "$bin" >"$o/run.txt" 2>&1 || true
    unset PC_SCRIPT PC_END PC_CARD PC_NEED0
    if grep -Eq '^FAIL|runtime error|Sanitizer' "$o/run.txt"; then
        echo "  FAIL:"; grep -E '^FAIL|runtime error|Sanitizer' "$o/run.txt" | head -5 | sed 's/^/    /'; status=1
    elif ! grep -q 'back to the menu' "$o/log.txt"; then
        echo "  FAIL: the run didn't end:"; tail -3 "$o/run.txt" | sed 's/^/    /'; status=1
    fi
    for want in "$@"; do
        grep -Eq -- "$want" "$o/log.txt" || { echo "  FAIL: nothing in $o/log.txt matches: $want"; status=1; }
    done
    if [ $have_mame = 1 ]; then
        if "$kit/tools/mame-replay.sh" "$o/lists.bin" "$o" 200 >"$o/mame.log" 2>&1 &&
           python3 -I "$kit/tools/png256.py" same "$o/screen.png" "$o/mame-256x192.png" >>"$o/mame.log" 2>&1; then
            echo "  MAME: the real kernel shows the same picture ($(grep -o '[0-9]* of [0-9]* lists run' "$o/mame.log"))"
            grep -q 'replay: 0 lists took longer' "$o/mame.log" || { echo "  FAIL in MAME: $(grep 'took longer' "$o/mame.log")"; status=1; }
        else
            echo "  FAIL in MAME:"; tail -3 "$o/mame.log" | sed 's/^/    /'; status=1
        fi
    fi
}

detach() { hdiutil detach -quiet "$1" 2>/dev/null || { sleep 1; hdiutil detach -quiet -force "$1"; }; }
# a card image from a tree: card TREE NAME -> $out/card-NAME.cdr (FAT32, MBR)
card() { "$kit/tools/mkcard.sh" "$1" "$out/card-$2.cdr" fat32 mbr >/dev/null; }
# a new tree with the set in /ARCADE: tree NAME -> $out/tree-NAME
tree() {
    t=$out/tree-$1
    rm -rf "$t"; mkdir -p "$t/ARCADE" "$t/PLUGINS/ARCADE"
    cp "$STARWARS_ZIP" "$t/ARCADE/starwars.zip"
}
# macOS's fsck of a card the plugin wrote to
card_fsck() {
    dev=$(hdiutil attach -nomount -readonly "$out/card-$1.cdr" | awk '$1 ~ /s[0-9]+$/ {d = $1} END {print d}')
    if fsck_msdos -n "$dev" >"$out/fsck-$1.log" 2>&1; then echo "  macOS: fsck clean"
    else echo "  FAIL: fsck_msdos (fsck-$1.log)"; status=1; fi
    detach "${dev%s*}"
}
# a card's /ARCADE/FILE copied out to $out/NAME.FILE (none: no copy)
take() {
    mnt=$out/mnt-$1; mkdir -p "$mnt"
    rm -f "$out/$1.$2"
    hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-$1.cdr"
    [ ! -f "$mnt/ARCADE/$2" ] || cp "$mnt/ARCADE/$2" "$out/$1.$2"
    detach "$mnt"
}
# the checks: is NAME's starwars.dip WANT (hex)? starwars.nv's copies WANT? the snap's shields N?
dip_is() {
    got=$(od -An -tx1 "$out/$1.starwars.dip" 2>/dev/null | tr -d ' \n' || true)
    if [ "$got" = "$2" ]; then echo "  starwars.dip: $got ($3)"; else echo "  FAIL: starwars.dip is ${got:-not there}, not $2"; status=1; fi
}
nv_is() {        # (none: no starwars.nv, as when the game stored nothing and the page changed nothing)
    got=none
    [ ! -f "$out/$1.starwars.nv" ] || got=$(python3 -I "$here/swnv.py" show "$out/$1.starwars.nv" 2>&1 || true)
    if [ "$got" = "$2" ]; then echo "  starwars.nv: $got"; else echo "  FAIL: starwars.nv: $got (not $2)"; status=1; fi
}
shields_are() {
    got=$(python3 -I "$here/shields.py" "$out/$1/$2.png" "$kit" 2>&1 || true)
    if [ "$got" = "$3" ]; then echo "  the game: $got shields ($2.png)"; else echo "  FAIL: $2.png shows shields $got, not $3"; status=1; fi
}
no_dip() {
    if [ -f "$out/$1.starwars.dip" ]; then echo "  FAIL: a starwars.dip where the page didn't change anything"; status=1
    else echo "  no starwars.dip made"; fi
}

# a coin, the start, and the game well under way (its first wave): the shields at the top
game="16000:key=* 16150:key= 17000:key=1 17150:key= 34000:snap=game"

if wanted starwars; then
    PC_END=1500 run starwars-nocard 'note "Star Wars: no card"' 'back to the menu'
    if [ -z "${STARWARS_ZIP:-}" ]; then
        echo "starwars-play"; echo "  (left out: STARWARS_ZIP isn't set)"
    else
        tree play; card "$out/tree-play" play
        PC_CARD=$out/card-play.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=36000 PC_SCRIPT="9000:snap=attract $game" \
            run starwars-play 'note "SW col [0-9]+/s 0L'
        shields_are starwars-play game 6
        take play starwars.nv; nv_is play none         # (the game stored nothing yet: the release's way)
        take play starwars.dip; no_dip play
        card_fsck play
    fi
fi

# The settings page, with STARWARS_ZIP. Its page: keypad 3 opens and closes
# it, the stick picks a line (SHIELDS first) and changes it, fire closes it
# too. A game's shields are read from its picture (shields.py), and the X2212
# the plugin saves on the way back to the menu (swnv.py).
page_9="12000:key=3 12100:key= 12500:snap=page 12600:joy=left 12700:joy= 13000:snap=changed
    13100:key=3 13200:key= 13400:snap=restart"         # shields 6 to 9 (left: round to the last)
game_late="26000:key=* 26150:key= 27000:key=1 27150:key= 44000:snap=game"     # $game, after the board's new start
dip_9=4449505301029b020000000000000010     # "DIPS", 1, 2 ports: 9b (MAME's DSW0, 9 shields) 02 (DSW1), the check
if wanted starwars-dips; then
    if [ -z "${STARWARS_ZIP:-}" ]; then
        echo "starwars-dips"; echo "  (left out: STARWARS_ZIP isn't set)"
    else
        # (a) the page opened and shut with nothing changed (the game's
        # picture back), then 9 shields: starwars.dip, the board started
        # again, a game with 9 shields, and the X2212 saved with them
        tree dips; card "$out/tree-dips" dips; cp "$out/card-dips.cdr" "$out/card-none.cdr"
        PC_CARD=$out/card-dips.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=46000 PC_SCRIPT="10000:key=3 10100:key= 10500:snap=page0
            10600:key=3 10700:key= 11500:snap=back $page_9 $game_late" run starwars-dips 'note "SW col [0-9]+/s 0L'
        take dips starwars.dip; dip_is dips $dip_9 "9 shields"
        take dips starwars.nv; nv_is dips "dsw0 9b dsw1 02 both copies, sums ok"
        shields_are starwars-dips game 9
        card_fsck dips
        # (b) the same card again, the page left shut: 9 shields from the start
        PC_CARD=$out/card-dips.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=36000 PC_SCRIPT="$game" run starwars-dips-kept
        shields_are starwars-dips-kept game 9
        # (c) a card whose page was never opened: no starwars.dip, 6 shields
        PC_CARD=$out/card-none.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=36000 PC_SCRIPT="$game" run starwars-dips-none
        take none starwars.dip; no_dip none
        take none starwars.nv; nv_is none none
        shields_are starwars-dips-none game 6
        # (d) starwars.dip as firmware 1.14's menu makes it (USES dips): 16
        # zeros, the factory's settings, and the page's change written into
        # it, this time with a USB pad (Home, the d-pad, a face button)
        tree menu; head -c 16 /dev/zero > "$out/tree-menu/ARCADE/starwars.dip"; card "$out/tree-menu" menu
        PC_CARD=$out/card-menu.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=16000 PC_SCRIPT="2000:pad= 12000:pad=home 12100:pad=
            12500:snap=page 12600:pad=left 12700:pad= 13000:snap=changed 13100:pad=south 13200:pad= 13400:snap=restart" \
            run starwars-dips-menu
        take menu starwars.dip; dip_is menu $dip_9 "the menu's file, now 9 shields"
        take menu starwars.nv; nv_is menu "dsw0 9b dsw1 02 both copies, sums ok"
        card_fsck menu
        # (f) starwars.nv with switches of its own (7 shields, free play;
        # good sums) and no starwars.dip: the page shows them, shut again
        # changes nothing, and the game plays them (a start with no coin)
        tree nv; python3 -I "$here/swnv.py" make "$out/tree-nv/ARCADE/starwars.nv" 99 00; card "$out/tree-nv" nv
        PC_CARD=$out/card-nv.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=36000 PC_SCRIPT="10000:key=3 10100:key= 10500:snap=page
            10600:key=3 10700:key= 17000:key=1 17150:key= 34000:snap=game" run starwars-dips-nv
        take nv starwars.dip; no_dip nv
        take nv starwars.nv; nv_is nv "dsw0 99 dsw1 00 both copies, sums ok"
        shields_are starwars-dips-nv game 7
        # (g) starwars.nv whose $90 copy has a bad sum and whose $00 copy
        # says 7 shields and free play (the game would take that one) beside
        # (a)'s starwars.dip: the game plays the file's 9 shields, both copies
        # written again with good sums
        tree bad; python3 -I "$here/swnv.py" make "$out/tree-bad/ARCADE/starwars.nv" 99 00 --bad 90
        cp "$out/dips.starwars.dip" "$out/tree-bad/ARCADE/starwars.dip"; card "$out/tree-bad" bad
        PC_CARD=$out/card-bad.cdr PC_NEED0=/ARCADE/starwars.zip PC_END=36000 PC_SCRIPT="$game" run starwars-dips-bad
        take bad starwars.nv; nv_is bad "dsw0 9b dsw1 02 both copies, sums ok"
        shields_are starwars-dips-bad game 9
    fi
fi

# MAME's own Star Wars (0.288) against the plugin's X2212, with
# STARWARS_ZIP and starwars-dips's (a) run first: MAME seeds a blank X2212
# from 9 shields on its switches (a cfg file) and its copies must be the
# plugin's, nibble for nibble; MAME given the plugin's X2212 and its
# switches left at the factory's must start a game with 9 shields; and with
# neither, 6. MAME headless, as always.
mame_sw() {     # mame_sw NAME SECONDS: MAME's Star Wars in $out/NAME (its cfg and nvram folders there)
    m=$out/$1
    SW_KEYS="12:coin 13:fire" SW_PEEK=16 SDL_VIDEODRIVER=dummy mame starwars -rompath "$out/sw-roms" \
        -video none -videodriver dummy -window -nomaximize -sound none -nothrottle -skip_gameinfo \
        -seconds_to_run "$2" -cfg_directory "$m/cfg" -nvram_directory "$m/nvram" -snapshot_directory "$m/snap" \
        -input_directory "$m/inp" -state_directory "$m/sta" -diff_directory "$m/diff" -comment_directory "$m/comments" \
        -autoboot_script "$here/swmame.lua" >"$m/mame.log" 2>&1
}
shields_in_mame() {
    got=$(sed -n 's/^shields \([0-9]*\) at.*/\1/p' "$out/$1/mame.log")
    if [ "$got" = "$2" ]; then echo "  MAME: a game with $got shields"; else echo "  FAIL: MAME's game has ${got:-no} shields, not $2"; status=1; fi
}
if wanted starwars-mame; then
    echo "starwars-mame"
    if [ -z "${STARWARS_ZIP:-}" ] || [ -n "${NO_MAME:-}" ] || ! command -v mame >/dev/null 2>&1; then
        echo "  (left out: STARWARS_ZIP isn't set, or no MAME)"
    elif [ ! -f "$out/dips.starwars.nv" ]; then
        echo "  (left out: starwars-dips's (a) hasn't run)"
    else
        rm -rf "$out/sw-roms" "$out"/mame-sw-*; mkdir -p "$out/sw-roms"
        cp "$STARWARS_ZIP" "$out/sw-roms/starwars.zip"
        # MAME's switches: 9 shields (DSW0's bits 0-1 at 3), an X2212 it seeds
        mkdir -p "$out/mame-sw-seed/cfg" "$out/mame-sw-seed/nvram"
        cat > "$out/mame-sw-seed/cfg/starwars.cfg" <<'EOF'
<?xml version="1.0"?>
<mameconfig version="10">
    <system name="starwars">
        <input>
            <port tag=":DSW0" type="DIPSWITCH" mask="3" defvalue="0" value="3" />
        </input>
    </system>
</mameconfig>
EOF
        mame_sw mame-sw-seed 17 || true
        shields_in_mame mame-sw-seed 9
        python3 -I "$here/swnv.py" x2212 "$out/dips.starwars.nv" "$out/mame-sw-plugin.x2212"
        a=$(od -An -tx1 -j 0 -N 8 "$out/mame-sw-seed/nvram/starwars/x2212" 2>/dev/null; od -An -tx1 -j 144 -N 8 "$out/mame-sw-seed/nvram/starwars/x2212" 2>/dev/null)
        b=$(od -An -tx1 -j 0 -N 8 "$out/mame-sw-plugin.x2212"; od -An -tx1 -j 144 -N 8 "$out/mame-sw-plugin.x2212")
        a=$(echo $a); b=$(echo $b)
        if [ -n "$a" ] && [ "$a" = "$b" ]; then echo "  MAME's X2212 seeded from 9 shields: the plugin's copies ($b)"
        else echo "  FAIL: MAME's copies ${a:-(none)}, the plugin's $b"; status=1; fi
        # the plugin's X2212, MAME's switches the factory's
        mkdir -p "$out/mame-sw-x2212/nvram/starwars"; cp "$out/mame-sw-plugin.x2212" "$out/mame-sw-x2212/nvram/starwars/x2212"
        mame_sw mame-sw-x2212 17 || true
        shields_in_mame mame-sw-x2212 9
        echo "  MAME then: $(python3 -I "$here/swnv.py" show "$out/mame-sw-x2212/nvram/starwars/x2212")"
        # neither
        mkdir -p "$out/mame-sw-default/nvram"
        mame_sw mame-sw-default 17 || true
        shields_in_mame mame-sw-default 6
    fi
fi
[ $status = 0 ] && echo "all passed" || echo "FAILED"
exit $status
