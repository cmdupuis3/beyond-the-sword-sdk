# Cheap tests first in the value of a building

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | not committed yet |

## What it does
`CvCityAI::AI_buildingValueThreshold()` asked, for every unit combat type, whether the city
can train a unit of it, which goes through every unit class, and only then what experience
the building gives such units. Few buildings give any. The experience is now asked first. At
its end it asked `canConstruct()`, whose answer is used only in a city of fewer than six
citizens. The population is now tested first, and the answer is the one
`AI_canConstructKept()` keeps while a city chooses its production.

## What differs from stock
Nothing in the game state.

## Measured
Profile builds with and without this change and four others made with it, same state hash on
every turn. Times include what the functions call; two runs each, one of the standard game:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 30 ms | 15 ms | 0.4% |
| huge, 250 turns | 294 ms | 108 ms | 0.8% |
| huge, turns 401-500 from the turn-400 save | 665 ms | 205 ms | 0.9% |

The rows are `AI_buildingValueThreshold()`. Over turns 401-500 `canTrain()` is called 4.7
million times against 7.5 million. With `BUILDING_VERIFY=1` no kept answer was stale in the
three games. A `--tier 1` DLL gives the stock DLL's hashes on every turn of the standard and
huge games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
