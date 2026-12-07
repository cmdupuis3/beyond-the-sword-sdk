# A human's moves are not waited for

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `MOVES_STOCK_WAIT=1` |
| Scales with map size | not measured |
| Scales with game era | not measured |
| Value | low |
| Commits | `56bf80a` |

## What it does
Stock starts a timer on a human's group when it makes a move the human sees: four passes of
a quarter of a second and one for each plot walked (two passes if the move stops short of
its target, one with "quick moves"). Until it has run out the group is busy: an order to it
is refused, the action buttons are off, and the exe, which asks `isBusy()` and
`hasBusyUnit()` itself, takes no click on another unit. The player sits through every walk.

Now, in a single-player game, a move the human ordered starts no timer
(`CvGame::isHumanMovesWaited()`, read in `CvSelectionGroup::updateMissionTimer()`). The walk
is played as before, and the next order, to that unit or another, can be given while it is.
What stock does when the timer ends is done at once (`continueMission()` again: the units
that still have moves may attack the plot the group has come next to).

## What differs from stock
Nothing in the game state: the timer only put off the end of a move already made. The next
unit is selected after stock's short count from the order, not from the end of the walk.
Automated units keep their one-pass timer (they decide again when it ends, and without it
would do so before the automated units after them have moved), the other missions keep
theirs (many end with the unit gone) and fights are played as before. Multiplayer games keep
the timers.

## Measured
Nothing in the seeded games, which have no human: a `--tier 1` DLL plays the stock game
(standard, 150 turns). Rated by AI turn time, which it does not touch.

Played by hand in a single-player game: another unit can be picked and ordered while one
walks.

## Not checked
What the exe does with `isBusy()` and `hasBusyUnit()` was not read: its code is packed on
disk. No list was kept of what was tried in the played game (a stack that attacks at the
end of its move, a move over several turns).
