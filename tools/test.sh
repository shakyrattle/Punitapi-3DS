#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Desktop regression checks. Usage: tools/test.sh DUMP.ic2   (or: make test ROM=DUMP.ic2)
[ -f "$1" ] || { echo "usage: $0 DUMP.ic2"; exit 2; }
H=build_host/host; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; bad=0
"$H" "$1" -s "$T/on" 40 08:56 30 >"$T/boot" 2>&1; grep -q 'halted 0' "$T/boot" && echo "ok   cold boot powers on" || { echo "FAIL cold boot"; bad=1; }
for m in "" -noskip -slowcpu; do "$H" "$1" $m 40 08:56 30 2>&1 | grep -oE 'hash [0-9a-f]+' >"$T/b$m" & done; wait
cmp -s "$T/b" "$T/b-noskip" && cmp -s "$T/b" "$T/b-slowcpu" && echo "ok   power-on is identical with and without shortcuts" || { echo "FAIL power-on differs"; cat "$T"/b*; bad=1; }
for s in 1 2 3; do for m in "" -noskip -slowcpu; do "$H" "$1" -l "$T/on" $m r2500:$s >"$T/r$s$m" 2>&1 & done; done; wait
for s in 1 2 3; do
  a=$(grep -oE 'hash [0-9a-f]+' "$T/r$s"); b=$(grep -oE 'hash [0-9a-f]+' "$T/r$s-noskip")
  c=$(grep -oE 'hash [0-9a-f]+' "$T/r$s-slowcpu"); [ -n "$a" ] && [ "$a" = "$c" ] && echo "ok   fast CPU loop is exact, random play $s" || { echo "FAIL fast CPU $s: $a / $c"; bad=1; }
  [ -n "$a" ] && [ "$a" = "$b" ] && echo "ok   idle skip is exact, random play $s ($a)" || { echo "FAIL random play $s: $a / $b"; bad=1; }
  grep -iE 'unknown|unmapped|unsupported' "$T/r$s" && bad=1
done
# 3DS mode (source/core/mods.c): a new game through the story and birthday, then random play
for s in 1 2; do for m in "" -slowcpu; do "$H" "$1" $m -mods -newgame t08644430 40 08:56 1300 r2500:$s >"$T/m$s$m" 2>&1 & done; done; wait
for s in 1 2; do
  a=$(grep -oE 'hash [0-9a-f]+' "$T/m$s"); b=$(grep -oE 'hash [0-9a-f]+' "$T/m$s-slowcpu")
  [ -n "$a" ] && [ "$a" = "$b" ] && echo "ok   3DS mode, new game, random play $s" || { echo "FAIL 3DS mode $s: $a / $b"; bad=1; }
  grep -iE 'unknown|unmapped|unsupported|refused' "$T/m$s" && bad=1
