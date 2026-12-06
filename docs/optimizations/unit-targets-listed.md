# Groups with a unit as their mission's listed by unit

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
`CvPlayerAI::AI_unitTargetMissionAIs()` answers "how many units have this unit as the unit
of their mission": how many are on their way to join its group, to board it, to shadow it.
It is asked for every unit a group might join or board, and looked through every group of
the player each time. Each player now keeps, per unit, the IDs of the groups whose mission
unit it is; `AI_setMissionAI()`, which `CvSelectionGroup::kill()` goes through, keeps the
lists, and they are made afresh from the groups after a reset or a load. The question
looks through the unit's list, which is nearly always empty or a group or two, and asks
each group on it again, since a list may still hold a group that has dropped the unit.

## What differs from stock
Nothing in the game state. The groups are added up in another order.

## Measured
Time in `AI_unitTargetMissionAIs()`, profile builds, same state hash on every turn as the
build before:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 1 ms | 0 ms | 0.0% |
| huge, 250 turns | 9 ms | 2 ms | 0.0% |
| huge, turns 401-500 from the turn-400 save | 612 ms | 18 ms | 1.2% |

With `TARGET_VERIFY=1` (profile builds) the groups were looked through as well: the same
count all 2,811 (standard), 25,193 (huge) and 215,778 (turns 401-500) times. A profile DLL
with the fourteen tier 2 off switches gives the stock DLL's hashes on the standard and huge
games.

## Not checked
A game with a human, multiplayer, and a `--tier 1` build.
