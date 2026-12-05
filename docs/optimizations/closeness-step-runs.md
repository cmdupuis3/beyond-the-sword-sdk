# City closeness: step distances kept by run of requests

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none; `STEP_DISTANCE_VERIFY=1` (profile builds) asks the exe every time |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `d179459` |

## What it does
`CvCityAI::AI_cachePlayerCloseness()` asks `CvMap::calculatePathDistance()` for the steps
from a city to every city in range, about twice a turn for each city, and each request is a
search by the exe's step finder. The exe keeps its search while the start stays the same and
answers from what it has reached, so an answer is not always the fewest steps: it follows
from the requests made from that start before it. `CvMap` now keeps those runs of requests,
up to four for each start plot: the destinations in order and the answers. A run that goes
the way of a kept one is answered without the exe. When it leaves the kept run, the exe's
step finder is reset and given the run's requests so far, and it answers from there. Kept
runs are dropped when a plot changes area or changes between passable and impassable.
`CvUnitAI::AI_solveBlockageProblem()` reads the step finder's path, so the step finder is
brought up to the stock game's the same way before that search (`CvMap::generateStepPath()`).

## What differs from stock
Nothing in the game state: every request gets the answer the exe gives in the stock game.

## Measured
Time in `AI_cachePlayerCloseness()`, profile builds, the exe asked every time against the
kept runs:

| | before | after | share of turn time | requests answered without the exe |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 48 ms | 9 ms | 1.0% | 12,932 of 13,408 |
| huge, 250 turns | 692 ms | 111 ms | 1.3% | 196,540 of 202,988 |
| huge, turns 401-500 from the turn-400 save | 1,297 ms | 199 ms | 1.4% | 327,949 of 350,132 |

With `STEP_DISTANCE_VERIFY=1` every answer a kept run would have given was the exe's
(the three counts above), and all 8 paths read came out the same from a reset step finder.
A profile DLL with every tier 2 off switch set gives the stock DLL's hashes on every turn of
the standard and huge games, and turns 401-500 are the same game with and without the kept
runs.

## Not checked
A game with a human, multiplayer, and a `--tier 1` build. A plot that changes area or
passability in the middle of a run: the stock step finder goes on with its old search, and
here the exe is given the run again over the changed plots. No release-build time was taken.
