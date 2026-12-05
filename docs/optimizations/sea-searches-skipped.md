# Sea searches to another sea left out

| | |
| --- | --- |
| Tier | 2 |
| Off switch | `PATH_SEA_FLOODS=1` |
| Scales with map size | flat |
| Scales with game era | late |
| Value | medium |
| Commits | `ed5e19d` |

## What it does
A ship asked to go to a plot on water it cannot reach (a city on a lake, or on another
ocean) made the pathfinder go through every plot the ship could reach before it gave up:
about 1.5 ms a search late in a game, for transports looking for units to pick up, ships
retreating to a city, sea assaults and carriers. The map now keeps seas
(`CvMap::updateSeas()`): water plots, and land plots with a city or with an improvement that
acts as a city, joined wherever two of them are neighbours. Owners, borders and ice are left
out, so a sea is never smaller than what a ship can reach. The seas are made again after a
plot changes between land and water, a city is founded or removed, or a fort is built or
removed. `KmodPathFinder::GeneratePath()` gives a sea group no path, without a search, when
the destination is in another sea than the group, or is land with no neighbour in the
group's sea. Nothing of this is saved.

## What differs from stock
No request gets another answer, but the search that is left out used to leave a finished
tree behind, and later requests of the same group were answered from it. They are now
answered from a tree grown towards their own destination, which can give another of several
equally cheap paths. The standard seeded game differs from turn 118, the huge one from turn
131 and the turn-400 save from turn 413. `--tier 1` builds use the exe's pathfinder and are
not changed.

## Measured
Path searches that found no path, profile builds, off switch against the change (other
games from the turns above on):

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 64 ms | 60 ms | 0.1% |
| huge, 250 turns | 767 ms | 763 ms | 0.0% |
| huge, turns 401-500 from the turn-400 save | 5,474 ms | 2,349 ms | 3.7% |

Over turns 401-500, 2,107 requests were not searched, and all sea path searching fell from
9.7 s to 6.7 s. With the off switch a profile build counts the requests the seas would have
ruled out by whether a path was found: none of 60 (standard), 349 (huge) and 2,160 (turns
401-500) had one. With the off switch the three games are the ones from before; without it,
two runs gave the same hashes on every turn. Release builds took 73.2 and 74.5 s
over turns 401-500, against 81.1 and 78.7 s with this off switch and that of the group
cycle list set; those are other games from turn 413.

## Not checked
A game with a human, multiplayer, the world builder, and a mod whose ships cross land that
is neither a city nor a fort.
