# Nearest group found from the plots around

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `GROUP_CYCLE_SCAN=1` |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
[Groups found in the cycle list without a search](group-cycle-places.md) left one search
of a player's cycle list: when a unit moves to a plot with no other group's head on it, its
group goes in front of the group whose head is nearest, the first such in the list, and
`CvPlayer::updateGroupCycle()` went through the whole list to find it, 274 groups a time
over turns 401-500 of the huge game. `CvPlayer::findNearestGroupCycle()` goes through the
plots around the unit instead, ring by ring, for head units of the player's groups, and
stops once a ring is as far out as the nearest head found. Each list node carries a number
that rises along the list, so of two heads equally near the earlier is known. The list is
still gone through if it is short (under 24 groups), if the rings have covered twice as
many plots as the list has groups, or while a unit is between two plots
(`CvUnit::isUnitBetweenPlots()`), when it is on no plot's list of units.

## What differs from stock
Nothing in the game state: the list comes out in the same order.

## Measured
Time in `updateGroupCycle()`, profile builds, against the build before:

| | before | after | groups looked at | share of turn time |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 7 ms | 9 ms | 96 k to 63 k | 0.0% |
| huge, 250 turns | 83 ms | 86 ms | 1.9 M to 0.4 M | 0.0% |
| huge, turns 401-500 from the turn-400 save | 1,063 ms | 499 ms | 41.7 M to 1.5 M | 1.0% |

It pays only late, when the lists are long. With `GROUP_CYCLE_VERIFY=1` (profile builds) the
list was gone through as well: the same place all 1,111 (standard), 26,459 (huge) and
140,387 (turns 401-500) times. Same state hashes as the build before on the three games; a
profile DLL with the fourteen tier 2 off switches gives the stock DLL's hashes on the
standard and huge games.

## Not checked
A game with a human, multiplayer, a group in the list whose head unit is off the map, and
a `--tier 1` build. Release builds over turns 401-500 took 57.4 and 56.9 s against 58.5
and 57.5 s for the build before, inside the spread.
