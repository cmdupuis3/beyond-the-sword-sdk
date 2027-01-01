# Warmed ground and changed trees redrawn off the AI's turns

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `REDRAWS_AT_ONCE=1` (`STOCK_SYMBOL_UPDATES=1` too) |
| Scales with map size | flat |
| Scales with game era | late |
| Value | medium |
| Commits | `61fa191` |

## What it does
The exe takes 10 ms on a huge map to redraw a plot global warming turned to desert, 0.6 ms for
a plot whose forest or jungle was cut down or grew, and more at the end of the turn to bring
the minimap up to date. During `CvGame::update()` such plots now go on two lists
(`CvMap::redrawWaiting()`), which are also looked at before every frame, when the exe asks
about layouts and the camera is already where the frame will show it.

- **Trees** wait until the camera is within 25 plots, more than is seen at any zoom short of
  the globe view, or for 10 turns. Redrawn before a frame, they are right in that frame.
- **Ground** redrawn before a frame is right only in the next one, so it does not wait for the
  camera. Plots near it or in sight are redrawn as `update()` returns, the others over the next
  frames, at least one a frame.

## What differs from stock
Nothing in the game state. The minimap shows warmed ground a turn later and far trees up to
about 10 turns later. A click within the first frames of a turn could show old ground for one
frame; it was not seen.

## Measured
Profile builds, all players AI, the same game with the off switch and without:

| | off switch | default |
| --- | ---: | ---: |
| turns 401-500 from the turn-400 save: warming step | 3,033 ms | 98 ms |
| the same: exe's own turn work | 2,457 ms | 1,507 ms |
| the same: redrawn as `update()` returns | | 1,043 ms |
| the same: redrawn before frames | | 1,461 ms |
| huge, 250 turns: exe's own turn work | 1,651 ms | 363 ms |

The wait falls by 2.8 s, 5% of the late turns; whole games vary by more than that. With a human
the exe's turn work falls less, as ground is redrawn every turn: 292 to 261 ms over 10 turns.

Looked at frame by frame in games with a human player driven by a script: after a minimap click
or a camera jump to a plot that had just changed, the first frame was right every time. With the
look before each frame left out, a quarter of the view changed one frame late.

Tier 3, with [work ahead in the background](work-ahead-in-the-background.md): in such a game all 23
plots of trees redrawn before a frame were redrawn while the workers ran, and after 27 instant
camera jumps nothing changed late. In 11 more moves the picture went on changing, as when the
camera glides, so they show nothing either way.

## Not checked
The pinned compiler, multiplayer, the globe view, the widest zoom, a flying camera.
