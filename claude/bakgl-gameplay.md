# BaKGL: gameplay, movement and combat

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Movement
- Collision: TERRAIN does not override blockers. Wall slide (`WallSlide`, default on; off = original auto-turn) searches the open direction around the move and never turns the view.
- Mouselook (`app/mouselook.*`, config `Mouselook`, `MouseSensitivity`, Preferences checkbox): 720 degree view in the main 3D view (not map, combat, popups), crosshair, clicks and F at the crosshair, Cmd releases the mouse, W/S walk without turning.
- Space hops (0.8 eye heights, 0.45 s); C crouches while held (view 40 % lower, 30 % speed). `MovementManager::UpdateHeight`; all speed factors (Shift 3x, underground /2, crouch) in `ApplySpeedScale`, the same for forward and sideways.
- Shift is read with glfwGetKey: after a Cmd+Shift+4 screenshot it can stay "held" (3x speed until Shift is tapped). The D key already uses the modifiers of the key event for the same reason.

## Clicking and items
- Click reach 4800 units, measured by `GameRunner::IsWithinReach` (combatants and their bodies: actor location; else renderable/sprite; else container position; else allowed). Living enemies: any distance (attack planning).
- "No room" dialog (key 1b7748) text by context (`BAK::NoRoomDialogContext`: chest 4, dead body 5, else 0), always via `InventoryScreen::ShowNoRoomDialog`.
- Containers never hold equipped items (corpse items carry the equipped flag); dead bodies hold at most their starting count; money and keys go to the party (`Party::GiveItem`); a dialog's party gift goes to the first member with room.

## Combat
- Initiative: `CombatEncounterHandler::GetInitiative()` (party first after a planned attack with a successful stealth roll) → `BeginCombat(partyFirst)`, only logged while enemies take no turns.
- Grid cells whose centre fails the walking collision test (hills, buildings, rivers) are blocked.

## Findings
- Rations: separate items 72 normal, 73 poisoned, 74 spoiled.
- Attack planning: clicking a visible enemy records the time; a planned attack rolls stealth (context 0 surprise, 1 spotted, 2 unplanned); ambushes use scouting only. In the original a surprise gives the party the first moves.
- The original's combat grid blocks mountains and rivers.
- Event flag 0x1FBF = Gorath's one-time remark about searching bodies.

## Open
- Shift stuck after macOS screenshots: read it from the last key event's modifiers.
- Combat is early: enemies take no turns (then use `BeginCombat(partyFirst)`), no trap puzzles, no combat music.
- Attack planning windows differ (a day for "already planned", 900 time units for the surprise roll; unit to check); `ZeroCombatClicked` is empty.
- Check that river cells are blocked on the combat grid.
- Combat sprites: animation → sprite file mapping is a heuristic (`bak/combat/combatModel.cpp`); Netherman's Ranged animation misses frames 61-63. Needs the real mapping per monster.
- An empty parchment then a Yes/No dialog appeared once while walking (log the dialog key next time).
- Big idea: "Chapter 10" free exploration after the credits (start location, chapter data, ending trigger off, dialogues adjusted, game-finished flag in saves).
