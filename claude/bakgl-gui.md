# BaKGL: GUI, screens and input

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Screens and dialogs
- Preferences (REQ_PREF.DAT, LBL_PREF.DAT, BICONS1.BMX) stored in KRONDOR.CFG (step, turn, detail = draw distance 25-100 %, text speed, flags 0x01 sound, 0x02 music, 0x04 combat music, 0x08 intro, 0x10 CD music). BaKGL checkboxes: Mouselook, Realistic Sky. The screen is full: new options go to config.json or a page of their own.
- Options: back button "Continue" (`ClickButton::GrowToFitLabel`).
- Escape closes the top screen / opens options; Cmd+Q quits; keys go to the top screen only, ignored during fades.
- Amount dialog like the original (Share with party, round robin), centred. No Share for keys, lockpicks or money (`InventoryScreen::CanShare`, used by the dialog and by dragging to a character).
- Saves: folder always exists; launch loads the newest save (`ResumeLastSave`). Map orientation saved as `NonRotatingMap`.
- End of game: credits after chapter 9's epilogue, then the start screen.
- Contents screen: CONT2 with unlocked chapters' numerals cut from CONTENTS.
- Books: text flows around the initial, justified, Roman page numbers.
- Inventory: one grid layout (`bak/inventoryGrid.*`: character 5x4, container 7x4, shop 3x2); items that do not fit are refused; lit picture only for the torch (84 → 128); unselected portraits dimmed 85 %.
- Cast screen: CFRAME.SCX under CAST.SCX; caster's head at (14, 143).
- Emphasised words in bold text get the shadow too.

## Input
- Letter keys follow the printed layout (QWERTZ fine).
- Hotkeys: R follow road, T camp, M map, B bookmark, O options, I / 1-3 inventory, Shift+1-3 ratings; map F, M, R, T, PageUp/Down; inventory 1-3, Shift+1-3, D, Space; F5 save / F9 restore bookmark; Ctrl+Esc quit; Cmd+D debug; Q/E turn; C crouch; X/Y tilt.
- On-screen arrows: held = continuous movement.
- World clicks and F act on release, only over the same thing as the press (`InputHandler::BindReleased`). Most GUI screens still act on press (on purpose for now).

## High-resolution fonts and screens (derived from game data: not to be distributed)
- Fonts: `<overrides>/<FONT>/<code>.PNG` from `scripts/generate_font_overrides.py` (method `stairs`).
- Screens: `<overrides>/<NAME>.PNG`, 2560x1600. Done: OPTIONS0/1/2, DIALOG, CREDITS, CONTENTS, CONT2. Recipe: parchment (`scripts/make_parchment.py`, tone (154,109,56)) + the screen's torn edge + vine corners + titles in Black Chancery (navy 24,32,52) + baked text upscaled with `stairs`. Smooth, no colour reduction.

## Findings
- Heads 56x45 incl. ring; layouts store raw positions plus an offset (y -1 in REQ_CAST, SPELL, COMBAT, REQ_MAIN).
- OPTIONS0/1/2 and CREDITS share one paper; INT_MENU.SCX lists an unused "X Epilogue"; CFRAME.SCX is the full combat frame.
- Inventory icons: torch 84, lit 128; Ring of Prandur 6; 130/131 slot outlines; 132-140 modifier marks.

## Open
- Travel and combat screens stretch heads into 53x44 slots; fix like the cast screen.
- Cast screen texts, spell info on hover; lit Ring of Prandur colour.
- Escape in dialogs, cutscenes, combat, town scenes.
- Book: end ornament can overlap long text; one crash on a 4th page.
- Remaining screens (INVENTOR, FRAME, ENCAMP, FULLMAP, CAST, CFRAME, PUZZLE, BOOK); retro look idea.
- Text speed preference; combat hotkeys; U (use item).
