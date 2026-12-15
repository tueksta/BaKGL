# BaKGL: GUI, screens and input

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Screens and dialogs
- Preferences (REQ_PREF.DAT, LBL_PREF.DAT, BICONS1.BMX), stored in KRONDOR.CFG next to krondor.rmf (step, turn, detail, text speed, flags 0x01 sound, 0x02 music, 0x04 combat music, 0x08 intro, 0x10 CD music). Step/turn 0.6/1/1.5x, detail = draw distance 25-100 %. BaKGL checkboxes: Mouselook, Realistic Sky. The screen is full: new options go to config.json or a page of their own.
- Options: back button "Continue" (`ClickButton::GrowToFitLabel`; a text box that cannot fit a word draws nothing).
- Escape closes the top screen / opens options; Cmd+Q quits; keys go to the top screen only and are ignored during fades.
- Amount dialog like the original (Share with party, round robin), centred.
- Saves: a folder always exists (`SAVES` created/recreated); bookmark saving always has a folder. Launch loads the newest save (`ResumeLastSave`). Map orientation toggle saved as `NonRotatingMap`.
- End of game: credits screen after chapter 9's epilogue (CREDITS.SCX, palette OPTIONS.PAL assumed), then the start screen (there is no chapter 10 data).
- Contents screen: CONT2 (locked look) with unlocked chapters' numerals cut from CONTENTS at their own layout rows.
- Dialog frame around the 3D view (DIALOG_BG_MAIN) scaled for high-res overrides.
- Books: text flows around the initial, justified, Roman page numbers (even bottom left, odd bottom right).
- Inventory: one grid layout (`bak/inventoryGrid.*`: character 5x4, container 7x4, shop 3x2); items that do not fit are refused; dragged item on top; lit picture only for the torch (84 → 128); unselected portraits dimmed by an 85 % multiply (Andreas' choice).
- Cast screen: CFRAME.SCX under CAST.SCX; only the caster's head at its own size at (14, 143) (verified against DOSBox; the original ignores REQ_CAST's y -1 layout offset there).
- Text: emphasised words in bold text get the shadow too.

## Input
- Letter keys follow the printed keyboard layout (QWERTZ fine).
- Hotkeys (Quick Reference card): travel R follow road, T camp, M map, B bookmark, O options, I / 1-3 inventory, Shift+1-3 ratings; map F, M, R, T, PageUp/Down; inventory 1-3, Shift+1-3, D, Space; F5 save / F9 restore bookmark; Ctrl+Esc quit; Cmd+D debug windows; Q/E turn; C crouch (cast via its button). Debug keys Z, V, H, Shift+G, G removed; X/Y tilt stays.
- On-screen arrows: held = continuous movement.
- World clicks (travel view, crosshair, combat grid) and F act on release, only over the same thing as the press (`InputHandler::BindReleased`). Most GUI screens still act on press (left so on purpose for now).

## High-resolution fonts and screens (derived from game data: not to be distributed)
- Fonts: `<overrides>/<FONT>/<code>.PNG` from `scripts/generate_font_overrides.py` (method `stairs`).
- Screens: `<overrides>/<NAME>.PNG`, 2560x1600, transparent outside the paper. Done: OPTIONS0/1/2, DIALOG, CREDITS, CONTENTS, CONT2. Recipe: parchment texture (`scripts/make_parchment.py`; paper tone = `Gui::Color::buttonBackground` (154,109,56)) + the screen's own torn edge + vine corners (`vine_corner_{bl,br,tl,tr}.png`) + titles in Black Chancery (navy 24,32,52; contents titles black) + baked pixel text upscaled with `stairs`. Decisions: smooth, no colour reduction; credits letters black. Contents numerals drawn as enamel pillars (red CONTENTS, blue CONT2).

## Findings
- Screen geometry: heads are 56x45 incl. ring (HEADS.BMX); layouts store raw positions plus an offset (y -1 in REQ_CAST, SPELL, COMBAT, REQ_MAIN).
- Screens: OPTIONS0/1/2 and CREDITS share one paper; BOOK and PARCH are other parchments; title font Black Chancery; copyright/credits are baked pixel text. INT_MENU.SCX (unused) lists a tenth entry "X Epilogue". CAST.SCX covers only the upper part, CFRAME.SCX is the full combat frame; FRAME.SCX's portrait slots are dark holes.
- Inventory icons: torch 84, lit torch 128; Ring of Prandur 6 (the original recolours it when lit); 130/131 slot outlines; 132-140 modifier marks.

## Open
- Travel and combat screens stretch the 56x45 heads into 53x44 slots (combat with offset {0, 7}); fix like the cast screen once DOSBox screenshots exist.
- Cast screen: "Choose a target" / spell name text, spell info on hover.
- Lit Ring of Prandur colour change (needs a screenshot of the original).
- GUI screens acting on press instead of release.
- Escape in dialogs, cutscenes, combat, town scenes.
- Book: end ornament can overlap long text; one crash when text overflowed to a 4th page.
- Remaining screens (INVENTOR, FRAME, ENCAMP, FULLMAP, CAST, CFRAME, PUZZLE, BOOK, ...); a screen-building script; retro look idea (`overrides/retro/`).
- Text speed preference (auto-advancing dialogs); combat hotkeys; U (use item).
