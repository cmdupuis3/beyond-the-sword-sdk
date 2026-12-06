# Joined plot groups stay known to be connected

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `PLOT_GROUP_MERGE_FORGETS=1` |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
[Plot groups checked near what changed](plot-groups-checked-near-changes.md) remembers a
trade network that a flood found whole, but forgot it whenever two networks were joined,
because a connection can lead one way only, and flooded the joined network at the next
rebuild. The one case of a one-way connection is a step from an owned plot the team has
not revealed to an unowned one. So in a network all of whose plots the team has revealed,
every plot reaches every other, and two such networks joined by a step that leads both
ways are one such network: it stays known (`CvPlotGroup::isMergeKnown()`,
`CvMap::combinePlotGroups()`). A new network of one plot is known from the start.

## What differs from stock
Nothing in the game state: a network is not flooded only where the flood would find it whole.

## Measured
Profile builds, with the off switch and without, same state hash on every turn:

| | floods, off switch set | default | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 13 ms | 13 ms | 0.0% |
| huge, 250 turns | 204 ms | 195 ms | 0.0% |
| huge, turns 401-500 from the turn-400 save | 925 ms | 616 ms | 0.6% |

Early in a game most networks hold plots the team has not revealed and are forgotten as
before; over turns 401-500 every joined network stays known, and the plots flooded fall
from 7.3 million to 3.1 million. With `PLOT_GROUP_FLOOD_VERIFY=1` (profile builds) each
network not flooded was flooded as well: whole all 5,039 (standard), 47,786 (huge) and
71,868 (turns 401-500) times. A profile DLL with the fourteen tier 2 off switches gives the
stock DLL's hashes on the standard and huge games.

What is left of `recalculatePlots()` over turns 401-500 (2.3 s) is mostly the 495 networks
that had split: 0.46 s taking their plots out and 1.0 s joining them again.

## Not checked
A game with a human, multiplayer, a plot that stops being revealed (the world builder), and
a `--tier 1` build. No release-build time was taken with the off switch.
