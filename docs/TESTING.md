# Testing

`make test ROM=dump.ic2` runs 33 checks on the desktop. The emulator is Azahar 2127.1.1. The console is a New 3DS.

**New 3DS:** the version before 1.0 was played for a long time by its owner, without any issue; it looked and worked the same as the toy.
That is a general report. It did not go through the rows below one by one, and nothing was measured. **No Old 3DS has been tried.**

| Area | Desktop | Emulator | New 3DS |
|---|---|---|---|
| First start, home screen, castle menu, stirring | works | works | works |
| New game, start over, birthday prompt, short settings | works | works | works |
| Café, straw, results, collection | works | only as a recorded replay, identical to the desktop | not reported |
| Sleep, waking up, clock after a pause (real toy mode) | works | works | not reported |
| Save and exit, resume, missing dump message | | works | not reported |
| Directions in menus and games | each still menu compared with the toy's own Select | shop only | not reported |
| Straw on Circle Pad, L and R | works, speed limit measured | not confirmed | worked before the speed limit was added |
| Touch: toy buttons, straw, menus | | works | not reported |
| English | every scene toured; the game runs identically in both languages | works | not reported |
| Pause menu, settings, guide, drink background, menu sounds | | works | not reported |
| Date and time in the corners | right scenes, right dates | works in 3DS mode | not tested |
| Sound | output generated | same samples as the desktop, no gaps | heard, not compared with a toy |
| Smooth setting | piecewise result equals a full redo | works, kept after a restart | in use during the long test |
| Light smoothing for an Old 3DS | piecewise result equals a full redo | works, timed | does not apply |
| Backup: make, restore, after a new game, on a first start, with a damaged file | | works | not tested |
| HOME Menu version (`.cia`): install, start, touch, saves | | works | works, in a short test by its owner |
| HOME Menu icon, animated banner and its sound | the banner's file is read back and drawn by a separate program | cannot be shown | works; an earlier version of the banner froze the menu |
| Rare characters | every rule in [SECRETS](SECRETS.md) | | not reported |
| Speed | | full speed before smoothing was added, see [PERFORMANCE](PERFORMANCE.md) | good, not measured |

What is inferred about the hardware is listed in [HARDWARE](HARDWARE.md).
