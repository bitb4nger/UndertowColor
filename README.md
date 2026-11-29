# Undertow Color

A port of [Undertow](https://github.com/bitb4nger/Undertow), my Arduboy FX
tactics game, to the CHGame's color screen.

The game logic is shared with the Arduboy version: `src/game/Undertow.cpp` is
copied from the FX game's `Undertow.ino`, and `src/compat/` supplies the parts
of the Arduboy2 and ArduboyFX libraries it uses. `src/color/` is the new color
renderer and screens. `UndertowColor.ino` holds no code of its own.

## Building

1. Keep the folder named `UndertowColor` (the Arduino IDE needs it to match
   `UndertowColor.ino`), and keep the `src/` folder next to it.
2. Install the CHGame board package and the **CHSdSave** library, version
   0.6.0 or newer.
3. Open `UndertowColor.ino`, select the CHGame board
   (`CHGame:ch32v:rev0`), and upload.

The SD card needs `UNDERTOW.DAT` and `UNDERTOW.SAV` at its root.

## Layout

| Path | What's there |
|---|---|
| `UndertowColor.ino` | sketch entry point and build checks |
| `src/game/` | the shared Undertow game code, story and sound |
| `src/compat/` | Arduboy2 / ArduboyFX compatibility layer for CHGame |
| `src/color/` | color rendering, screens and asset packing |
| `tools/chsim/host/` | PC simulator support files |
