# ppt2-player

Frame-exact TAS playback for Puyo Puyo Tetris 2 (Steam), offline 1P Ultra.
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

- Line 1: 31-bit RNG state (hex) before the first bag shuffle. Pieces are consecutive 7-bags from it.
- Then one line per frame: `_` none, `<` `>` move, `D` hard drop, `v` soft drop, `L` `R` rotate
  CCW/CW, `H` hold. Combinations like `<R` are allowed; `_ 7` repeats a line.
- Line *n* is the input for the frame in which the Ultra clock becomes *n*. First input at clock 6.

`examples/ops_test.tas` uses every input type.

## Notes

- At Ultra start the DLL sets the piece queue and RNG from the TAS seed, and stops if they ever differ.
- The game still saves the TAS result locally. Back up `data.bin` and `datachk.bin` in
  `%LOCALAPPDATA%\PuyoPuyoTetris2\<SteamID>\` before playing and restore them afterwards.
