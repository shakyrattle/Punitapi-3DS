# Punitapi-chan for Nintendo 3DS

Play Bandai's bubble tea toy *Mazemaze Mix! Puni Tapi-chan* (まぜまぜミックス！ぷにタピちゃん) on a Nintendo 3DS, in English or Japanese.

This is the original game, not a remake: the toy's own program runs on a small runtime written for its chip.
The 3DS version adds an English translation, D-pad and touch controls, the console's clock, a pause menu and a guide.

> **You need your own 8 MB dump of the toy's flash chip.** This repository contains no dump and cannot provide one.
> The project is unofficial and not affiliated with Bandai.

<div align="center">
<img src="docs/screenshots/castle.png" alt="The castle menu on the top screen, the toy's cup, straw and buttons on the touch screen" width="32%">
<img src="docs/screenshots/order.png" alt="Choosing the drink, the ice and the sugar" width="32%">
<img src="docs/screenshots/stir.png" alt="Stirring the drink with the straw" width="32%">
<img src="docs/screenshots/straw.png" alt="Sucking a pearl up the straw" width="32%">
<img src="docs/screenshots/guide.png" alt="The How to play guide on the touch screen" width="32%">
<img src="docs/screenshots/pause.png" alt="The pause menu on the touch screen" width="32%">
</div>

## Install

You need a 3DS with custom firmware for the HOME Menu version, or any 3DS that can run homebrew for the Homebrew Launcher version. Both use
the same folder and the same saves.

### From the 3DS

<img src="docs/install-qr.png" alt="QR code that installs the latest version of Punitapi 3DS" width="235" align="right">

Scan this code with [3dsDL](https://github.com/ankushKun/3dsDL) to install the app without a computer:

1. Connect the 3DS to Wi-Fi and open 3dsDL.
2. Choose **Scan QR Code** and point the camera at this code.
3. Press **Download**, then choose to install it.

FBI works too: **Remote Install**, then **Scan QR Code**.

It always installs the [latest release](https://github.com/shakyrattle/Punitapi-3DS/releases/latest), as an app on the HOME Menu.
Your dump is not part of it: copy that yourself, see [below](#then).

<br clear="right">

### From a computer

Download one of the two versions from the [latest release](https://github.com/shakyrattle/Punitapi-3DS/releases/latest), or [build](#build) it:

* **HOME Menu:** put `punitapi.cia` anywhere on the SD card and install it with a title manager such as FBI.
* **Homebrew Launcher:** copy `punitapi.3dsx` to `SD:/3ds/punitapi/`.

### Then

1. Copy your dump to `SD:/3ds/punitapi/`, under any name. It is only ever read, never changed.
2. For sound, the console needs `SD:/3ds/dspfirm.cdc`, which the DSP1 homebrew creates. Without it the game is silent.
3. Start Punitapi 3DS.

On the first start, choose a **new game** or **the game in your dump**, which is the progress of the toy it came from.

## Controls

| Button | Action |
|---|---|
| A / B | OK / Back |
| D-pad, Circle Pad | move in menus; left and right swing the straw |
| L / R | swing the straw |
| X or Y | push the straw |
| START | pause menu: guide, settings, save data, save and exit |
| SELECT | picture size |

The touch screen shows the toy: tap its buttons, drag the straw to swing it, tap the straw to push it. **?** opens the guide.
Details are in [docs/INPUT.md](docs/INPUT.md).

## 3DS mode and real toy mode

3DS mode is the default. Both are in the pause menu, under Settings.

| | 3DS | Real toy |
|---|---|---|
| Language | English or Japanese | Japanese |
| Date and time | the console's | set by hand |
| First start | story (any button skips it), then your birthday | story, date, time, birthday |
| Falls asleep | never | after 50 seconds, or by holding A |
| Toy settings | birthday, reset | also volume, brightness, date, time |

## Saves

Everything is kept in `SD:/3ds/punitapi/`:

* `save.bin` is the toy's save, `suspend.bin` the exact moment you left. Delete `suspend.bin` to restart the toy with its save kept.
* `backup.bin` is your own copy, made with **Save data**, **Back up now** in the pause menu. The one before it is kept as `backup_old.bin`.
  A copy on a computer also protects you from a broken SD card.
* **Start over** and **Restore the backup** set the current game aside as `save_oldN.bin` and `suspend_oldN.bin`. Rename them back to return to it.

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with its `3ds-dev` packages, then:

    make                              # punitapi.3dsx, without game data
    make send                         # build, then send it to a 3DS over Wi-Fi
    make send IP=192.168.1.20         # the same, if the console is not found
    make cia MAKEROM=/path/makerom BANNERTOOL=/path/bannertool   # punitapi.cia, for the HOME Menu
    make ROM=/path/dump.ic2           # personal build with your dump inside: do not share it

For `make send`, open the Homebrew Launcher on the console and press Y first.

For development:

    make test ROM=/path/dump.ic2      # desktop checks
    make english ROM=/path/dump.ic2   # rebuild the translation (macOS)
    make art                          # redraw the bottom screen's pictures (macOS)
    swift tools/make_qr.swift docs/install-qr.png       # redraw the QR code (macOS)
    python3 -I tools/extract.py /path/dump.ic2 assets   # graphics and sound as PNG and WAV

## Status

The game is complete and was played for a long time on a New 3DS without problems. The Old 3DS has not been tried. The HOME Menu
version works there too. The backups have only been tested in an emulator so far.
What was checked, and where, is in [docs/TESTING.md](docs/TESTING.md).

## Documentation

| | |
|---|---|
| [INPUT](docs/INPUT.md) | controls, and how directions work on a toy with one Select button |
| [ENGLISH](docs/ENGLISH.md) | how the translation is made |
| [HARDWARE](docs/HARDWARE.md) | the toy's chip and what was learned about it |
| [FORMATS](docs/FORMATS.md) | graphics, sound and save formats in the dump |
| [PERFORMANCE](docs/PERFORMANCE.md) | speed, measured in an emulator |
| [TESTING](docs/TESTING.md) | what has been tested |
| [SECRETS](docs/SECRETS.md) | when every rare character appears (spoilers) |
| [DEVLOG](docs/DEVLOG.md) | how the port came about |

The code is in `source/core` (the chip, portable C) and `source/platform` (the 3DS side).

## Licence

The code is GPL-2.0-or-later, see [COPYING](COPYING). The Cherry Bomb One font is under the
[SIL Open Font License](data/font/OFL-CherryBombOne.txt). Sources and thanks are in [docs/CREDITS.md](docs/CREDITS.md).

Puni Tapi-chan, its artwork, sound and program belong to Bandai and their other owners. That includes the characters on the app icon and
the HOME Menu banner.

## Transparency

AI was used for part of this project's development: Claude, Anthropic's AI model, helped write the code base. The ideas, the direction and the testing on real hardware come from the Shaky Rattle Team.
