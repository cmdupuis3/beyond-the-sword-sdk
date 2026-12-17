# Divergences from the stock DLL

Places where the stock source, built by a compiler other than the one Firaxis used, does
not give the stock game. Each is either reproduced, so the game is stock's again, or
accepted.

A divergence is accepted only where deterministic reproduction is impossible: stock's
result depended on something outside the game, such as where things were in memory or what
was left on the stack, and no rule reproduces it. An accepted divergence is replaced by one
fixed rule and stays within tier 1: the result is one stock could have given, and every
build gives the same one.

| divergence | kind | what stock did | course of action | first seen |
| --- | --- | --- | --- | --- |
| Two random draws in one expression: `CvUnit::airBomb()`, `CvPlayer::receiveGoody()`, `CvPlayerAI::AI_doMilitary()`, `CvPlot::nukeExplosion()` (twice) | order of evaluation, unspecified in C++ | drew the right-hand operand first at all five, as its machine code shows | reproduced: the right-hand draw is made first | air bomb, seeded standard game turn 336 |
| Two random draws as the arguments of one call: `CvMap::syncRandPlot()` | order of evaluation, unspecified in C++ | evaluated the arguments right to left | none needed: Clang evaluates them in the same order for this target | never differed |
| `CvCity::getTriggerValue()` reads `lResult` that the game leaves unwritten when the Python returns None, as stock's `canTriggerImmigrantCity` does for a city that passes every check | read of an uninitialised variable, undefined in C++ | read what was on its stack: not 0 (the city qualifies) at some times, 0 (it is turned down) at others | accepted: None counts as yes, as the Python's author meant, so the Immigrants event can fire | seeded standard game turn 330 and huge game turn 293, where stock turned the city down and tier 1 lets it qualify; stock let one through at about turn 249 of the standard game |
| Any other local variable read before it is written | read of an uninitialised variable, undefined in C++ | read what was on its stack | accepted: built with `-ftrivial-auto-var-init=zero`, so such a read gives 0 | none known: the seeded standard game is the same to turn 340 with and without it |
| [Collateral damage ties](optimizations/collateral-ties.md) | order of a `std::map` keyed by address | the unit lower in memory was hit first | accepted: the unit first on the plot is hit first | no tie in the seeded games |

## Where tier 1 parts from stock

In the seeded games played to turn 500, the `--tier 1` DLL gives the stock DLL's two state
hashes on every turn up to turn 329 of the standard game and 292 of the huge one, so the
150- and 250-turn checks in [tiers](tiers.md) still hold. Both games then part because of
the Immigrants rule above: a city passes the Python check, stock reads 0 and turns it down,
and tier 1 lets it qualify and the event fires.

Other starts were first played on 2026-12-16 (all players AI by `setAIAutoPlay()`, 200
turns). They found two bugs in tier 1 changes, neither an accepted divergence, both fixed:

- `312f7e5`: [the upgrade code](optimizations/unit-upgrades.md) no longer settled a player's
  strategy before its units moved. Pangaea, arid, seed 33 parted at turn 89 and Archipelago,
  tropical, seed 5 at turn 90.
- `23cc737`: [the danger index](optimizations/danger-scans.md) overlooked enemies in the
  narrow last blocks of a map. Archipelago, tropical, seed 5 then parted at turn 144.

With both, tier 1 gives the stock DLL's two hashes on all 201 turns of these games
(standard size unless said):

| map script | climate | seeds |
| --- | --- | --- |
| Pangaea | arid | 33 |
| Archipelago | tropical | 5, 6 |
| Archipelago, small | rocky | 14 |
| Terra | temperate | 11 |
| Inland Sea, small | arid | 12 |
| Fractal, large | cold | 13 |

## How they were found

The seeded games were played to the time victory at turn 500 (time victory only) on the
stock DLL and on tier 1 builds, and the two state hashes compared turn by turn. The stock
DLL gives the same game on every run. Where the games parted, every random number drawn
was logged with its label (ini `RandLog = 1` and `MessageLog = 1` write them to
`Logs/MPLog.txt`, with the stock DLL as with this one), and the first difference between
the two logs named the call. The order of the stock DLL's draws was read from its machine
code: the order in which each pair's labels are pushed.

Ruled out on the way: link-time and profile-guided optimisation, x87 against SSE floating
point, and wrapping signed overflow (`-fwrapv`). A tier 1 build without each of them played
the same game, and so did the bare port (`8c18309`), so no tier 1 change caused these.

## Not checked

- A few seeds, stock Python and stock XML. A divergence on a path these games never take, or
  later than where the games now part, is not known.
- Whether stock ever reads another uninitialised local that matters.
