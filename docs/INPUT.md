# Input mapping

Code: `source/platform/input.c` reads the console, `source/core/pad.c` decides what it does in the game.

## The toy

Three buttons in a row under its screen, left to right: a heart (Select), a round one (OK), a heart (Back). The straw in the
lid swings left and right and can be pushed down. All are lines on port B, found by driving the program and watching it.

| Toy | Line | 3DS mode | Original toy mode |
|---|---|---|---|
| OK / Power | PB3 `0x08` | A | A |
| Back | PB6 `0x40` | B | B |
| Select | PB5 `0x20` | directions, see below | D-pad left/right |
| Straw, push | PB4 `0x10` | X, Y; D-pad down in straw scenes | X, Y, D-pad up/down |
| Straw, left / right | PB1 `0x02`, PB2 `0x04` | L or ZL / R or ZR; D-pad and Circle Pad left/right in straw scenes | L or ZL / R or ZR; Circle Pad left/right |

START, or Menu on the touch screen, opens the pause menu; ? opens the guide. Menus work by touch or with the D-pad, A and B; START
closes them. Settings: language, 3DS mode or original toy, picture size, background, speed information. All but the last are kept on the
SD card. SELECT changes the picture size at any time, L+R+SELECT shows performance figures.

## Touch screen

It draws the toy: the three buttons at the bottom in their real order, and the straw above. Drag left and right to swing it;
tap it, pull it down or hold still to push it. It also moves when another control moves it.

## Straw

* The program merges both side contacts into one signal and counts each closing as one stir. One swing to one side is
  one stir; staying on that side adds nothing.
* Between two contacts there is at least one open tick, and at most one contact per 5 ticks: about 6 swings a second. That
  cap is an estimate of a fast hand. The real toy's top speed is not known. It is `SWING_TICKS` in `pad.c`.

## Directions in 3DS mode

D-pad and Circle Pad move the cursor in menus, and repeat when held. The toy can only step forward, so the port puts the cursor one
place before the target and presses Select: the original program makes the move, with its own sound and drawing.

| Screen | Directions |
|---|---|
| Menus, shop, pantry, library | all four; moving past an edge turns the page. The first page stops at its start, the last at its end |
| Castle | left/right through all seven icons, up/down between the rows |
| Drink set-up | up/down change the row, left/right the value. The original list of drinks only rolls forward; for left, `pad.c` runs the same roll backwards |
| Birthday, date, time | up/down change the number, left/right change the field |
| Amount to buy, yes/no | any direction |
| Catching game | left/right |
| Dance | left, up (jump), right |
| Cards, cups and lids | direction of the item |

A short tap is held for two game ticks (1/16 s) so it is never missed. The toy needs Power held for 41-48 ticks to switch on; the port
does it at first start and whenever it is woken.
