# Testing

`make test ROM=dump.ic2` runs 32 checks on the desktop. The emulator is Azahar 2127.1.1. The console is a New 3DS, on which earlier
builds "ran really well"; nothing was measured there. **No Old 3DS has been tried.**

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
| Smooth setting | piecewise result equals a full redo | works, kept after a restart | not tested |
| Speed | | full speed before smoothing was added, see [PERFORMANCE](PERFORMANCE.md) | good before smoothing was added, not measured |

The port has not been compared side by side with a real toy. What is inferred about the hardware is listed in [HARDWARE](HARDWARE.md).
