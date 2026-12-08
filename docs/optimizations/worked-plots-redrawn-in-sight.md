# Worked plots redrawn when they come into sight

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | not measured |
| Scales with game era | not measured |
| Value | low |
| Commits | not committed |

## What it does
A plot's layout shows it as worked (the look of a farm with crops, a mine with carts) only
while the active team sees the plot. The exe makes the layout anew when a citizen starts or
stops working the plot (`CvPlot::isLayoutStateDifferent()`), but nothing told it when a plot
that was worked all along came into sight. Such a plot kept its unworked look until a
citizen left it: the farms of a city that has just changed hands to the player, for one.

Now a worked plot that the active team starts to see is marked for a new layout
(`CvPlot::changeVisibilityCount()`). And when the exe has made a marked layout anew, what it
shows is noted (`CvPlot::setLayoutDirty()`), so that
[the test of what the layout shows](layouts-out-of-sight.md) compares with the layout as
drawn.

## What differs from stock
Nothing in the game state. A worked plot coming out of the fog gets its worked look at once;
in stock it got it when its citizens next changed. A plot that goes back into the fog keeps
the look it was last seen with, as before.

## Measured
No speed effect measured. A `--tier 1` DLL gives the stock hashes on every turn of the
standard game.

## Not checked
The map as drawn: the change was made from the code and has not been looked at in a game.
Plots seen through stolen visibility (espionage) are not marked.
