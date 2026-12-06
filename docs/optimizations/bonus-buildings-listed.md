# Buildings a resource matters to listed once

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | (this commit) |

## What it does
When a city gains or loses a resource, `CvCity::processBonus()` went through every
building of the game seven times to add up what the city's buildings do with that
resource: health, happiness, power (`getBonusPower()`, clean and dirty) and three yield
modifiers (`getBonusYieldRateModifier()`). A handful of buildings answer with anything for
a given resource. `CvInfoTables::bonusBuildings()` lists them per resource, once, from the
XML, and the three functions go through that list in the same order.

It matters because a city gains and loses resources in great numbers: a resource traded,
or a trade ended, takes every traded and free resource of the capital off all the owner's
connected cities and puts them back (`CvPlot::updatePlotGroupBonus()`). A resource deal
made or ended took 1.5 ms over turns 401-500 of the huge game and takes 0.18 ms.

## What differs from stock
Nothing in the game state.

## Measured
Profile builds, same state hash on every turn as the build before:

| | `updatePlotGroupBonus()`, before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 14 ms | 2 ms | 0.3% |
| huge, 250 turns | 257 ms | 22 ms | 0.9% |
| huge, turns 401-500 from the turn-400 save | 1,962 ms | 277 ms | 2.9% |

Over turns 401-500 `AI_doDiplo()`, which makes and ends most deals, goes from 1,944 ms to
828 ms. With `INFO_TABLE_VERIFY=1` (profile builds) each sum was also made the stock way:
all 51 k (standard), 776 k (huge) and 5.1 M (turns 401-500) were the same. A profile DLL
with the fourteen tier 2 off switches gives the stock DLL's hashes on the standard and
huge games. Release builds over turns 401-500: 61.1 and 60.5 s against 61.6 and 62.1 s for
the build before, the same day.

## Not checked
A game with a human, multiplayer, a mod that changes building XML values in play, and a
`--tier 1` build.
