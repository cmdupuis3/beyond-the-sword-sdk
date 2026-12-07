# Split plot groups rebuilt from the plots missed

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PLOT_GROUP_REBUILD_WHOLE=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low (high in The Sword of Islam) |
| Commits | not committed |

## What it does
When the flood from a trade network's first plot does not reach every plot,
`CvPlotGroup::recalculatePlots()` takes every plot out of the group and has each join a
group again. Nearly always the flood has missed a few plots of hundreds or thousands: the
land round a city that changed hands, the land of a team now at war, a few plots cut off.
`CvPlotGroup::rebuildMissedPlots()` takes out and joins again only the plots the flood
missed. The group keeps the others, and what the rebuild did to them is done apart: the
group's resources are counted again, each of the owner's cities in it loses and gets back
its resources (which marks its citizens for another look), and the plots noted for the
player are visited. A connection that leads one way only (an owned plot the team has not
revealed next to an unowned one) is joined or left as the rebuild's order of visits would;
where that cannot be told, the whole group is rebuilt as before.

## What differs from stock
The kept part keeps its ID and the order of its list; the rebuild made a new list. The
order is read only by the next flood (its first plot) and the next rebuild (its order of
visits), and matters only at a one-way connection, where a pair of plots can then be joined
in one game and apart in the other until the player's plot groups are next updated. A
`--tier 1` build rebuilds the whole group.

## Measured
The Sword of Islam, 750 CE scenario as the Mughals, profile builds, turns 0-530, one game
each (two games of one DLL differ here):

| | splits | time rebuilding | share of the DLL's turn time |
| --- | ---: | ---: | ---: |
| before | 35,770 | 24.4 s | 14.5% |
| after | 30,152 | 6.8 s | 4.9% |

92% of the splits are rebuilt from the plots missed; 61% of what is left is the cities
losing and getting their resources. Stock seeded games, default build with the off switch
and without: 12 ms to 4 ms (standard), 156 ms to 48 ms of 30 s (huge), the same game on every
turn either way. With the off switch the standard game is the one from before on all 151
turns, without it the same on two runs, and the `--tier 1` DLL gives the stock hashes. A
build with this change and no other tier 2 code gives the stock hashes on every turn of
both seeded games. With `PLOT_GROUP_REBUILD_VERIFY=1` (profile builds) the kept part is
rebuilt by the stock code as well and the groups are compared with the rebuild's visits
worked out apart: the same in all 26,014 (SoI, 599 turns), 832 (huge) and 112 (standard).

## Not checked
A game with a human, multiplayer, a release-build time, and a second SoI game of each kind.
