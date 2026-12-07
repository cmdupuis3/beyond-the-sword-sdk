# An order that waits for the unit's moves passes the selection on

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `HELD_ORDER_KEEPS_SELECTION=1` |
| Scales with map size | not measured |
| Scales with game era | not measured |
| Value | low |
| Commits | `df89cb2` |

## What it does
A human who orders a group that cannot all move this turn has the order kept: the group is
put on hold with the order in its queue and carries it out on a later turn. Stock leaves that
group the selected one. An order carried out at once passes the selection on; this one does
not, and a new turn starts picking units only when nothing is selected. So the next turn
opens with the group selected, with all its moves, standing still, because orders in a queue
are carried out only once no unit is waiting for orders or the turn ends. It looks as if the
order was lost, and the player gives it again.

Now the selection is passed on when such an order is given (`CvSelectionGroup::pushMission()`),
and a turn that starts with a unit selected that is under an order of an earlier turn starts
picking units too (`CvPlayer::setTurnActive()`). Both ask `CvGame::isHeldOrderSelectionKept()`.
The group then goes on like any other that is on its way.

## What differs from stock
Nothing in the game state: only which unit is selected. The group still moves when stock
moves it, once no unit is waiting for orders. An order added to the queue with shift is left
as it is, and so is an automated group.

## Measured
Nothing in the seeded games, which have no human: a `--tier 1` DLL plays the stock game
(standard, 150 turns). Rated by AI turn time, which it does not touch.

A scripted game with a human first player (a warrior out of moves is sent seven plots away):
with a settler waiting for orders the selection goes to the settler at the order, and is on
the settler at the start of the next turn also when the warrior was picked again before the
turn ended; with the settler asleep nothing is selected and the warrior sets off as the turn
starts. With the off switch the warrior stays selected into the next turn, as in stock.

## Not checked
No game played by hand, and no multiplayer game. The script shows which unit the exe has
selected, not what is drawn.
