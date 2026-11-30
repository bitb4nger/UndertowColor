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

![The title, chapter cards, victory, defeat, the record and the box art](docs/screens.png)

## Controls

| Button | On the map |
|---|---|
| A | select a unit, confirm; on an empty square, the game menu |
| B | back; tap for the next hero who hasn't moved, hold for the whole map |
| START | the game menu (end turn, suspend, army, sound...); START again closes it. Held 3 s it goes back to the SD menu |
| SELECT | the whole map, until SELECT or B |

START also works as A on the title screen and the chapter cards.

## The painted screens and the box art

The title, the 29 chapter cards and the victory, defeat and record pages are
painted by `tools/color/screens.py` (numpy and Pillow), which writes
`tools/color/pages.bin` and previews in `tools/color/out/`. To put them on a
card's `UNDERTOW.DAT` (plain Python 3, nothing to install; it keeps a `.bak`):

    python tools/color/patch_dat.py E:\UNDERTOW.DAT

The box art for the SD menu is `docs/cart.png` (drawn by `tools/cart.py`).
The `.CHG` the Arduino IDE writes has no picture, so add it:

    python tools/add_boxart.py E:\GAMES\UNDERTOW.CHG

`chgame.json` holds the title, author and buttons for `chgame export`.

## Layout

| Path | What's there |
|---|---|
| `UndertowColor.ino` | sketch entry point and build checks |
| `src/game/` | the shared Undertow game code, story and sound |
| `src/compat/` | Arduboy2 / ArduboyFX compatibility layer for CHGame |
| `src/color/` | color rendering, screens and asset packing |
| `tools/color/` | the painted screens: `screens.py`, `paint.py`, `fonts.py`, `pages.bin`, `patch_dat.py` |
| `tools/cart.py`, `tools/add_boxart.py`, `docs/cart.*` | the SD menu's box art |
| `tools/chsim/host/` | PC simulator support files |
