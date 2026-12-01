# Loops over players skip the slots never in use

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | not measured |
| Value | low |
| Commits | `9d84d8d` |

## What it does
Stock loops over every player or team slot and skips the ones not alive. With more slots
than civs, as in a mod with 36 or 63 slots, those loops cost several percent of the turn.
390 loops whose whole body acts only on live (or ever live) players or teams now step
through a table of the next slot in use from each slot, one look-up a step:
`nextPlayerSlotInUse()` and `nextTeamSlotInUse()` in `CvGameCoreUtils.h`. A player slot is
in use if it is alive, has been alive or is human; a team slot if the team is or has been
alive or has such a player. `updateSlotsInUse()` works the table out again wherever one of
those changes. The slots are visited in the stock order, and one that comes into use during
a loop is still visited if its turn has not passed. A script picked the loops by the shape
of their bodies; loops that do anything for a slot not alive were left alone.

## What differs from stock
Nothing in the game state. Profile builds check every turn that no slot in use is skipped.

## Measured
Profile builds, the same game with 18 and with 63 slots (`AI_RANDOM_STOCK=1`, since the AI
random streams are seeded by player number), same state hashes on every turn. Standard game
(150 turns), sum of each turn's fastest of three runs: 18 slots 2.60 s before, 2.61 s after;
63 slots 2.80 s before, 2.65 s after. On the huge game (250 turns) with 63 slots,
`calculateCulturalOwner` went from 264 ms to 150 ms and `CvTeam::isHuman` from 74 ms to
36 ms, about their 18-slot times.

## Not checked
Whole-game times on the huge game, which were too noisy to read; any build with more than
18 slots outside these measurements.
