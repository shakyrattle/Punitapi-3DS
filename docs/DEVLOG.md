# Development log

How the port came about, and the problems worth remembering. Addresses are the toy's own, in hexadecimal.

## The runtime

* The starting point was an 8 MB file that turned out to be the flash chip of the toy. Its program, saves, graphics archive and
  sound clips were mapped first, then a runtime for the CPU, timers, video and sound was written with a desktop harness.
* Early faults: a flash bank error that hung the game after setting the time, wrong block lengths in the ADPCM decoder, and missing sprite
  zoom and rotation, noticed because the title animation had holes.
* Skipping the firmware's idle loops had to be made bit-exact: the first version changed the game.
* The first run in Azahar was far too slow (41 ms per tick in busy scenes). A new CPU loop and renderer brought that to about 23 ms, checked
  at every step against the slower reference versions.
* The game still fell behind although ticks were within budget, because every picture waited for the display. It now waits only when ahead.

## 3DS mode

* `source/core/mods.c` edits the program in memory: the list of setup pages at `3F410`, the settings icons at `3F44E`, one instruction at `10735`.
* The current scene object is at RAM `1180`. Scenes: 1-3 story, 4 title, 9 setup, 0A home, 26 settings. The clock is at RAM `130B`-`130D`.
* The story is skipped by requesting scene 4, as the story does itself. RAM `0003` counts the time since the last button, and the toy
  switches off when it reaches `1900` (50 s); keeping it at zero keeps the toy awake.
* A dump holds the save of the toy it came from, so the port asks whether to use it or to start a new game.
* "Start over" once froze the story for up to 30 seconds. The sound unit's time base was not reset, so it stayed silent until the new game
  caught up with the old one, and the story waits for its music.

## Controls

* The Circle Pad first gave eight stirs per turn. The straw now has a left, middle and right like the toy's, with a speed limit.
* The toy has one Select button that steps forward. `source/core/pad.c` finds the cursor and lets the original program make each move;
  `tools/navtest.c` tries every direction from every position and compares the result with the toy's own Select.
* Pages only turn forward as well. To go back, the port tells the game it is one page before the target, but only on the tick that decides
  the move: the real page is put back while it slides out, and both slides are mirrored. Before that, the wrong page flashed by.
* The drink list (`02d872`) can only roll forward, but draws from its counter on every tick. To roll back, the port names the new
  drinks and counts down.

## English and the 3DS screens

* Every word in the game is a picture. A recorder in the harness listed each sprite drawn during long automatic play, which gave the
  address of each word. See [ENGLISH](ENGLISH.md).
* The top screen's background is the drink of the home screen, 26% darker. On that screen it follows the scroll registers of
  background 0, so the waves meet; elsewhere it drifts and answers the straw. It must copy the scroll without smoothing: stirred fast, the drink moves
  about 10 pixels per tick, and a smoothed copy fell half a wave behind and jumped.
* Lettering on the bottom screen is dark on light, 6:1 contrast or better. White on pastel was only about 2:1.
* The date and time stand in the top corners whenever the home screen's big clock is not shown. Back switches
  that one off and on: word `216` of the home screen's data.

* The pause menu uses the three sounds of the game's own menus (move, OK, Back). They are decoded from the dump when the app starts, so none
  is in this repository.
* The guide shows the game's own sprites, also decoded from the dump at the start (`source/core/art.c`). Their addresses and palettes were read
  from the sprite table of the running game, which also showed that the extraction tool had the castle's icons in the wrong order.

* Smoothing: plain blurring looked soft and one pass of edge smoothing still showed steps, so it is done twice and averaged down. The first,
  slow version set the look; the fast one is compared with its pictures (mean difference about 2 of 255). Most time is saved by redoing only
  the parts that changed and by leaving a corner as soon as it cannot be a stair step.

## Rare characters

The code that picks the visitor is at `0163a1`, its tables at `3eed0`, `3ef45` and `3ef69`. Every rule was read there and then confirmed by
running the game. An earlier test had missed the March visitor and the ones that need a rank. The list is in [SECRETS](SECRETS.md).

## Smoothing on an Old 3DS

The full filter took 55 ms per picture on one core in busy scenes. The light one smooths once instead of twice and takes 12 to 17 ms. It is
chosen by itself on an Old 3DS.

## HOME Menu version

A `.cia` only gets the system services it asks for. Without `ir:rst` the start of the input library failed on a New 3DS, silently, and
neither touch nor buttons did anything.

The banner is a 3D scene. The menu turns it by itself, about once in 8 seconds, so the pearls only hop in place on a ring
(`tools/ui/banner3d.py`). All cards face the viewer and are unlit, like the banners bannertool makes.

The first version froze a real New 3DS. Its meshes did not name their bones; the 3dsDL project had the same crash for the same reason. It also had
six moving bones and eight materials, where 3ds-d2 found that five moving bones, or 15 materials, freeze the menu. The generator now keeps to
the limits listed at its top and stops when a file breaks one. The rebuilt banner works on the same console.
