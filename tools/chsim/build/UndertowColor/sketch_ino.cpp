#include <Arduino.h>
#line 1 "/home/claude/ut/chgame/UndertowColor/UndertowColor.ino"
// Undertow Color: Undertow on the CHGame.
//
// The game itself is src/game/Undertow.cpp, copied from the FX game's
// Undertow.ino by chgame/tools/sync_game.py; src/compat/ gives it the parts of
// Arduboy2 and ArduboyFX it uses, on CHGame. This file stays empty of code
// (the Arduino builder then has nothing to rewrite).
//
// The SD card needs UNDERTOW.DAT and UNDERTOW.SAV at its root (chgame/sdcard/).
#include <CHGame.h>
#include <CHSdSave.h>

// Opened on its own (straight out of the zip, or moved into a new folder), the
// sketch has no game in it and the linker only says "undefined reference to
// setup". Say what's wrong instead.
#if !__has_include("src/game/Undertow.cpp")
#error "UndertowColor.ino is missing its src folder. Extract the whole zip first, then open UndertowColor/UndertowColor.ino from the extracted folder."
#endif
// The game retries a failed card read before starting the card again, which
// needs CHSdSave 0.6 (a failed read no longer stops the card; 8 clocks before each command). Say so if an
// older copy is installed in the Arduino libraries folder.
#if !defined(CHSDSAVE_VERSION) || CHSDSAVE_VERSION < 0x000600
#error "The CHSdSave library installed is older than 0.6.0. Replace Documents/Arduino/libraries/CHSdSave with the CHSdSave folder from this zip (chgame/libraries/CHSdSave), then build again."
#endif

