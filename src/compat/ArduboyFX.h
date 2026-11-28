// Undertow on the CHGame: the slice of ArduboyFX the game uses. The FX chip's
// data (fxdata-data.bin) is the file UNDERTOW.DAT on the SD card, read through
// a two-block cache; the bitmaps are drawn from it as the FX library draws them.
// The FX save block is not here: the game's save mirror goes to the SD card's
// UNDERTOW.SAV instead (see Port.cpp and tools/sync_game.py).
#pragma once
#include "Arduboy2.h"

constexpr uint8_t dbmNormal = 0x00, dbmMasked = 0x10;

namespace port {
bool fxBegin();
uint8_t fxByte(uint32_t addr);
void fxRead(uint32_t addr, uint8_t *dst, uint32_t n);
void fxDrawBitmap(int16_t x, int16_t y, uint32_t addr, uint8_t frame, uint8_t mode);
}

struct FX {
    static void begin(uint16_t) { port::fxBegin(); }
    static void begin(uint16_t, uint16_t) { port::fxBegin(); }
    static uint8_t readIndexedUInt8(uint32_t a, uint8_t i) { return port::fxByte(a + i); }
    static uint16_t readIndexedUInt16(uint32_t a, uint8_t i) {
        a += (uint32_t)i * 2;
        return (uint16_t)(port::fxByte(a) << 8 | port::fxByte(a + 1));
    }
    static uint32_t readIndexedUInt24(uint32_t a, uint8_t i) {
        a += (uint32_t)i * 3;
        return (uint32_t)port::fxByte(a) << 16 | (uint32_t)port::fxByte(a + 1) << 8 | port::fxByte(a + 2);
    }
    static void readDataBytes(uint32_t a, uint8_t *buf, size_t n) { port::fxRead(a, buf, n); }
    static void drawBitmap(int16_t x, int16_t y, uint32_t addr, uint8_t frame, uint8_t mode) { port::fxDrawBitmap(x, y, addr, frame, mode); }
    static void display(bool clear) { port::present(clear); }
};
