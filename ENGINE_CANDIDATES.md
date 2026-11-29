# Engine candidates

Neon FPV is a test of the Neon Kit engine, as every game on it is: it finds what the engine is missing. What the game
builds that another game could use is meant to move into Neon Kit. This file lists that code, and the gaps found in
the engine. Moving anything follows the engine's own rules: a branch in `../neon-kit`, tests, docs, a CHANGELOG
entry, and the example games and the games on the engine still passing (its `tools/check_games.sh`).

Such code is written as an ENGINE CANDIDATE: in its own folder under `game/`, named as it would be in the engine,
with no game includes, caller-owned fixed-size state, engine-style comments and its own tests, so it can be moved
without rewriting.

## Moved to the engine
None yet.

## Next candidates (game code now, generic in idea)
None yet.

## Gaps found in the engine
| Gap | Found by | Workaround in the game |
|---|---|---|
