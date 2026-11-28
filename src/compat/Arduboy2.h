// Undertow on the CHGame: the slice of Arduboy2 the game uses, on CHGame's
// buttons, frame timer and 128x128 colour framebuffer.
//
// The game draws its 128x64 picture into the middle of the CHGame's screen
// (rows 32-95), black and paper, a pixel for a pixel: the first milestone of
// the port, the whole game as it is, before the colour art replaces it.
#pragma once
#include <CHGame.h>
#if __has_include(<avr/pgmspace.h>)
#include <avr/pgmspace.h>                       // the board's core
#else                                           // the simulator: flash is just memory
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif

#define __uint24 uint32_t
#define ARDUBOY_NO_USB
#define EEPROM_STORAGE_SPACE_START 16
#define BLACK 0
#define WHITE 1
#define INVERT 2
#define CLEAR_BUFFER true
#define RED_LED 0
#define GREEN_LED 1
#define BLUE_LED 2
#define RGB_ON 1
#define RGB_OFF 0

namespace port {
const int GAME_Y = 32;                          // where the 128x64 picture sits on the 128x128 screen
void boot();
void present(bool clear);
void poll();                                    // sound, called as often as the loop spins
bool audioOn();
void setAudio(bool on);
}

struct Arduboy2Audio {
    void begin() {}
    void on() { port::setAudio(true); }
    void off() { port::setAudio(false); }
    bool enabled() { return port::audioOn(); }
    void saveOnOff() {}
};

class Arduboy2Base {
public:
    Arduboy2Audio audio;
    uint16_t frameCount = 0;

    void boot() { port::boot(); }
    void display() { port::present(false); }
    void display(bool clear) { port::present(clear); }
    void setFrameRate(uint8_t fps) { chgame.setFrameRate(fps); }
    bool nextFrame() {
        port::poll();
        if (!chgame.nextFrame()) return false;
        frameCount++;
        return true;
    }
    void pollButtons() { chgame.pollButtons(); }
    bool pressed(uint8_t b) { return chgame.pressed(b); }
    bool justPressed(uint8_t b) { return chgame.justPressed(b); }
    uint8_t buttonsState() { return chgame.buttons(); }
    void waitNoButtons() { do { port::poll(); chgame.pollButtons(); } while (chgame.buttons()); }
    unsigned long generateRandomSeed() { return micros() * 2654435761u ^ (unsigned long)chgame.buttons() << 16; }
    void digitalWriteRGB(uint8_t, uint8_t) {}

    // Drawing, clipped to the game's 128x64 as the Arduboy's buffer clips it.
    static void drawPixel(int16_t x, int16_t y, uint8_t c = WHITE) {
        if ((uint16_t)x >= 128 || (uint16_t)y >= 64) return;
        if (c == INVERT) c = gfx_getPixel(x, y + port::GAME_Y) == INK_IX ? WHITE : BLACK;
        gfx_pixel(x, y + port::GAME_Y, c ? PAPER_IX : INK_IX);
    }
    static void fillRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t c = WHITE) {
        int16_t x1 = x + w, y1 = y + h;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x1 > 128) x1 = 128;
        if (y1 > 64) y1 = 64;
        if (x >= x1 || y >= y1) return;
        if (c == INVERT) { for (int16_t j = y; j < y1; j++) for (int16_t i = x; i < x1; i++) drawPixel(i, j, INVERT); return; }
        gfx_fillRect(x, y + port::GAME_Y, x1 - x, y1 - y, c ? PAPER_IX : INK_IX);
    }
    static void drawFastHLine(int16_t x, int16_t y, uint8_t w, uint8_t c = WHITE) { fillRect(x, y, w, 1, c); }
    static void drawFastVLine(int16_t x, int16_t y, uint8_t h, uint8_t c = WHITE) { fillRect(x, y, 1, h, c); }
    static void drawRect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t c = WHITE) {
        drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c);
        drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c);
    }

    // The palette slots the 1-bit picture uses (set up by port::boot()).
    static const uint8_t INK_IX = 0, PAPER_IX = 1;
};
