# Hardware and architecture notes

## What the dump is

SHA-1 `bc67d932ffc83d91dc2d64f40bbce08c1e8b9f4e`, CRC-32 `a6d73241`. The save signature `*.Tapi` and the running game
identify it as *Mazemaze Mix! Puni Tapi-chan*, which MAME lists as `bubltea` (marked not working). MAME's CRC is
`56549fa7`, so the dumps differ, perhaps only in their saves.

| Part | Details |
|---|---|
| Chip | GeneralPlus GPL951xx, 16-bit µ'nSP 2.0 CPU at 48 MHz, 10K words RAM |
| Display | 128 x 160 colour LCD |
| Storage | 8 MB SPI NOR flash, executed in place |
| Program | compiled µ'nSP machine code, no scripting layer |

## Why a runtime

There is no source and no reusable engine. Rewriting 450 KB of machine code by hand would risk changing the game, and
the 3DS cannot execute it directly. An interpreter for the chip, specialised for this title, keeps logic, timing, animation and
sound original. All state is one flat structure, and nothing is allocated while playing.

## Findings beyond MAME's driver

* Flash is linear: banks 0 and 1 of register `7810` both show the same addresses.
* ADPCM uses variable-length blocks and a 32-entry, two-tap filter table (see FORMATS.md).
* `7042` bits 6/7 enable sprite zoom and rotation. Sprite word 2 bits 15-10 are zoom, word 1 bits 15-10 the angle.
* Logic runs at 32 Hz from timebase B. The clock interrupt at `9094` keeps seconds and day of year; the interrupt skips 29 February, but it can be set by hand.
* The toy sleeps after 50 s without input and catches the clock up from the RTC counter on waking.
* Sleeping across midnight adds one day too many. Fully emulated sleep and the port's fast catch-up agree on this,
  so it appears to be the original firmware's behaviour and is left as it is.

## Inferred, not confirmed on a real toy

LCD refresh (64 Hz assumed), rotation direction, zoom values up to 1.0, how fast the real straw can be swung, overall volume.
The IMA sound mode and the extra sound memory bank are not implemented; the game was not seen using either.
