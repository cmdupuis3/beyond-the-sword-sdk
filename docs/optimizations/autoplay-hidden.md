# Autoplay hidden

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `AUTOPLAY_SHOWN=1`, or `CyGame().setAutoplayShown(True)` from Python |
| Scales with map size | flat |
| Scales with game era | const |
| Value | high |
| Commits | `16f05b0` |

## What it does
A game that plays by itself has nobody to draw for: while the autoplay counter runs
(`CyGame().setAIAutoPlay()`) and in a game started with Autorun. An AI unit's move is not
played out there in any case ([AI turns not played out](ai-turns-not-played-out.md)); what
is left is the frame the exe draws each time `CvGame::update()` returns, which it did at
the end of a game turn once a second had passed. A frame costs more the more there is on
the map. While the autoplay is hidden (`CvGame::isAutoplayHidden()`) `update()` returns for
that only after four seconds (`AUTOPLAY_HIDDEN_FRAME_MS`, in milliseconds), often enough
that the exe reads the keyboard and Windows does not mark the window as not responding.

It is on unless switched off. Leaving it on is the usual choice for Rhye's and Fall of
Civilization (RFC) mods, which autoplay a scenario up to the turn their player starts on
with nothing to watch. A mod can give its player a checkbox or a key to watch instead:
`CyGame().setAutoplayShown(bool)` and `isAutoplayShown()`. The choice lasts until it is set
again or the program ends; it is not in the saved game.

## What differs from stock
Nothing in the game state. The window is redrawn every four seconds or so during autoplay,
not every second. What the DLL tells the exe about units and plots is not held back, so
each frame is of the game as it stands. It is not one of the exe's graphic options: the exe
throws away a profile written with another number of them (tried with a fourteenth option,
both ways), which would cost a player every saved option.

## Measured
Seeded games, all players AI, release builds, shown (`AUTOPLAY_SHOWN=1`) and hidden taken
in turn; the same state hashes in both, and the stock DLL's on every turn of the standard
game with the tier 2 switches off.

| | shown | hidden |
| --- | ---: | ---: |
| standard, 150 turns | 4.8, 4.4, 4.5 s | 3.8, 3.8, 3.9 s |
| huge, 250 turns | 31.8, 31.2 s | 26.8, 28.5 s |

Switched from Python the times follow: 4.6, 4.4 and 4.6 s shown by `setAutoplayShown(True)`,
3.7 s hidden by `setAutoplayShown(False)` over the define. Benchmark times from before this
change were taken shown and do not compare with later ones.

## Not checked
A mod's own autoplay with a human player waiting (the seeded games use Autorun), and the
window as seen during it. The number of frames left: the profile that counts them was not
written in these runs.
