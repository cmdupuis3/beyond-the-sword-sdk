# Unit AI tested first when looking for a group to join

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | late |
| Value | low |
| Commits | (this commit) |

## What it does
`CvUnitAI::AI_group()` goes through every unit of the player for a group to join, and
`AI_shadow()` for a unit to follow. Both want a unit of one unit AI, and asked that only
after looking up each unit's group and plot and whether it heads its group. The unit AI is
now asked first; nearly every unit fails it, and none of the tests changes anything.

## What differs from stock
Nothing in the game state.

## Measured
The two functions' own time, profile builds, same state hash on every turn as the build
before:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 2 ms | 1 ms | 0.0% |
| huge, 250 turns | 45 ms | 20 ms | 0.1% |
| huge, turns 401-500 from the turn-400 save | 748 ms | 202 ms | 1.1% |

A profile DLL with the fourteen tier 2 off switches gives the stock DLL's hashes on the
standard and huge games.

## Not checked
A game with a human, multiplayer, and a `--tier 1` build.
