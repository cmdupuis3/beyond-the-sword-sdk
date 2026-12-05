# Plot groups checked near what changed

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `PLOT_GROUP_FLOOD_ALWAYS=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `9b1cf9b` |

## What it does
`CvPlotGroup::recalculatePlots()` floods a trade network from its first plot to learn whether
it is still in one piece, after a plot leaves it (a road pillaged, a border moved) and for
every network in a whole rebuild. Almost every flood finds it whole. A network a flood found
whole is now remembered as such, with the plots whose trade connections may have changed
since: `CvPlotGroup::connectionsChanged()` is called where a plot's owner, route, terrain,
feature, improvement, city, river, revealed state or blockade changes, and for a plot
leaving the network. Nothing changed: no flood. Otherwise, for each cluster of neighbouring
changed plots, a search forward and backward along the flood's steps checks that the
network's plots around the cluster still reach one another; if that holds, the flood
would find the network whole. A search that passes 1,024 plots, more than 64 changed plots,
a changed first plot or a network joined to another lead to the flood as before. War, peace,
terrain or river trade, vassals and open borders forget the networks of the teams concerned;
a player changing team forgets all of them.

## What differs from stock
Nothing in the game state: a network is not flooded only where the flood would find it whole.

## Measured
Profile builds, same state hash on every turn with and without the off switch:

| | `recalculatePlots()`, before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 62 ms | 39 ms | 0.6% |
| huge, 250 turns | 1,951 ms | 1,531 ms | 1.3% |
| huge, turns 401-500 from the turn-400 save | 7,666 ms | 2,480 ms | 5.4% |

Over turns 401-500 the floods fall from 58,492 to 11,281. With `PLOT_GROUP_FLOOD_VERIFY=1`
(profile builds) each network not flooded was flooded as well: it was whole all 4,185
(standard), 39,247 (huge) and 47,211 (turns 401-500) times. A `--tier 1` DLL gives the stock
DLL's hashes on every turn of the standard and huge games.

## Not checked
A game with a human, multiplayer, the world builder and a mod that changes rivers in play.
Release builds over turns 401-500 took 89.4 and 83.2 s against 94.0 and 96.1 s for the build
before it, run in turn on a machine slower that day than usual.
