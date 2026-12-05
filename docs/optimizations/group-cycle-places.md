# Groups found in the cycle list without a search

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `GROUP_CYCLE_SCAN=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | `c951dee` |

## What it does
Each player has a cycle list of its groups: the order the interface steps through them, and
the order that settles ties when the AI's groups move. For every plot a unit moves,
`CvPlayer::updateGroupCycle()` takes the unit's group out of the list and puts it back, and
the stock code goes through the list for both: to find the group, and to find the group it
goes in front of. Late in a game a player has some hundreds of groups. Each player now keeps
the list node of every group by group ID (`m_groupCyclePlaces`, not saved), so taking a group
out needs no search. Neither does putting it back when the head unit of another group stands
on the unit's plot: the stock search ends at the node of that unit's group, which is looked
up. Only the search for the nearest group, when the unit is alone on its plot, still goes
through the list. If a list ever held a group ID twice, the stock searches are used.

## What differs from stock
Nothing in the game state: the list comes out in the same order.

## Measured
Time in `updateGroupCycle()`, profile builds, off switch against the change:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 8.0 ms | 7.0 ms | 0.0% |
| huge, 250 turns | 108 ms | 91 ms | 0.1% |
| huge, turns 401-500 from the turn-400 save | 2,321 ms | 1,100 ms | 1.5% |

Over turns 401-500 the groups looked at fall from 119 million to 43 million. The runs with
the change also have the sea searches left out, a tier 2 change, so they are other games from
turns 118, 131 and 413 on; a run of the unchanged game gave 1,104 ms for turns 401-500. With `GROUP_CYCLE_VERIFY=1`
(profile builds) the list was searched as well: the same place all 2,137 (standard), 18,838
(huge) and 257,400 (turns 401-500) times. A `--tier 1` DLL gives the stock DLL's hashes on
every turn of the standard and huge games.

## Not checked
A game with a human, multiplayer, and a saved game whose list holds a group twice. No
release-build time was taken for this change alone.
