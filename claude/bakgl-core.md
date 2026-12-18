# BaKGL on macOS: core notes

Current state, decisions, pitfalls and open questions only (no patch history: `git log` explains each change). Read this file in every BaKGL session, then only the topic files the task needs.

## Topic files
- `claude/bakgl-graphics.md`: 3D view and shaders: passes, AO, hills/mountains/waterfalls detail, roads, water, shadows, sky, clouds, culling, performance, coordinates.
- `claude/bakgl-models.md`: 3D model overrides, glTF loader, temple, trees.
- `claude/bakgl-gui.md`: screens, dialogs, input, fonts, inventory.
- `claude/bakgl-gameplay.md`: movement, collision (bridges, banks), clicks, containers, combat.
- `claude/bakgl-audio.md`: sound and music.
- `claude/bakgl-code-index-1-bak.md`, `-2-game-gui.md`, `-3-additions.md` (incomplete): class index. `claude/bak-manual.txt`: the original manual.

## Setup and rules
- Repo `~/BaKGL` (iMac 2019, Intel, macOS 15, Radeon Pro 570X 4 GB; window 2560x1600). Patches: `git -C ~/BaKGL am ~/Downloads/<patch> && bakbuild && bakrun`; Andreas runs it.
- Patch numbers: running counter, never a file name reused. **Last patch: 0175.** Claude's mirror `/home/claude/src/bakgl`, build `/tmp/bakbuild` (lost on reset).
- Never `git add` `shaders/gen/` or `shaders/shader_binary_cache.hxx` (add files by name). Export: `git format-patch -1 --start-number NN -o <out> HEAD`.
- Game data `~/BaKGL/data`; `bakrun` runs `../build/main3d` there; `bakbuild` = cmake --build. Extracted data: `/tmp/bak-data/` on the Mac (Andreas: never search his disk, ask). MacPorts, no Homebrew.
- Settings: `~/BaKGL/data/config.json` is read; `~/BaKGL/config.json` is the commented sample: a new setting goes there with a comment and into `config.cpp` with the same default.
- Overrides `~/BaKGL/data/overrides`. Anything derived from game data must not be distributed; patches contain only code.
- Tool output to /tmp or inside ~/BaKGL, never Desktop or home; example file names must not collide.
- Working style: ask if unsure; bug fixes: diagnosis and plan first, wait for the go-ahead; say before restarts; strategy before big or uncertain efforts; senior quality (no duplicate code, tests, verify, a test should fail without the fix); concise, nothing unchecked stated; batch changes; cost-conscious. When reading code doesn't find a bug, a diagnostic log patch beats guessing.
- Mac: F5/F9 need fn. A Cmd+Shift+4 screenshot can leave a modifier "held" in glfwGetKey.
- DOSBox: his wrapper no longer runs; screenshots of the original from the web version or YouTube.

## Tools
- Mac venv `~/.venvs/bakgl` (Pillow, numpy, opencv).
- Unpack data: `~/BaKGL/build/extractor -r ~/BaKGL/data/krondor.001 -i ~/BaKGL/data/krondor.rmf -o /tmp/bak-data`. Zone table `Znn.TBL` (models, entity types), tiles `Tzzxxyy.WLD` (placed items). Images: `build/image_extractor`.
- `display_dialog`, `display_req`, `display_tbl`, `list_sprites`, `export_sounds`, `scripts/show_zone_palettes.py`.
- Sandbox checks: build with `DONT_COMPILE_SHADERS=1`; after a reconfigure build `ADLMIDI_static OPNMIDI_static` first. Small analysis programs link like `display_tbl` (its link.txt minus the MIDI libs, plus graphics/bak/com libs). Shaders with moderngl on EGL (`/tmp/atmo/harness.py`; depth textures need `compare_func=''`). Blender via `bpy`.
- Debug console (Cmd+D): SET_CHAPTER, NEXT_CHAPTER, SHOW_TELEPORTS, DO_TELEPORT, `GO_TO_TILE zone x y` (middle of a world tile), SAVE_GAME, HELP.

## Findings
- Zones: Z01 green start, Z02 coast (open sea), Z05 chapter 5 green Northwarden, Z06 ice (Ragiam valley; roads around world tiles 10..21, 10..17; `GO_TO_TILE 6 19 15`; past the river a dialogue blocks), Z07 bridges and waterfalls, Z09 Timirianya (open sea).
- Tile model names `t0ZXXYY`: world tile = (XX+10, YY+10). Tile = 64000 game units.
- Entity types: EXTERIOR 1 (t tiles), BRIDGE 2, INTERIOR 3 (r tiles), HILL 4 (incl. waterfalls), LANDSCAPE 38.
- xBaK: older smaller engine, not used. The original is the reference.

## Open (build, code)
- CMake misses main3d's dependency on libADLMIDI.a; shader checks run on every build.
- `WallMap`/`MapCells` in `game/waterMap.hpp` could get their own header; `main3d.cpp` main() is long.
- Ideas: detail setting for expensive effects; `MaxFps` for >60 Hz; FluidSynth music; a generated-world prototype for Z06 (discussed, undecided); walking on low hills while high ones block.