done
# starting over after another game must look exactly like a first start (the story waits for its music)
mkdir "$T/first" "$T/again"
"$H" "$1" -o "$T/first" -mods -newgame 40 08:56 380 @end >/dev/null 2>&1 & "$H" "$1" -o "$T/again" -mods 40 08:56 1500 R 40 08:56 380 @end >/dev/null 2>&1 & wait
cmp -s "$T/first/0000_end.ppm" "$T/again/0000_end.ppm" && echo "ok   start over behaves like a first start" || { echo "FAIL start over differs from a first start"; bad=1; }
# 3DS mode's directions (source/core/pad.c) against the toy's own Select button, in every still menu
"$H" "$1" -mods -s "$T/home" 40 08:56 1500 >/dev/null 2>&1
while read -r a; do build_host/navtest "$1" "$T/home" $a >"$T/n${a%% *}" 2>&1 & done <<END
0c 3 6 2
13 4 c 3 4
14 1 5 4
17 4 c 7 5
1a 3 6 1
21 2 3 1
22 3 6 1
23 2 4 7 4
24 2 4 5 7 ~
25 4 c 3 1
26 1 2 3
END
build_host/navtest "$1" "$T/home" 0b 0 7 21 0 '~' >"$T/castle" 2>&1 & wait
for f in "$T"/n[0-9]*; do l=$(tail -n1 "$f"); case "$l" in *" 0 problems") echo "ok   directions, $l";; *) echo "FAIL directions ${f##*/n}"; cat "$f"; bad=1;; esac; done
printf '%s\n' '0: left>6 right>1 up>3 down>3' '1: left>0 right>2 up>4 down>4' '2: left>1 right>3 up>6 down>6' '3: left>2 right>4 up>0 down>0' '4: left>3 right>5 up>1 down>1' '5: left>4 right>6 up>1 down>1' '6: left>5 right>0 up>2 down>2' >"$T/want"
head -n7 "$T/castle" | cmp -s - "$T/want" && echo "ok   directions, castle menu" || { echo "FAIL castle menu"; cat "$T/castle"; bad=1; }
# the straw: 160 side changes in 5 seconds must be held to a hand's speed, and holding it on one side is one swing
sw(){ "$H" "$1" -l "$T/home" -pad $2 2>&1 | grep -oE 'swings [0-9]+'; }
k=$(i=0; while [ $i -lt 80 ]; do printf '1000:1:0 2000:1:0 '; i=$((i+1)); done); a=$(sw "$1" "$k"); b=$(sw "$1" 1000:160:0)
[ "$a/$b" = "swings 32/swings 1" ] && echo "ok   straw speed limit" || { echo "FAIL straw: $a / $b"; bad=1; }
# English (data/english.bin): only pictures may differ, taking it out must restore the dump exactly, a damaged file is refused
P="-mods -newgame t08644430"; E="-en data/english.bin"; last(){ grep '^frame' "$1"; }
"$H" "$1" $P 40 08:56 1300 r2500:1 >"$T/e_ja" 2>&1 & "$H" "$1" $P $E 40 08:56 1300 r2500:1 >"$T/e_en" 2>&1 & "$H" "$1" $P $E en0 40 08:56 1300 r2500:1 >"$T/e_off" 2>&1 &
head -c 9000 data/english.bin >"$T/cut.bin"; "$H" "$1" -en "$T/cut.bin" 1 >"$T/e_cut" 2>&1; wait
[ -n "$(last "$T/e_ja")" ] && [ "$(last "$T/e_ja")" = "$(last "$T/e_off")" ] && echo "ok   English on, then off, is the original again" || { echo "FAIL English off differs"; bad=1; }
[ "$(last "$T/e_ja" | sed 's/hash.*//')" = "$(last "$T/e_en" | sed 's/hash.*//')" ] && [ "$(last "$T/e_ja")" != "$(last "$T/e_en")" ] && echo "ok   English changes the pictures and not the game" || { echo "FAIL English changes the game"; last "$T/e_ja"; last "$T/e_en"; bad=1; }
grep -q refused "$T/e_cut" && echo "ok   a damaged English file is refused" || { echo "FAIL damaged English file accepted"; bad=1; }
# The drink list rolls one place back on "left": it has arrived after 6 ticks, and right then left ends where it began
if [ -f "$T/home" ]; then
"$H" "$1" -l "$T/home" -mods goto0d 150 -s "$T/drink.st" 1 >/dev/null 2>&1; 
# the drinks only: lines 45 to 69, without the blinking frame at either end
row(){ y=45; while [ $y -lt 70 ]; do tail -c 61440 "$1" | tail -c +$((y*384+25)) | head -c 336; y=$((y+1)); done; }
for t in "soon 100:3:3" "late 100:3:60" "still 60" "back 200:3:30 100:3:60"; do set -- "$1" $t; r="$1"; n=$2; shift 2; mkdir -p "$T/roll_$n"; "$H" "$r" -l "$T/drink.st" -mods -pad -o "$T/roll_$n" "$@" @p >/dev/null 2>&1; row "$T/roll_$n/0000_p.ppm" >"$T/$n.row"; set -- "$r"; done
cmp -s "$T/soon.row" "$T/late.row" && cmp -s "$T/still.row" "$T/back.row" && ! cmp -s "$T/still.row" "$T/late.row" && echo "ok   the drink list rolls back by one" || { echo "FAIL drink list"; bad=1; }
fi
# the corner clock: hidden while the home screen shows its own (Back switches that), right elsewhere, and 29 February exists
c=$("$H" "$1" -l "$T/home" -mods t36361500 40 time goto0b 40 time t06000420 40 time t00186340 3 time t36686340 3 time goto0a 60 time 40:4 40 time 40:4 40 time 2>/dev/null | tr '\n' ' ')
[ "$c" = "none 12/28 17:05 2/29 0:07 1/1 23:59 12/31 23:59 none 12/31 23:59 none " ] && echo "ok   corner clock" || { echo "FAIL corner clock: $c"; bad=1; }
# the pause menu's sounds: move, OK, Back
c=$("$H" "$1" clip0 clip1 clip2 2>/dev/null | tr '\n' ' ')
[ "$c" = "1158 at 12000, 104e70e6 798 at 11025, 3d42a52c 2416 at 12000, f7884060 " ] && echo "ok   menu sounds" || { echo "FAIL menu sounds: $c"; bad=1; }
# the guide's sprites
c=$("$H" "$1" art 2>/dev/null | grep sprites,); [ "$c" = "43 of 43 sprites, 8582b79f" ] && echo "ok   guide sprites" || { echo "FAIL guide sprites: $c"; bad=1; }
# the smoothed picture: redoing only what changed must equal doing everything
c=$("$H" "$1" -l "$T/home" -mods smooth300 2>/dev/null | grep smoothed); [ "$c" = "smoothed: 0 wrong, 7a1c283e" ] && echo "ok   smoothing" || { echo "FAIL smoothing: $c"; bad=1; }
c=$("$H" "$1" -l "$T/home" -mods light smooth300 2>/dev/null | grep smoothed); case "$c" in "smoothed: 0 wrong, 7a1c283e") echo "FAIL light smoothing is not in use"; bad=1;; "smoothed: 0 wrong, "*) echo "ok   light smoothing";; *) echo "FAIL light smoothing: $c"; bad=1;; esac
exit $bad
