# Plots whose improvement has no upgrade valued once

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | flat |
| Scales with game era | const |
| Value | low |
| Commits | not committed yet |

## What it does
`CvCityAI::AI_plotValue()` values a plot by its yields as they are and as they will be once
its improvement has grown (a cottage into a town), and mixes the two. For an improvement that
does not grow both are the same yields, and they were worked out and valued twice. The first
value is now used for both, in the same arithmetic.

## What differs from stock
Nothing in the game state.

## Measured
Profile builds with and without this change and four others made with it, same state hash on
every turn. Times include what the functions call; two runs each, one of the standard game:

| | before | after | share of turn time |
| --- | ---: | ---: | ---: |
| standard, 150 turns | 56 ms | 32 ms | 0.6% |
| huge, 250 turns | 411 ms | 240 ms | 0.7% |
| huge, turns 401-500 from the turn-400 save | 340 ms | 167 ms | 0.3% |

The rows are `AI_plotValue()`. Part of it is inside `AI_updateWorkersNeededHere()`, which has
[its own doc](worker-values-kept.md). A `--tier 1` DLL gives the stock DLL's hashes on every
turn of the standard and huge games.

## Not checked
The pinned compiler: these builds are Clang 22.1.8 without a PGO profile. A game with a human,
and multiplayer.
