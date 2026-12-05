# Enemy-unit questions and range searches answered from the map's index

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `ENEMY_SCAN_ALWAYS=1`, `RANGE_SCAN_STOCK=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `ba51d8c` |

## What it does
The map's team index (see [danger scans](danger-scans.md)) now also has, for each plot, the
teams of every unit on it. Four things use it or the same idea:
- `CvPlot::isVisibleEnemyUnit()`, `isVisibleEnemyDefender()` and
  `getNumVisibleEnemyDefenders()` went through the plot's units on every call. A unit is an
  enemy only if its team is at war with the asker's (any other team, for an asker that is
  always hostile), so a plot with no unit of such a team is answered without a look at the
  units.
- `AI_attackBestFirst` (behind `AI_anyAttack` and `AI_cityAttack`) looked at every plot
  in range, 411 a call late in a game. It is given only the plots with a city or with a unit
  that could be an enemy, in the same order (`CvMap::getRangePlots()`).
- `AI_pillageRange` looked at 1,314 plots a call. It is given only the plots owned by a
  team the unit is at war with or plans war on.
- `AI_carrierSeaTransport` counted the cities and improvements in air range of every
  carrier plot one plot at a time. It now counts them from sums kept along each row.

## What differs from stock
Nothing in the game state: the same targets in the same order.

## Measured
Release builds, turns 401-500 of the huge game from the turn-400 save, off switches against
the change, run in turn: 74.4 and 74.0 s against 70.4 and 70.9 s (4.8%). Profile builds, the
three searches' own time there: 2,995 ms before, 1,325 ms after; the index settles 126.8 of
128.6 million enemy-unit questions. All unit decisions, profile builds, off switches (with
their checking) against the change: standard 960 ms against 931 ms (0.7% of the turn time),
huge 7,640 ms against 7,383 ms (0.9%).

With the off switches a profile build checks each new answer against the stock one: no
enemy unit where the index said none, all 0.9 (standard), 8.4 (huge) and 126.8 million
(turns 401-500) times; every target was among the plots given; all 674,050 carrier counts
were the same. A `--tier 1` DLL gives the stock DLL's hashes on every turn of the standard
and huge games.

## Not checked
A game with a human, and multiplayer. The off-switch figures for the standard and huge
games include the time of the checking itself, so the saving there is somewhat less.
