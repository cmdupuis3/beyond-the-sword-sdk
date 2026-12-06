# Plot groups joined near what changed

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `PLOT_GROUP_JOIN_ALWAYS=1` |
| Scales with map size | grows |
| Scales with game era | const |
| Value | medium |
| Commits | (this commit) |

## What it does
After its networks are checked, `CvPlayer::updatePlotGroups()` visits every plot of the map
so that a plot in the player's trade network joins the groups next to it or starts one. It
runs for every player whenever a city is founded, taken or razed, a blockade changes a
network or two teams' relations change. On nearly every plot nothing happens. A plot is now
noted for a player when something its visit turns on changes: what
`CvPlotGroup::connectionsChanged()` already reports for the plot or a plot next to it
(owner, route, terrain, feature, city, river; a blockade or a revealed plot only for the
team concerned), the plot losing its group, and a plot next to it getting a group that the
plot is connected to one way only. A visit clears the note. Only noted plots are visited, in
the order of the map; a war, peace, vassal, open borders or trade technology has the teams
concerned visit every plot once more.

## What differs from stock
Nothing in the game state: a plot is not visited only where the visit would do nothing.

## Measured
Profile builds, same state hash on every turn with and without the off switch:

| | the visits, before | after | plots visited | share of turn time |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 69 ms | 12 ms | 2.2 M to 0.24 M | 1.4% |
| huge, 250 turns | 887 ms | 116 ms | 25.0 M to 1.8 M | 2.7% |
| huge, turns 401-500 from the turn-400 save | 1,916 ms | 296 ms | 22.8 M to 2.9 M | 2.5% |

With `PLOT_GROUP_JOIN_VERIFY=1` (profile builds) the plots not noted were visited as well:
none joined or merged a group in 2.0 M (standard), 23.1 M (huge) and 20.0 M (turns 401-500)
visits. A profile DLL with the fourteen tier 2 off switches gives the stock DLL's hashes on
the standard and huge games.

## Not checked
Release builds over turns 401-500 took 63.8 and 67.0 s against 67.6 and 64.0 s with the off
switch: the saving is inside the run-to-run spread. A game with a human, multiplayer, the
world builder, a mod that changes rivers in play, and a `--tier 1` build.
