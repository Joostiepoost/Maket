# TinySoundFont

`tsf.h` is TinySoundFont by Bernhard Schelling (based on SFZero by Steve Folta): a player of SoundFont 2 files in one source file, under the MIT licence (`LICENSE`, beside this file).

- Taken unchanged on 9 Dec 2026 from https://github.com/schellingb/TinySoundFont (commit `a3621a1`).
- Maket uses it in `Source/Engine/Soundfont.cpp`: every sounding note has its own small player, all sharing the samples of the loaded file, so that each note can have its exact pitch, its glide, its own level curve and its own filter.
- What it does not do: SoundFont modulators, reverb and chorus, and compressed files (.sf3).
