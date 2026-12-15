# BaKGL: sound and music

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, findings.

## Current state
- Override: sound or music N is loaded from `<overrides>/sounds/N.ogg|.flac|.wav|.mp3` if present (`AudioManager::LoadSound`). Andreas uses his own bird WAVs for 52 to 54.
- Background sounds (`BAK::BackgroundSounds`): the original's chances, checked at a fixed rate; config Audio `BackgroundSoundInterval` (6 s average between daytime sounds), `BackgroundSoundGap` (5 s before the same sound again; different sounds may overlap).
- Tool `export_sounds <folder> [numbers]`: lists variants with length and loudness, saves .mid, an ADLMIDI rendering (.wav) and sampled variants.

## Findings
- frp.sx entries have variants per sound device (codes 0, 7, 12, 18); BaKGL plays variant 0. Birds 52/53/54 are MIDI only, 1.1-1.4 s, very quiet (54 variant 0 almost silent).
- Background chances: outdoor 1/110 per check (52-54 by day, night 0x33/0x5A, zone 2 gulls 0x85), underground 1/384 (sound 3); none in chapter 8 and zone 6.
- Music is MIDI; `MidiPlayer` ADLMIDI (default, OPL3), OPNMIDI; FluidSynth not compiled in.
