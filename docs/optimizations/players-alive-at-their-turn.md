# A player given units is alive when its turn comes

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | not measured |
| Value | low |
| Commits | not committed |

## What it does
A player that is not alive and is given units or a city becomes alive at the next
`CvGame::testAlive()`, once for each pass of `CvGame::update()`. Stock BtS never gives a dead
player anything, but Rise and Fall mods do: Python makes a civ's first units at the start of
a game turn and counts on the civ having its turn in that round (the turn's Python event sets
the civ's culture round its capital). A whole round of AI turns can pass in one pass, before
`testAlive()`, and does so more often now that
[AI turns are not played out](ai-turns-not-played-out.md). The civ was then passed over, and
made alive at the end of the round, when no player's turn was active and its turn started at
once, out of order.

When a player's turn ends and the next player is looked for (`CvPlayer::setTurnActive()`), a
player that is not alive is now checked there (`verifyAlive()`), so one with units or a city
has its turn in its place.

## What differs from stock
Nothing in a stock game, where a player that is not alive has no units and no cities. In a
mod that gives it some, the player is alive from its place in the round at the latest, not
only from the next pass.

## Measured
No speed effect. Found in The Sword of Islam: in one of two games as the Mughals the round
of their birth passed in one pass, their turn was skipped and the plot of their capital was
left to a neighbour. A `--tier 1` DLL gives the stock hashes on every turn of the standard
game.

## Not checked
The skipped turn is a matter of timing and was not reproduced after the change: two autoplays
of The Sword of Islam passed the Mughals' birth with the civ alive before its place came.
No game with a human, no multiplayer game, and not the simultaneous team turns.
