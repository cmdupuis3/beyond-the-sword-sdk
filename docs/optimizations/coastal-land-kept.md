# Coastal land answered from a number kept per plot

| | |
| --- | --- |
| Tier | 1 |
| Off switch | `COASTAL_LAND_STOCK=1` |
| Scales with map size | flat |
| Scales with game era | late |
| Value | low |
| Commits | `8c733a2` |

## What it does
`CvPlot::isCoastalLand(iMinWaterSize)` looks at a land plot's eight neighbours for a water
plot whose area has at least that many tiles. It is asked 14 million times over turns
401-500 of the huge seeded game, mostly for plots with no water beside them, where all eight
are looked at. Some neighbour passes the test exactly when the largest water area beside the
plot does, so `CvMap` keeps that area's tile count for every plot
(`getCoastWaterTiles()`, not saved) and the answer is one comparison. The numbers are made
again for the whole map, when next asked for, after a plot changes area or plot type, an
area's tile count changes, or a game is loaded. A burst's thread that finds them out of
date, and a call made while the areas are being made, look at the neighbours as before.

## What differs from stock
Nothing in the game state: the answer is the same for every plot and size.

## Measured
Time in `isCoastalLand()`, profile builds, off switch against the change (the time left is
mostly the profile's own count of each call):

| | before | after | share of turn time | numbers made |
| --- | ---: | ---: | ---: | ---: |
| standard, 150 turns | 12 ms | 6 ms | 0.1% | 10 times, 1.5 ms |
| huge, 250 turns | 100 ms | 48 ms | 0.1% | 15 times, 5.8 ms |
| huge, turns 401-500 from the turn-400 save | 445 ms | 158 ms | 0.4% | once, 0.3 ms |

With `COASTAL_LAND_VERIFY=1` (profile builds) the neighbours were looked at as well: the
same answer all 319,935 (standard) and 10,052,186 (turns 401-500) times. A profile DLL with
every tier 2 off switch set gives the stock DLL's hashes on every turn of the standard and
huge games, and turns 401-500 are the same game with and without the change.

## Not checked
A game with a human, multiplayer, a `--tier 1` build and a release-build time. A map script
that changes plot types and asks `isCoastalLand()` in turn makes the numbers again each
time; none of the seeded games' scripts did.
