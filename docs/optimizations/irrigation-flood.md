# Irrigation spread by an in-DLL flood

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
When a farm is built or lost, a city founded or a team learns to carry irrigation,
`CvPlot::updateIrrigated()` spreads irrigation over the joined plots that can carry it, or
takes it away from those that no longer reach fresh water. Stock asked the exe's path
finder for those plots, with a finder made and destroyed in every call, whether there was
anything to search or not. The same plots are now found in the DLL by a flood from the
starting plot over the plots next to each plot reached that can carry irrigation, with a
stamp per plot and a vector as the queue. What is done to the plots does not change which
can carry irrigation, so they are found first and gone through afterwards.

## What differs from stock
Nothing in the game state.

## Measured
Time in `updateIrrigated()`, profile builds, same state hash on every turn as the build
before:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 1 ms | 0 ms | 0.0% |
| huge, 250 turns | 98 ms | 6 ms | 0.4% |
| huge, turns 401-500 from the turn-400 save | 580 ms | 29 ms | 1.0% |

With `IRRIGATION_VERIFY=1` (profile builds) the exe's finder was asked as well: it reached
the same plots in all 1,037 (huge), 1,159 (huge, the stock game) and 7,366 (turns 401-500)
floods; the standard game has none. A profile DLL with the fourteen tier 2 off switches
gives the stock DLL's hashes on the standard and huge games.

## Not checked
A game with a human, multiplayer, and a `--tier 1` build. Release builds over turns
401-500 took 60.5 and 56.3 s against 57.4 and 56.9 s for the build before: no difference
can be read from them.
