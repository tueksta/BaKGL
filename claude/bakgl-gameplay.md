# BaKGL: gameplay, movement and combat

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Movement
- Collision: TERRAIN does not override blockers. Wall slide (`WallSlide`, default on) searches the open direction around the move, never turns the view.
- Movement is in jumps of about 64 game units; wall lines are checked along the whole step.
- `MovementManager::CannotMoveHere` order: drop off a bridge → bridge walls → allowing areas (any non-TERRAIN allowable at the centre ends the check as free) → water map → blockers (centre + 8 points at radius 20) → no ground. Anything that must always block goes before the allowables.
- Height (`TerrainHeight`): highest walkable area at the centre; bridges also within body radius (gaps of 11-14 units).
- River banks walkable (Game `WalkableRiverBanks`, default true): `r0...` blockers skipped, the water map blocks.
- Bridges (`bridge1`, `bridge2`, Z07): walls are 400-high boxes at x ±800..±1200, deck 1600 wide at 200, walkable x ±400. On a bridge (`DropsOffBridge`): blocked if a body point would drop over 40 (`sMaxBridgeDrop`; `sBridgeGap` 8). Off it: model edges above foot + 40 are wall lines (`WallMap`, built in `GameRunner::AddWater`), clearance 140 (`sWallClearance`, for the near plane); touching a line, a step may only go away or along (`WallMap::Blocks`). The original's non-walkable sand at bridges hid the walls' missing collision.
- Mouselook (`app/mouselook.*`, `Mouselook`, `MouseSensitivity`): crosshair, clicks and F at it, Cmd releases the mouse.
- Space hops, C crouches (40 % lower, 30 % speed); speed factors in `ApplySpeedScale`.

## Clicking and items
- Click reach 4800 units (`GameRunner::IsWithinReach`); living enemies at any distance.
- "No room" dialog (1b7748) by context via `InventoryScreen::ShowNoRoomDialog`.
- Containers never hold equipped items; bodies hold at most their starting count; money and keys go to the party (`Party::GiveItem`).

## Combat
- Initiative: `CombatEncounterHandler::GetInitiative()` → `BeginCombat(partyFirst)`, logged only while enemies take no turns.
- Grid cells whose centre fails the walking test are blocked.

## Findings
- Rations: 72 normal, 73 poisoned, 74 spoiled.
- Attack planning: a planned attack rolls stealth (0 surprise, 1 spotted, 2 unplanned); ambushes use scouting. A surprise gives the party the first moves.
- Event flag 0x1FBF = Gorath's remark about searching bodies.

## Open
- Shift stuck after macOS screenshots: read it from the last key event's modifiers.
- Narrow gaps between hills on the map (too small to pass).
- Combat: enemies take no turns, no trap puzzles, no combat music; attack planning windows differ; `ZeroCombatClicked` empty; river cells on the combat grid unchecked; combat sprite mapping is a heuristic (Netherman's Ranged misses frames 61-63).
- An empty parchment then a Yes/No dialog appeared once while walking (log the key next time).
- Idea: "Chapter 10" free exploration after the credits.
