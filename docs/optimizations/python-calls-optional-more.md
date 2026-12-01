# More optional Python calls

| | |
| --- | --- |
| Tier | 1 |
| Off switch | off unless a mod sets the defines |
| Scales with map size | shrinks |
| Scales with game era | late |
| Value | medium |
| Commits | `64c314e` |

## What it does
Nothing unless a mod asks for it. Sixteen more Python calls that do nothing in the stock game
can be left out, each with a global define set to 1, as in
[optional Python callbacks](python-callbacks-optional.md). They are the ones Dawn of
Civilization (after FfH's speed tweaks) deletes outright.

- Events: `SKIP_ON_PLOT_REVEALED_CALLBACK` (a plot revealed to a team),
  `SKIP_ON_CITY_BUILDING_CALLBACK` (`cityBuildingUnit` and `cityBuildingBuilding`), and
  `SKIP_ON_CITY_DO_TURN_CALLBACK`, which leaves `cityDoTurn` out only for cities of players
  that are not human, so a human still gets the advisor's popups.
- City questions: `SKIP_CAN_CREATE_CALLBACK`, `SKIP_CANNOT_CREATE_CALLBACK`,
  `SKIP_CAN_MAINTAIN_CALLBACK`, `SKIP_CANNOT_MAINTAIN_CALLBACK`,
  `SKIP_AI_CHOOSE_PRODUCTION_CALLBACK`.
- Player and team turns: `SKIP_AI_CHOOSE_TECH_CALLBACK`, `SKIP_AI_DO_DIPLO_CALLBACK`,
  `SKIP_AI_DO_WAR_CALLBACK`, `SKIP_DO_GOLD_CALLBACK`, `SKIP_DO_RESEARCH_CALLBACK`,
  `SKIP_CREATE_BARBARIANS_CALLBACK` (`createBarbarianCities` and `createBarbarianUnits`).

## What differs from stock
Nothing as built: a define that is missing or 0 leaves its call on. A skipped call is given
stock Python's answer (no, or `NO_TECH`). Check the mod's Python before setting one.

## Measured
Profile builds, all fourteen defines set against none, same state hash on every turn. The
calls left out took 442 ms of 37.5 s in `CvGame::update()` on the huge game (250 turns, 1.2%)
and 92 ms of 4.05 s on the standard one (150 turns, 2.3%). On the huge game `cityDoTurn` was
143 ms, `plotRevealed` 131 ms and `canCreate` 61 ms; the rest were each under 17 ms.
Whole-game times moved by less than their noise.
