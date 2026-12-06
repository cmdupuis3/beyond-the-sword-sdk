# Buildings a city can construct asked once per production choice

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | (this commit) |

## What it does
`AI_chooseProduction()` looks for the best building several times over, once for each kind
of building it considers (6.6 times a choice over turns 401-500 of the huge game), and
`AI_bestBuildingThreshold()` asked `CvCity::canConstruct()` about every building of the
civilization each time. The answer turns on the city, its owner and the game, and
`AI_chooseProduction()` changes none of them before it has chosen. While it runs, the
answer for each building is now kept after the first time it is asked for. Calls from
anywhere else ask as before.

## What differs from stock
Nothing in the game state. With the `canConstruct` and `cannotConstruct` Python callbacks
switched on, Python is asked once per building and choice, not once per search.

## Measured
Profile builds, same state hash on every turn as the build before:

| | `canConstruct()` calls | `AI_chooseProduction()` | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 182 k to 73 k | 115 ms to 106 ms | 0.2% |
| huge, 250 turns | 1.30 M to 0.49 M | 1,179 ms to 856 ms | 1.1% |
| huge, turns 401-500 from the turn-400 save | 2.56 M to 0.79 M | 3,779 ms to 2,376 ms | 2.2% |

With `BUILDING_VERIFY=1` (profile builds) each kept answer was asked for again: none of
109 k (standard), 818 k (huge) and 1.77 M (turns 401-500) differed. A profile DLL with the
fourteen tier 2 off switches gives the stock DLL's hashes on the standard and huge games.

## Not checked
Whole-game times against the build before (there is no off switch to run in turn), a game
with a human, multiplayer, a mod whose `canConstruct` callback answers differently within
one choice, and a `--tier 1` build.
