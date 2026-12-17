# ppt2-player

TAS playback for Puyo Puyo Tetris 2 (Steam), offline 1P Ultra.
A DLL injected into the game hooks `XInputGetState` and returns the TAS input for each game frame.

## Requirements

- Steam `PuyoPuyoTetris2.exe` with SHA-256
  `02b556b57be7c2cc77a8b76a7c4b0ae64ef762fb55c9e2ab62e327c658cdbb86` (addresses are build-specific).
- Default controller button mapping.
- MinGW-w64 `g++` to build.

## Usage

1. `build.cmd` → `ppt2_tas_player.dll`, `inject.exe`
2. Copy the TAS file to `%TEMP%\ppt2_tas_movie.tas`.
3. Start PPT2 and stay on the title screen.
4. `inject.exe <PID> <full path to ppt2_tas_player.dll>` (once per game launch)
5. Start a new offline 1P Ultra and do not touch the controller.

Result log: `%TEMP%\ppt2_tas_player.log`

## TAS file format

- Line 1 must contain a 31-bit hexadecimal replay seed with a version prefix, e.g. `PPT2-SOLO-V1:08DBC194`. Old raw-state movies are rejected.
- Then one line per frame: `_` none, `<` `>` move, `D` hard drop, `v` soft drop, `L` `R` rotate
  CCW/CW, `H` hold. Combinations like `<R` are allowed; `_ 7` repeats a line.
- The first expanded input after the header applies at clock 1. The example starts with five idle frames.

`examples/ops_test.tas` is an input-format example. End-to-end playback on this seed is unverified.

## Notes

- At Ultra start the DLL sets the piece queue and RNG from the TAS seed, and stops if they ever differ.
- The game still saves the TAS result locally. Back up `data.bin` and `datachk.bin` in
  `%LOCALAPPDATA%\PuyoPuyoTetris2\<SteamID>\` before playing and restore them afterwards.

## RNG verification

The player advances the replay seed by 1,973 draws before building the first two bags. It advances another 50 draws after these bags to obtain the player state at draw 2,037. Each refill then uses seven draws. The DLL writes the queue and player state at startup. It does not reproduce menu timing or set the saved replay metadata.

Run `g++ -std=c++20 tests.cpp -o tests` and run the resulting executable from this directory. The test checks a recorded solo replay, bag refills, and rejection of the old file format. Rebuild the DLL with `build.cmd` before playback.
