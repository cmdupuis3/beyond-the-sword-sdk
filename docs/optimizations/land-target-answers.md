# Land-target answers kept until their plots or cities change

| | |
| --- | --- |
| Tier | 1 |
| Off switch | none |
| Scales with map size | grows |
| Scales with game era | late |
| Value | low |
| Commits | `185732f` |

## What it does
`CvTeamAI::AI_calculateAdjacentLandPlots()` (another team's land plots next to this team's)
and `AI_hasCitiesInPrimaryArea()` are asked for again and again while the AI weighs
attitudes, trades and wars, through `AI_isLandTarget()` among others. Each answer is now kept
per pair of teams with a stamp: the sum of a change count for each of the two teams and one
for the whole map, all of which only go up. `invalidateLandTargets()` advances them:
`CvPlot::setOwner()` for the old and the new owner's team, `CvArea::changeCitiesPerPlayer()`
and `CvPlayer::setCapitalCity()` for the player's team, and for the whole map plot types,
areas, players' lives and teams, a reset or a load. The idea is Dawn of Civilization's, which
keeps `AI_isLandTarget()` for a whole game turn and so goes stale as borders move.

## What differs from stock
Nothing in the game state.

## Measured
Seeded games, profile builds, same state hash on every turn; the tier 1 DLL gives the stock
hashes on both maps. With `LAND_TARGET_VERIFY` (profile builds) nothing kept was stale.

| | standard, 150 turns | huge, 250 turns |
| --- | ---: | ---: |
| counts worked out | 1,934 to 445 | 25,058 to 3,597 |
| time in the count | about 17 ms to 4 ms | about 290 ms to 44 ms |
| share of `CvGame::update()` saved | 0.3% | 0.7% |
