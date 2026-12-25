# Pillage, carrier, escort and pickup targets valued before their path

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PATH_TARGETS_STOCK=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | not committed yet |

## What it does
`AI_pillage`, `AI_carrierSeaTransport`, `AI_shadow` and `AI_pickup` looked for a path to every
target and then divided what the target is worth by the turns of the path. They now value every
target first, with the fewest turns its distance allows, look for paths from the most
promising down, and stop once no target left could beat the best
(`CvUnitAI::AI_bestTargetInReach()`). It is what [`AI_pillageRange` and three
others](path-value-bounds.md) already did.

## What differs from stock
From the same paths the same target is chosen, the first in stock's order of two worth the
same. Fewer searches change what the K-Mod pathfinder carries over, so a later path of equal
cost can differ.

## Measured
Profile builds, time a call with what it calls, turns 401-500 from the huge game's turn-400
save. The games differ from turn 405:

| | before | after | at the old number of calls |
| --- | ---: | ---: | ---: |
| `AI_carrierSeaTransport` | 886 µs | 644 µs | 259 ms |
| `AI_pillage` | 73 µs | 28 µs | 213 ms |
| `AI_shadow` | 23 µs | 15 µs | 133 ms |
| `AI_pickup` | 23 µs | 20 µs | 20 ms |

Together 1.1% of those turns. On the huge game (250 turns) `AI_pillage` falls from 168 to
50 µs, 73 ms or 0.3% in all, and the standard game stays the same. No shorter whole game was
seen, see [retreats](retreat-nearest-city-first.md). With `PATH_BOUNDS_VERIFY=1` the target
was the one a path to every target gives in all 36,458 searches of the three games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
