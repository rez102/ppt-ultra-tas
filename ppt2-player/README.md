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

- Line 1: `PPT2-SOLO-V1:` followed by the 31-bit replay seed in hexadecimal, e.g. `PPT2-SOLO-V1:08DBC194`.
- Each subsequent line gives the input for one frame, starting at frame 1 of the Ultra timer.
- `_` no input, `<` / `>` left / right, `D` hard drop, `V` soft drop, `L` / `R` counterclockwise / clockwise rotation, `H` hold.
- Combine inputs on the same line (`<R`) or add a frame count (`_ 7` for seven idle frames).

See [ops_test.tas](examples/ops_test.tas) for a format example. Full playback of this example is unverified.

## Notes

- The player initializes the piece queue and random number generator from the replay seed when Ultra starts. Playback stops if either falls out of sync.
- The game saves results locally. Back up `data.bin` and `datachk.bin` in
  `%LOCALAPPDATA%\PuyoPuyoTetris2\<SteamID>\` before playing and restore them afterwards.
