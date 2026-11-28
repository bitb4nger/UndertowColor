// Undertow Color: drawing from the colour pack on the card into CHGfx's
// 4 bpp framebuffer. Everything streams through port::'s block cache, so the
// rule is CHSd's: draw (and so read the card) only between frames --
// port::present() flushes blocking, which keeps that true.
#pragma once
#include <stdint.h>
#include "pack.h"

namespace port {
uint8_t fxByte(uint32_t a);
void fxRead(uint32_t a, uint8_t *dst, uint32_t n);
void fxStream(uint32_t a, uint8_t n, void (*fn)(const uint8_t *, uint8_t));
}

namespace uc {

// span sprites (pack.h's SPR_ groups): drawn row by row as they stream in
void sprite(uint16_t i, int x, int y, const uint8_t *remap = nullptr, bool flip = false);
uint8_t spriteW(uint16_t i);
uint8_t spriteH(uint16_t i);

// an opaque picture of the pack: (sx, sy) its corner, w x h of it to (x, y)
void image(uint32_t off, int x, int y, int w, int h);   // rows w/2 bytes, back to back
inline void page(uint32_t off) { image(off, 0, 0, 128, 128); }   // a whole 128x128 screen

// the woodcut 3x5 font
int glyph(int x, int y, char ch, uint8_t c);
int glyphX(int x, int y, char ch, uint8_t c, uint8_t scale);
int text(int x, int y, const char *s, uint8_t c);
int textS(int x, int y, const char *s, uint8_t c);                       // with an ink shadow
int textSX(int x, int y, const char *s, uint8_t c, uint8_t scale);        // ...scaled
int textW(const char *s);
int textWX(const char *s, uint8_t scale);
int textR(int xr, int y, const char *s, uint8_t c);                       // right-aligned, shadowed
int textC(int cx, int y, const char *s, uint8_t c);                       // centred, shadowed
int textCX(int cx, int y, const char *s, uint8_t c, uint8_t scale);
const char *nstr(uint16_t v);
int numS(int x, int y, uint16_t v, uint8_t c);
int numR(int xr, int y, uint16_t v, uint8_t c);

// the woodwork
void plank(int x, int y, int w, int h, uint8_t col = C_EARTH, uint8_t lit = C_SAND);
void card(int x, int y, int w, int h, bool sel, uint8_t body = C_NAVY, uint8_t edge = C_SLATE);
void hpBar(int x, int y, int w, int hp, int mx, uint8_t col = C_MEADOW);
void notchBar(int x, int y, int w, int hp, int mx, bool flash);           // the battle panel's, notched every 5
void cursor(int x, int y, uint8_t phase);
void spark(int x, int y, uint8_t r, uint8_t t);
void ring(int cx, int cy, uint8_t r, uint8_t c);
void chevron(int x, int y, uint32_t frame);                                // the blinking "next"

}  // namespace uc
