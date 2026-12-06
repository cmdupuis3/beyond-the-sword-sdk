# Goody huts not looked for when the team knows of none

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
`CvUnitAI::AI_goody()` looks at every plot within reach of an exploring or attacking unit
for one the team takes to have a goody hut, long after the last hut on the map is gone.
`CvMap` now keeps, per team, how many plots the team takes to have one
(`CvPlot::isRevealedGoody()`): counted over the map the first time it is asked after the
map is made or loaded, and kept by `CvPlot::setRevealedImprovementType()` from then on.
With none, the search returns at once; none of its plots would pass, so no path is
searched for and no random number drawn.

## What differs from stock
Nothing in the game state.

## Measured
Time in `AI_goody()`, profile builds, same state hash on every turn as the build before:

| | before | after | searches skipped | share of turn time |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 13 ms | 7 ms | 1,245 of 1,298 | 0.1% |
| huge, 250 turns | 62 ms | 23 ms | 5,236 of 5,660 | 0.2% |
| huge, turns 401-500 from the turn-400 save | 385 ms | 2 ms | all 24,847 | 0.7% |

With `GOODY_VERIFY=1` (profile builds) the plots of a skipped search were looked at all the
same: none was one the team takes to have a hut, in the three games and the stock standard
and huge games. A profile DLL with the fourteen tier 2 off switches gives the stock DLL's
hashes on the standard and huge games.

## Not checked
A game with a human, multiplayer, the world builder, and a `--tier 1` build.
