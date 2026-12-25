# Enemy unit weights from the plots with units

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | const |
| Value | low |
| Commits | not committed yet |

## What it does
`CvPlayerAI::AI_doEnemyUnitData()` weighs the units a player can see, once a player turn, and
looked at every plot of the map to find them. It now looks only at the plots that have a
unit, which `CvMap::getPlotsWithUnits()` finds from the map's index of units. That list is in
another order, but the function only adds up.

## What differs from stock
Nothing in the game state.

## Measured
Profile builds with and without this change and four others made with it, same state hash on
every turn. Times include what the functions call; two runs each, one of the standard game:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 31 ms | 10 ms | 0.5% |
| huge, 250 turns | 228 ms | 67 ms | 0.7% |
| huge, turns 401-500 from the turn-400 save | 235 ms | 81 ms | 0.3% |

A `--tier 1` DLL gives the stock DLL's hashes on every turn of the standard and huge games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
