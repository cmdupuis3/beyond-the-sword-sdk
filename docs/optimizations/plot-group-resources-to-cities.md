# Plot group resources passed to the owner's cities

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `PLOT_GROUP_BONUS_WALK=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `c382081` |

## What it does
When a resource joins or leaves a plot group, `CvPlotGroup::changeNumBonuses()` passes the
change to the owner's cities in the group. It found them by going through every plot of
the group, which late in a game is a trade network of thousands of plots (roads, rivers,
coast and ocean) holding a dozen or two cities. It now goes through the owner's list of
cities and takes those whose plot is in the group and still has the city on it.

## What differs from stock
Nothing in the game state. The cities get the change in the order of the owner's city list,
not of the group's plots; a city's part only adds to its own and its owner's counts. A plot
is in a group's list exactly when its group is that one wherever this is asked.

## Measured
Profile builds, same state hash on every turn with and without the off switch:

| | `updatePlotGroupBonus()`, before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 13 ms | 9 ms | 0.1% |
| huge, 250 turns | 606 ms | 483 ms | 0.4% |
| huge, turns 401-500 from the turn-400 save | 4,652 ms | 1,955 ms | 2.9% |

With `PLOT_GROUP_BONUS_VERIFY=1` (profile builds) the plots, gone through as well, gave the
same cities in all 100,522 changes of turns 401-500. A `--tier 1` DLL gives the stock DLL's
hashes on every turn of the standard and huge games.

## Not checked
A game with a human, and multiplayer. Release builds over turns 401-500 took 84.6 s against
85.8 s (two runs each), within the spread of whole-game times.
