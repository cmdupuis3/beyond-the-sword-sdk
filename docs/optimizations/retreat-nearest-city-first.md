# Retreats look for the nearest city first

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PATH_RETREAT_STOCK=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | not committed yet |

## What it does
`CvUnitAI::AI_retreatToCity()` sends a unit to the city the fewest turns away. It looked for
a path to every city of the player, however far, in up to four passes.

- The cities are tried from the nearest on, and a path is looked for only within the turns
  that would beat the best city so far (`AI_retreatNearest()`). Once no city left is near
  enough the search ends.
- For a unit that cannot fight, the first pass takes only cities in less danger than the
  unit. That is now asked before the path is looked for.
- Passes that can only repeat the one before are left out: all after the first for a group
  that can fight, since the danger they ignore on the way stops only groups that cannot, and
  the second if the first refused no city for its danger.

## What differs from stock
From the same paths the same city is chosen. A search with a turn limit can find a dearer
path that takes fewer turns, and fewer searches change what the K-Mod pathfinder carries
over, so a later path of equal cost can differ.

## Measured
Profile builds, time a call with what it calls. The games differ from turn 171 (huge, with
[targets valued first](path-targets-valued-first.md)) and 419 (late):

| | before | after | at the old number of calls |
| --- | ---: | ---: | ---: |
| huge, 250 turns | 30 µs | 26 µs | 15 ms, 0.1% |
| huge, turns 401-500 from the turn-400 save | 98 µs | 54 µs | 556 ms, 1.0% |

The late game asks for 7,554 paths here and not 49,396. The standard game stays the same. No
shorter whole game was seen: the late one took 58.2 and 59.6 s against 57.2 s, with more turns
at war or preparing for one. With `PATH_BOUNDS_VERIFY=1` the city was the stock loop's in all
3,003 searches of the three games, and none of the 1,287 passes left out would have found one.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
