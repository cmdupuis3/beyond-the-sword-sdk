# Attacked targets keep the search tree

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PATH_ATTACK_RESETS=1` |
| Scales with map size | grows |
| Scales with game era | late |
| Value | medium |
| Commits | (this commit) |

## What it does
The stock path cost charges a step extra if it attacks the path's destination, so what it
costs to reach a plot with an enemy defender depends on whether the path ends there. The
pathfinder therefore dropped its search tree whenever a request's destination changed to or
from such a plot. A unit that weighs many defended targets searched from its own plot again
for each: a transport and the enemy's coast (`AI_assaultSeaTransport`, about 54 searches a
call late in a game), a stack and the enemy's cities (`AI_targetCity`). Only the node of that
one plot is costed differently, and nothing in the tree comes after it, since a group cannot
move on from a plot with an enemy defender. The tree is now kept, and the nodes of the old
and the new destination are each costed again from the plots next to them that the tree has
moved on from (`KmodPathFinder::RecostDestNode()`). If such a node has nodes after it (a
group that may move through enemies), the tree is dropped as before; that happened in none
of the games below.

## What differs from stock
Every answer is still a cheapest path by the tree's costs, but of several equally cheap
paths a tree grown for earlier destinations can give another than a tree started for this
one. The standard seeded game differs from turn 91, the huge one from turn 84 and the
turn-400 save from turn 409. `--tier 1` builds use the exe's pathfinder and are not changed.

## Measured
Profile builds, off switch against the change (other games from the turns above on):

| | path searches, before | after | whole game, before | after |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 229 ms | 234 ms | 4.0 s | 4.1 s |
| huge, 250 turns | 2,538 ms | 2,162 ms | 28.8 s | 29.7 s |
| huge, turns 401-500 from the turn-400 save | 13,694 ms | 9,825 ms | 66.8 s | 61.0 s |

Over turns 401-500 a call of `AI_assaultSeaTransport` fell from 14.8 ms to 4.7 ms and one of
`AI_targetCity` from 0.39 ms to 0.11 ms; the tree was kept 13,223 times. Release builds took
66.9 and 66.9 s over those turns against 72.1 s with the off switch. With the off switch the
three games are the ones from before; without it, two runs gave the same hashes on every
turn. A profile build with every tier 2 off switch plays the stock standard game.

## Not checked
A game with a human, multiplayer, and a mod whose groups move through enemy units.
