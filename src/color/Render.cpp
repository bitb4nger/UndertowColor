// Undertow Color: see Render.h.
#include <CHGame.h>
#include <string.h>
#include "Render.h"

namespace uc {

static const uint8_t *const font = UC_FONT;   // ' '..'Z': width, then three column bytes (bit 0 the top)

// ---- span sprites ------------------------------------------------------------------------
static uint32_t sprAt(uint16_t i) {
    uint8_t b[4];
    port::fxRead(UC_BASE + UC_SPRITES + 4u * i, b, 4);
    uint32_t o = b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    return o ? UC_BASE + o : 0;
}
uint8_t spriteW(uint16_t i) { uint32_t a = sprAt(i); return a ? port::fxByte(a) : 0; }
uint8_t spriteH(uint16_t i) { uint32_t a = sprAt(i); return a ? port::fxByte(a + 1) : 0; }

void sprite(uint16_t i, int x, int y, const uint8_t *remap, bool flip) {
    uint32_t a = sprAt(i);
    if (!a) return;
    uint8_t hd[2];
    port::fxRead(a, hd, 2);
    uint8_t w = hd[0], h = hd[1];
    a += 2;
    // a row is at most 1 + w bytes (one run a pixel); read each into a small buffer
    static uint8_t row[1 + 128];
    for (int j = 0; j < h; j++) {
        uint8_t n = port::fxByte(a);
        port::fxRead(a + 1, row, n);
        a += 1 + n;
        int yy = y + j;
        if (yy < 0 || yy >= GFX_H) continue;
        int px = 0;
        for (uint8_t k = 0; k < n; k++) {
            uint8_t v = row[k], len = (v >> 4) + 1, c = v & 15;
            if (c != 15) {
                uint8_t col = remap ? remap[c] : c;
                int sx = flip ? x + w - px - len : x + px;
                gfx_hline(sx, yy, len, col);
            }
            px += len;
        }
    }
}

// ---- opaque pictures -------------------------------------------------------------------
// A whole image, rows w/2 bytes back to back: streamed from the card, a row
// gathered at a time (they can straddle blocks) and blitted.
static uint8_t imRow[64], imW, imN;
static int imX, imY0, imY;
static uint16_t imSkip0, imSkip, imLeft0, imLeft;
static void imBlock(const uint8_t *b, uint8_t i) {
    if (!i) { imSkip = imSkip0; imLeft = imLeft0; imN = 0; imY = imY0; }   // (again from the top after a broken stream)
    for (uint16_t k = imSkip; k < 512 && imLeft; k++, imLeft--) {
        imRow[imN++] = b[k];
        if (imN == imW) { gfx_blit(imRow, imX, imY++, imW * 2, 1, -1); imN = 0; }
    }
    imSkip = 0;
}
void image(uint32_t off, int x, int y, int w, int h) {
    uint32_t a = UC_BASE + off;
    imW = w >> 1; imX = x; imY0 = y;
    imSkip0 = a & 511; imLeft0 = imW * h;
    port::fxStream(a & ~511u, (imSkip0 + imLeft0 + 511) >> 9, imBlock);
}

// ---- text ----------------------------------------------------------------------------------
int glyphX(int x, int y, char ch, uint8_t c, uint8_t scale) {
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 32 || ch > 90) ch = '?';
    const uint8_t *g = font + (ch - 32) * 4;
    for (uint8_t i = 0; i < g[0]; i++)
        for (uint8_t j = 0; j < 5; j++)
            if (g[1 + i] & (1 << j)) gfx_fillRect(x + i * scale, y + j * scale, scale, scale, c);
    return x + (g[0] + 1) * scale;
}
int glyph(int x, int y, char ch, uint8_t c) { return glyphX(x, y, ch, c, 1); }
static int textX(int x, int y, const char *s, uint8_t c, uint8_t scale) {
    for (; *s; s++) if (*s != '\n') x = glyphX(x, y, *s, c, scale);
    return x;
}
int text(int x, int y, const char *s, uint8_t c) { return textX(x, y, s, c, 1); }
int textSX(int x, int y, const char *s, uint8_t c, uint8_t scale) {
    textX(x + scale, y + scale, s, C_INK, scale);
    return textX(x, y, s, c, scale);
}
int textS(int x, int y, const char *s, uint8_t c) { return textSX(x, y, s, c, 1); }
int textWX(const char *s, uint8_t scale) {
    int w = 0;
    for (; *s; s++) {
        char ch = *s;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 90) ch = '?';
        w += (font[(ch - 32) * 4] + 1) * scale;
    }
    return w ? w - scale : 0;
}
int textW(const char *s) { return textWX(s, 1); }
int textR(int xr, int y, const char *s, uint8_t c) { return textS(xr - textW(s), y, s, c); }
int textCX(int cx, int y, const char *s, uint8_t c, uint8_t scale) { return textSX(cx - textWX(s, scale) / 2, y, s, c, scale); }
int textC(int cx, int y, const char *s, uint8_t c) { return textCX(cx, y, s, c, 1); }

static char numBuf[7];
const char *nstr(uint16_t v) {
    char *p = numBuf + 6; *p = 0;
    do { *--p = '0' + v % 10; v /= 10; } while (v);
    return p;
}
int numS(int x, int y, uint16_t v, uint8_t c) { return textS(x, y, nstr(v), c); }
int numR(int xr, int y, uint16_t v, uint8_t c) { return textR(xr, y, nstr(v), c); }

