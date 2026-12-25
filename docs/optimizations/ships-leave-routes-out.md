# Ships leave routes out of the path guess

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PATH_SHIPS_COUNT_ROUTES=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `d8a7789` |

## What it does
The pathfinder guesses what is left of a path from the least a step can cost
([path searches head for the destination](path-heuristic-weight.md)). Routes on the map
lower that for every unit, to 2 points a step or less once there are railroads, so late in
a game the guess hardly steered any search. But a ship pays a route's price only between
two water plots that both have one, and the stock rules never put a route on water: a ship
pays a whole move for a step, or half with a double move. Ships now leave the routes out
(`CvUnit::isRouteMovePossible()`), and their guess stays at 30 or 60. The bound on how far
a ship can move in a turn (`CvUnitAI::AI_maxStepsPerTurn()`) leaves them out as well.

If a script or a mod puts a route on a water plot, routes count for ships again from then
on (`CvMap::isWaterRouteSeen()`). A ship type that can move on all terrain always counts them.

## What differs from stock
A path costs what it did. The plots are looked at in another order, so one of two paths of
equal cost can be chosen differently. The standard seeded game stays the same, the huge one
differs from turn 229 and the turn-400 save from turn 435.

## Measured
Sea path searches, profile builds, off switch against the change:

| | time before | after | nodes before | after |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 33 ms | 31 ms | 40,032 | 34,136 |
| huge, 250 turns | 282 ms | 204 ms | 479,175 | 262,531 |
| huge, turns 401-500 from the turn-400 save | 5.2 s | 2.6 s | 12.9 million | 5.7 million |

The last row is 5% of that game's 51.6 s. The whole game took 0.7 s less, but it is another
game from turn 435 on. With the off switch the huge game and the save are the ones from
before, and without it two runs of each gave the same hashes. The `--tier 1` DLL gives the
stock hashes on all 151 standard and 251 huge turns.

With `PATH_VERIFY=1` over turns 401-490 (railroads on the map), 663,703 of 663,739 requests
without a turn limit got the turns and cost of the exe's pathfinder, or no path from either.
None of the 36 others is a ship's: 3 are gunships', as with the off switch, and 33 are two
land stacks on turn 468 that got no path from a search tree kept from an earlier request,
where a new search finds one. That fault was not this change's: a stack had changed its team's
war plan in between, and the tree is now dropped when that happens (`CvTeamAI::AI_setWarPlan()`).

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile, which play the
recorded reference games. A route on water, a game with a human, and multiplayer.
