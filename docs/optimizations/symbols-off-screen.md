# Yield and route symbols off the screen made a few at a time

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `SYMBOLS_OFF_SCREEN_AT_ONCE=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `169e8db`, `61fa191` |

## What it does
[Yield and route symbols made once per draw](symbols-once-per-draw.md) keeps a plot's
symbol updates until `CvGame::update()` returns and then made them all. Making them is the
exe's work, 0.13 ms a plot for yield symbols and 0.35 ms for a route on a huge map, and
after a round of late AI turns some hundred plots wait, nearly all of them off the screen.
`CvMap::updateDeferredSymbols()` now makes at once only those near the camera
(`CvMap::isNearCamera()`, the test [layouts](layouts-off-screen.md) use). The others take
their turn, 8 plots for each call (`SYMBOL_PLOTS_PER_UPDATE` changes that), going on from
where the last call stopped. It is called every time `CvGame::update()` returns. When the
camera moves in between, the waiting plots around it are made before the next frame
(`CvMap::updateSymbolsNearCamera()`); in the globe view all are made at once, in the next call. Feature graphics are not held back.

## What differs from stock
Nothing in the game state. Yield icons and roads off the screen can show a plot as it was
for a while after a round of turns. The DLL cannot ask how far the camera is zoomed out, so
with the camera far out the same holds at the edges of the screen.

## Measured
Seeded games, all players AI, with the off switch and without, taken in turn; same state
hashes, and the stock DLL's with the fourteen tier 2 switches off (standard and huge).

| | off switch set | default |
| --- | ---: | ---: |
| profile, standard: `updateDeferredSymbols()` | 45 ms | 30 ms |
| profile, huge 250 turns | 608 ms | 175 ms |
| profile, huge turns 401-500 | 2,048 ms | 275 ms |
| release, huge 250 turns, whole game | 27.0 s | 26.3 s |
| release, huge turns 401-500, whole game | 60.3, 61.1 s | 58.5, 57.5 s |

In these games nobody plays, `CvGame::update()` returns 12 times in 100 turns and most
waiting plots are never made. With a human the same symbols are made during the human's
turn, 8 plots a call; what is saved is the wait at the end of the AI's turns.

## Looked at frame by frame
New railways on every plot of a fogged forest, then a click on the minimap there. The exe itself
takes some ten frames to lay them and thin the trees, in stock too. Made before the frame (since
2026-12-31), they begin in the frame of the jump as in stock, and not one or two frames later; the
last picture is the same.

## Not checked
A long game with a human: watch for yield icons or a road that stay out of
date on the screen, above all with the camera zoomed far out, and for a stutter while the
waiting plots are made after a long round of turns.