// ---- woodwork ------------------------------------------------------------------------------
void plank(int x, int y, int w, int h, uint8_t col, uint8_t lit) {
    gfx_fillRect(x, y, w, h, col);
    gfx_hline(x + 1, y, w - 2, lit);
    gfx_hline(x + 1, y + h - 1, w - 2, C_INK);
    gfx_vline(x, y + 1, h - 2, C_INK);
    gfx_vline(x + w - 1, y + 1, h - 2, C_INK);
    if (h <= 9)
        for (int k = x + 3; k < x + w - 3; k += 7) gfx_pixel(k, y + h / 2, C_INK);   // grain
}

void card(int x, int y, int w, int h, bool sel, uint8_t body, uint8_t edge) {
    gfx_fillRect(x, y, w, h, body);
    gfx_rect(x, y, w, h, sel ? C_GOLD : edge);
    if (sel) { gfx_rect(x - 1, y - 1, w + 2, h + 2, C_INK); gfx_hline(x + 1, y + 1, w - 2, C_PAPER); }
}

void hpBar(int x, int y, int w, int hp, int mx, uint8_t col) {
    if (mx < 1) mx = 1;
    if (hp < 0) hp = 0;
    int f = ((w - 2) * hp + mx / 2) / mx;
    gfx_fillRect(x, y, w, 4, C_INK);
    gfx_fillRect(x + 1, y + 1, w - 2, 2, C_SLATE);
    gfx_fillRect(x + 1, y + 1, f, 2, col);
    gfx_hline(x + 1, y + 1, f, col == C_MEADOW ? C_PAPER : C_GOLD);
    for (int k = x + 1; k < x + w - 1; k += 5) gfx_pixel(k, y + 2, C_INK);
}

void notchBar(int x, int y, int w, int hp, int mx, bool flash) {
    if (mx < 1) mx = 1;
    if (hp < 0) hp = 0;
    int f = (w * hp + mx / 2) / mx;
    uint8_t col = hp * 2 > mx ? C_MEADOW : hp * 4 > mx ? C_GOLD : C_CRIMSON;
    if (flash) col = C_PAPER;
    gfx_fillRect(x - 1, y, w + 2, 7, C_INK);
    for (int xx = x; xx < x + w; xx++) {
        bool on = xx < x + f;
        gfx_pixel(xx, y + 1, on ? (col != C_PAPER ? C_PAPER : C_GOLD) : C_SLATE);
        for (int yy = y + 2; yy < y + 5; yy++) gfx_pixel(xx, yy, on ? col : ((xx + yy) & 1 ? C_SLATE : C_INK));
    }
    for (int k = 5; k < mx; k += 5) gfx_vline(x + (w * k + mx / 2) / mx, y + 1, 5, C_INK);   // a notch every 5 HP
}

void cursor(int x, int y, uint8_t o) {
    static const int8_t C[4][4] = {{-1, -1, 1, 1}, {8, -1, -1, 1}, {-1, 8, 1, -1}, {8, 8, -1, -1}};
    for (uint8_t k = 0; k < 4; k++) {
        int a = x + C[k][0] + (C[k][2] < 0 ? o : -o), b = y + C[k][1] + (C[k][3] < 0 ? o : -o);
        int sx = C[k][2], sy = C[k][3];
        for (int i = 0; i < 3; i++) { gfx_pixel(a + sx * i, b, C_GOLD); gfx_pixel(a, b + sy * i, C_GOLD); }
        gfx_pixel(a + sx * 3, b, C_INK); gfx_pixel(a, b + sy * 3, C_INK);
    }
}

void spark(int x, int y, uint8_t r, uint8_t t) {
    static const int8_t D[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    for (uint8_t k = 0; k < 8; k++) {
        uint8_t L = (k + (t >> 1)) & 1 ? r * 3 / 5 : r;
        for (uint8_t s = 1; s <= L; s++) gfx_pixel(x + D[k][0] * s, y + D[k][1] * s, s > 1 ? C_GOLD : C_PAPER);
    }
    gfx_pixel(x, y, C_PAPER);
    if (r > 3) { gfx_pixel(x + 1, y, C_PAPER); gfx_pixel(x - 1, y, C_PAPER); gfx_pixel(x, y + 1, C_PAPER); gfx_pixel(x, y - 1, C_PAPER); }
}

void ring(int cx, int cy, uint8_t r, uint8_t c) {
    static const int8_t Q[4][2] = {{16, 0}, {15, 6}, {11, 11}, {6, 15}};   // a quadrant of 16 points
    for (uint8_t k = 0; k < 16; k++) {
        int a = Q[k & 3][0], b = Q[k & 3][1];
        int dx = (k & 4) ? -b : a, dy = (k & 4) ? a : b;
        if (k & 8) { dx = -dx; dy = -dy; }
        int x = cx + dx * r / 16, y = cy + dy * r / 16;
        gfx_pixel(x + 1, y + 1, C_INK); gfx_pixel(x, y, c);
    }
}

void chevron(int x, int y, uint32_t frame) {
    if (!(frame & 16)) return;
    gfx_hline(x, y, 5, C_GOLD); gfx_hline(x + 1, y + 1, 3, C_GOLD); gfx_pixel(x + 2, y + 2, C_GOLD);
}

}  // namespace uc
