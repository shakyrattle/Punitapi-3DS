# Performance

**Nothing has been measured on a real 3DS.** The timings below come from Azahar 2127.1.1. It reports a New 3DS but does not
emulate its faster clock, so they approximate an Old 3DS. An emulator does not model caches and memory
precisely: a real console may be slower.

The toy runs 32 game ticks per second, so each tick must finish in 31.25 ms.

| Scene | Average per tick | Worst tick |
|---|---|---|
| Blender, waiting | 13.6 ms | 14.3 ms |
| Ingredient choice | 11.9 ms | 12.2 ms |
| Home screen, characters stacked | 19.5 ms | 20.2 ms |
| Home screen, characters tumbling after stirring | 22-23 ms | 24 ms |
| Switching on | 37.5 ms | 206 ms, once |

Drawing both 3DS screens comes on top: about 0.7 ms per picture while playing and 1 ms in the menus.

Replaying 3327 recorded ticks took 15.6 ms on average. 62 ticks were over budget, 57 of them in the first 128 ticks. Picture, sound and
memory matched the desktop harness exactly (hash `de33e9076f3ff289`).

What made the difference, starting from 41 ms in busy scenes and 163 ms while switching on:

* A CPU loop that keeps registers and flags in local variables and decodes common instructions in one step.
* Skipping the firmware's waiting and polling loops.
* Sprite rows prepared once per picture; rotated sprites visit only the pixels that can touch them.
* No waiting for the display while behind. Waiting rounded a 28 ms tick up to 33 ms and slowed the game.

`make test` checks that the fast CPU loop and the skipping give exactly the reference result.

To measure on hardware, press L+R+SELECT while playing and let it run for a minute. Averages and maxima are added to
`SD:/3ds/punitapi/perf.txt` every second. `make PERF=1` starts with the display on.
`make SELFTEST=1` builds the replay test: it reads `replay.bin`, recorded with the desktop harness option `-rec`, and writes `selftest.txt`.
Run `make clean` before and after such a build.
