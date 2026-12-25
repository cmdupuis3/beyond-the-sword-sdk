# City values kept while workers' needs are worked out

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | flat |
| Scales with game era | early |
| Value | medium |
| Commits | not committed yet |

## What it does
`CvCityAI::AI_updateBestBuild()` and `AI_updateWorkersNeededHere()` value the city's plots one
after the other with `AI_yieldValue()`, as `AI_assignWorkingPlots()` does, but the city-wide
values it needs (food surplus, health, happiness, good plots and specialists left) were
worked out again for every plot. They now keep them in the
[cache of the citizen assignment](citizen-assignment-values.md), until a worked plot or a
specialist count changes (`CvCityAI::AssignCacheScope`).

## What differs from stock
Nothing in the game state.

## Measured
Profile builds with and without this change and four others made with it, same state hash on
every turn. Times include what the functions call; two runs each, one of the standard game:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 244 ms | 184 ms | 1.5% |
| huge, 250 turns | 1,571 ms | 1,153 ms | 1.7% |
| huge, turns 401-500 from the turn-400 save | 834 ms | 712 ms | 0.2% |

The rows are the two functions together. Part of the saving in `AI_updateWorkersNeededHere()`
is that of [plots valued once](plot-value-without-upgrade.md). With `ASSIGN_VERIFY=1` no kept
value was stale in the three games (3.7 million kept over turns 401-500, the citizen
assignment included). A `--tier 1` DLL gives the stock DLL's hashes on every turn of the
standard and huge games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
