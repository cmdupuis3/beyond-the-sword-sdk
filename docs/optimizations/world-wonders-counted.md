# A city's world wonders counted

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | not committed yet |

## What it does
`CvCityAI::AI_neededDefenders()` asks whether the city has a world wonder that is not
obsolete, and `CvCity::hasActiveWorldWonder()` looked through every building of the game to
say so: 2.3 million times over turns 401-500 of the huge seeded game, mostly for cities
without one. A city now keeps how many kinds of world wonder it has
(`m_iWorldWonderKinds`, changed in `setNumRealBuildingTimed()`, counted again when a game is
read, not saved). With none the answer is no; otherwise the buildings are looked through
until the last of them. `AI_neededDefenders()` also asks `isCapital()` first.

## What differs from stock
Nothing in the game state.

## Measured
Profile builds with and without this change and four others made with it, same state hash on
every turn. Times include what the functions call; two runs each, one of the standard game:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 12 ms | 10 ms | 0.1% |
| huge, 250 turns | 139 ms | 115 ms | 0.1% |
| huge, turns 401-500 from the turn-400 save | 940 ms | 530 ms | 0.8% |

The rows are `AI_neededDefenders()`. A `--tier 1` DLL gives the stock DLL's hashes on every
turn of the standard and huge games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
