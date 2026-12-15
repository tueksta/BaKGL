# BaKGL on macOS: core notes

Current state, decisions, pitfalls and open questions only (no patch history: `git log` in the repo explains each change). Read this file in every BaKGL session, then only the topic files the task needs.

## Topic files (load when the task touches them)
- `claude/bakgl-graphics.md`: 3D view and shaders: HiDPI, shadows, Classic and Realistic sky, sun, moons, Timirianya, clouds, day/night, post effects (god rays, AO, grading, view margin), sprites, terrain colours, culling, performance, camera-relative model drawing, coordinates, ideas.
- `claude/bakgl-models.md`: 3D model overrides (sprites and zone models), glTF loader, scale and axes, the temple and its build scripts, rules and check scripts for models, trees.
- `claude/bakgl-gui.md`: screens, dialogs, input and fonts: Preferences/options, Escape and fades, amount dialog, saves, high-res fonts and screens, books, inventory, hotkeys, clicks on release, cast screen, screen geometry.
- `claude/bakgl-gameplay.md`: movement, collision, click reach, containers, combat, mouselook, hop and crouch, game rule findings, chapter 10 idea.
- `claude/bakgl-audio.md`: sound and music overrides, background sounds, frp.sx findings.
- `claude/bakgl-code-index-1-bak.md`, `-2-game-gui.md`: class/method index of upstream BaKGL; `-3-additions.md`: some later additions (incomplete). Load when looking for code.
- `claude/bak-manual.txt`: gameplay part of the original manual.

## Setup and rules
- Repo `~/BaKGL` (Andreas' iMac 2019, Intel, macOS 15, Radeon Pro 570X, 40 GB RAM; game window 2560x1600 = 8x 320x200). Changes come as `git format-patch` files: `git -C ~/BaKGL am ~/Downloads/<patch> && bakbuild && bakrun` (always `-C ~/BaKGL`). Andreas runs it; he says if he skips a patch.
- Patch numbers: running counter, never the same file name with new content. **Last patch: 0109.** Claude's mirror: `/home/claude/src/bakgl` (lost when the sandbox resets).
- `shaders/gen/` and `shaders/shader_binary_cache.hxx` are not tracked in his repo: never `git add` them; export with `git format-patch -1 --start-number NN -o <out> HEAD -- . ':!shaders/gen'`.
- Game data in `~/BaKGL/data`; `bakrun` = `( cd ~/BaKGL/data && ../build/main3d "$@" )`, `bakbuild` = cmake --build in build/. All programs land in `~/BaKGL/build/`. Dependencies via MacPorts (no Homebrew).
- Settings: the game reads one `config.json`: `--config`, else the start folder's (so **`~/BaKGL/data/config.json`**), else the BaK folder's. In-game settings (FovZoom, CameraPitch, NonRotatingMap, Mouselook, PhysicalAtmosphere) are saved there. `~/BaKGL/config.json` is the commented sample (never read): every new setting goes there with a comment and into `config.cpp` with the same default; tell Andreas the key for data/config.json. The reader accepts `//` comments, Python's json does not.
- Overrides folder: `~/BaKGL/data/overrides` (fonts, screens, `models/`, `sounds/`). Anything derived from game data (fonts, screens, models from originals, sounds) must not be distributed.
- Output of tools goes to /tmp or inside ~/BaKGL, never Desktop or home. Example file names in commands must not collide with existing files.
- Working style: ask if unsure; for bug fixes present diagnosis and plan and wait for the go-ahead; say before restarts are needed; say the strategy before big or uncertain efforts; senior quality (no duplicate code, tests where sensible, verify); build only main3d unless tested code changes; concise replies, nothing unchecked stated as fact; batch changes to save rounds.
- Mac: F5/F9 need fn (or "Use F1, F2 as standard function keys"). A Cmd+Shift+4 screenshot can leave a modifier "held" in glfwGetKey (macOS takes the release).
- DOSBox: his old 32-bit wrapper no longer runs; DOSBox Staging not set up. Screenshots of the original from the web version or YouTube.

## Tools
- Python venv on the Mac: `~/.venvs/bakgl` (Pillow, numpy, opencv-python).
- Images: `build/image_extractor -r data/krondor.001 -i data/krondor.rmf -o /tmp/bak-images` (all SCX/BMX as PNG); also `~/BaKGL/extracted/<NAME>.SCX`.
- Dialogs: `~/BaKGL/build/display_dialog <key> < /dev/null 2>&1 | grep -v -e SPAM -e "^DEBUG" | grep -A40 "Current:" | head -40`; branch text: `printf "<n>\n" | display_dialog <key> 2>&1 | LC_ALL=C awk '/>>>/{f=1} f&&/Text \[/{t=1} t{print} t&&/\]/{exit}'`.
- `display_req <FILE>.DAT`: widgets with raw and screen position (screen = raw + layout offset). `display_tbl Z01.TBL [model]`: model sizes, ranges per axis, points of one model. `list_sprites`: sprite names and pictures. `export_sounds`: see audio. `scripts/show_zone_palettes.py`.
- AddressSanitizer build: `cmake -S ~/BaKGL -B ~/BaKGL/build-asan -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address"`, build all targets, run from data/, delete afterwards.
- Claude's checks without a Mac: build in `/tmp/bakbuild` (`DONT_COMPILE_SHADERS=1`; on "No rule to make target lib/libADLMIDI.a" build `ADLMIDI_static OPNMIDI_static` first). Shaders with moderngl on EGL (resolve `#include` by hand; uniform arrays by base name; bind an empty cube to `cloudCache` or the sky is black). Real C++ GL code headless via EGL surfaceless + Mesa. glTF check with cgltf_validate. Blender via the `bpy` pip package. All lost when the sandbox resets.

## Findings
- Debug console (Cmd+D): SET_CHAPTER n, NEXT_CHAPTER, SHOW_TELEPORTS, DO_TELEPORT, SAVE_GAME, HELP.
- xBaK: an older open-source BaK engine, predecessor of BaKGL; much smaller than BaKGL, not used. The original (DOSBox) is the reference.

## Open (build, code)
- The CMake files miss the dependency of main3d/tests on libADLMIDI.a: building only main3d from scratch fails; parallel full builds can race.
- Shader check targets run on every build (could run only when shaders change).
- `see_norm.*.glsl` unused; `main3d.cpp` main() is long (upstream structure).
- Ideas: Detail setting for expensive effects; saves next to game data; SPELL.FNT overrides; CPU textures as bytes; `MaxFps` for >60 Hz; FluidSynth music.
