# Cheap tests asked before AI_plotValid

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `8abd9d6`, `816ab50` |

## What it does
`CvUnitAI::AI_plotValid()` says whether a unit could ever stand on a plot. For a land unit it
compares two areas. For a ship and a land plot it calls `CvPlot::isFriendlyCity()`, which
looks at every unit on the plot for an enemy: about 240 ns where the plot is a city with a
garrison. The unit AI asks it inside loops over all of the player's units, about each
unit's plot, and inside passes over every plot of the map. Every test in those loops only
reads the game, so the cheap ones are now asked first:
- `AI_plotValid()`, ship on land: whether the plot has a city or fort for the team and is
  on the coast, before `isFriendlyCity()`;
- `AI_shadow`: group head, not cargo, unit AI type, moves and cargo first;
- `AI_group`: `AI_allowGroup()` first;
- `AI_load`: the transport's unit AI type first;
- `AI_protect`, `AI_guardBonus`: whether the plot is the player's own first.

`AI_plotValid()` also lost its profile scope. It is called 404 million times over turns
401-500 of the huge seeded game, and the scope's own cost was nearly all of the 7.6 s the
profile showed for it.

## What differs from stock
Nothing in the game state: the same tests give the same answers in another order.

## Measured
Profile builds, the five functions above with what they call, same state hash on every turn:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 23 ms | 25 ms | 0.0% |
| huge, 250 turns | 468 ms | 311 ms | 0.5% |
| huge, turns 401-500 from the turn-400 save | 8,853 ms | 5,290 ms | 4.5% |

"Before" is the build without the profile scope in `AI_plotValid()`, so the scope's cost is
in neither column. Over turns 401-500 `AI_shadow` falls from 2,337 to 895 ms, `AI_group`
from 3,163 to 2,334 ms and `AI_protect` from 1,359 to 574 ms. Release builds over turns
401-500, run in turn: 77.9 and 75.2 s against 83.1 and 81.7 s. A `--tier 1` DLL gives the
stock DLL's hashes on every turn of the standard and huge games.

## Not checked
A game with a human, and multiplayer. `AI_carrierSeaTransport` (1.3 s over 1,175 calls late:
a pass over the map with a loop over air range inside), `AI_anyAttack` and `AI_pillageRange`
were left as they are.
