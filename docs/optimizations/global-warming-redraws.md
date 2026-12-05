# Global warming: redraws once a turn, and switches

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none; `GLOBAL_WARMING_REDRAW_MARK=1` and the compile switch `NO_GLOBAL_WARMING` are opt-in |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | medium |
| Commits | `be7d68b` |

## What it does
When global warming turns a plot to desert, the exe redraws the plot's terrain
(`RebuildPlot`), which takes it about 11 ms a plot on a huge map. In a game where nuclear
weapons have gone off there are several such plots a turn. `CvGame::doGlobalWarming()` now
changes all the turn's plots first and has each redrawn once afterwards. Two things are
opt-in:
- `GLOBAL_WARMING_REDRAW_MARK=1` (a global define): the plots are not redrawn; their textures
  are marked as changed (`MarkPlotTextureAsDirty`).
- `NO_GLOBAL_WARMING` (a compile switch, `tools/build_dll.py --macro NO_GLOBAL_WARMING`): the
  game has no global warming, and draws no random numbers for it.

## What differs from stock
By default nothing in the game state; the redraw comes a moment later in the same step. With
`GLOBAL_WARMING_REDRAW_MARK` the game state is also the same, but what the exe shows for a
plot that changed is not known. A DLL built with `NO_GLOBAL_WARMING` plays another game.

## Measured
Huge map, turns 401-500 from the turn-400 save (about 45 nuclear weapons had gone off; 254
plots turned to desert), profile builds, same state hash on every turn:

| | global warming step | share of turn time |
| --- | ---: | ---: |
| stock: each plot redrawn at once | 2,976 ms | |
| redrawn once a turn (the default) | 2,925 ms | 0.1% |
| textures marked (`GLOBAL_WARMING_REDRAW_MARK=1`) | 188 ms | 3.3% |

Redrawing once a turn saves nothing in itself: the exe took as long for the first plot of a
turn (10.7 ms) as for the later ones (10.9 ms). One `RebuildAllPlots()` for the turn was
tried and took about 500 ms a call. The value is that of the opt-in define. In the standard
game and the first 250 turns of the huge one the step takes 2 ms and 10 ms in all. A
`--tier 1` DLL gives the stock DLL's hashes on every turn of those two games.

## Not checked
What a plot looks like after `GLOBAL_WARMING_REDRAW_MARK`: no game was looked at. A DLL
built with `NO_GLOBAL_WARMING` played the standard game as the default DLL does (nothing
warms in it) and the turn-400 save as another game from the first turn; nothing else was
tried with it. A warming terrain that is water is redrawn the stock way. A game with a
human, and multiplayer.
