// Undertow on the CHGame: what the compat headers promise.
//
//   screen   src/color/ draws every screen in colour into CHGfx's framebuffer;
//            present() sends the frame with a *blocking* flush. Nothing else
//            then uses SPI1, so the game may read the card at any moment of a
//            frame, as it read the FX chip.
//   FX data  UNDERTOW.DAT on the card (a copy of fxdata/fxdata-data.bin): its
//            blocks found once with CHSdSave's FAT code (card::), then read
//            through a cache of three 512-byte blocks, two of them in CHGfx's
//            chunk scratch, which only a flush uses; present() drops those.
//   saves    the game's EEPROM is 512 bytes of RAM; its save mirror stores the
//            save (373 bytes) in the record (slot 0-2) chosen on the title, as
//            kind 0 of UNDERTOW.SAV. A suspend (the map menu) saves every
//            global of the game and ee[] as kinds 1-3 of the same record.
//   sound    sfx.h's sequences, note by note, through audio::note().
#include <CHGame.h>
#if defined(USE_CHGAME_USB_CDC) && !defined(CHSIM)
#error "Undertow Color needs Tools > USB > Upload only (no Serial): the default USB Serial costs 0.7 KB it does not have"
#endif
#include <CHSdSave.h>
#ifdef CHSIM
#include <SdSpi.h>    // the simulator's card stand-in, which card:: reads through there (CHSd is not in the board build)
#endif
#include <string.h>
#include "Arduboy2.h"
#include "ArduboyFX.h"
#include "eeprom.h"
#include "Tones.h"
#include "../color/pack.h"
#include "../color/Render.h"

namespace port {

uint8_t ee[EE_SIZE];
static const uint8_t SLOTS_N = 3, KINDS = 4, KIND_CHAPTER = 0, DATA_VERSION = 1, SUSP_VERSION = 2;
void soundTick();

// ---- palette: the colour pack's 16 (pack.h) ---------------------------------------------
static void palette() { gfx_setPalette(UC_PALETTE, 16); }

// ---- frames to the panel: CHGfx's flush ----------------------------------------------
// (Port 1.1 sent them the SD menu's way, polled, while the card was being lost
// at every frame. The card driver was at fault, not the frames: with
// Filmote's, his sketch and tests/DriverAB* read the card between CHGfx's DMA
// frames.) Blocking: when it returns, SPI1 and the chunk scratch are free for
// the card.
static void show() {
    gfx_flush();
    gfx_wait();
}

static const char *saveNote = "";
extern audio::Effect sndFx[3];                  // the sound's effects table (below, by soundTick)
static bool silent;                             // DOWN held at power-on: the sound never starts (a test)
static const char *build = "COLOR 2.1";
// A message on its own screen (the card, before the colour pack can be read).
static void message(const char *a, const char *b, const char *c, uint8_t col) {
    gfx_clear(C_INK);
    gfx_fillRect(0, 0, 128, 22, C_NAVY); gfx_hline(0, 22, 128, C_EARTH);
    uc::textCX(64, 6, "UNDERTOW", C_PAPER, 2);
    uc::textC(64, 50, a, col);
    uc::textC(64, 62, b, C_PAPER);
    uc::textC(64, 84, c, C_GOLD);
    uc::textC(64, 116, build, C_SLATE);
}

// ---- the FX data on the card ----------------------------------------------------------
static const uint8_t MAX_RUNS = 8;
static card::Run runs[MAX_RUNS];
static uint8_t nRuns;
static uint32_t dataSize;
// Three blocks, least recently used out: two in CHGfx's chunk scratch (free
// RAM, but a flush writes over them, so present() drops them) and one of our
// own that stays from frame to frame. Measured in the simulator over a turn of
// chapter 1: about 6-10 card reads a frame, 11 at most (two blocks: 13, 32 at
// most; more kept blocks gain little -- the rest is the big art streaming by).
static const uint8_t SLOTS = 3;
static int32_t tag[SLOTS] = {-1, -1, -1};
static uint8_t kept[(SLOTS - 2) * 512];
static uint8_t age[SLOTS], clock_;
static void dropCache() { tag[0] = tag[1] = -1; }    // the scratch slots: a flush has used them

static uint32_t lbaOf(uint32_t k) {
    for (uint8_t i = 0; i < nRuns; i++) {
        if (k < runs[i].blocks) return runs[i].lba + k;
        k -= runs[i].blocks;
    }
    return 0;
}

// What the card is doing, shown on the bottom line once a second while the
// port is being tried on hardware: card reads a second, reads that failed the
// first time (ERR), of those the ones only a restart of the card got back
// (RS), reads lost (drawn blank), the slowest read and the slowest frame.
static struct { uint32_t reads, errs, restarts, lost, slowUs, slowFrameUs; } stats;
static uint16_t readWhy, retryWhy;               // card::why() at the first failure, and if its retry failed too
static bool firstErrShown;

static uint8_t *slotMem(uint8_t s) { return s < 2 ? gfx_chunkScratch() + s * 512 : kept + (s - 2) * 512; }

// The 512 bytes of file block k (a pointer into the cache), or nullptr.
static const uint8_t *block(uint32_t k) {
    for (uint8_t s = 0; s < SLOTS; s++)
        if (tag[s] == (int32_t)k) { age[s] = ++clock_; return slotMem(s); }
    uint8_t s = 0;                                          // the least recently used
    for (uint8_t i = 1; i < SLOTS; i++)
        if ((uint8_t)(clock_ - age[i]) > (uint8_t)(clock_ - age[s])) s = i;
    uint32_t lba = lbaOf(k);
    if (!lba) return nullptr;
#ifdef CHSIM
    if (getenv("UC_TRACE")) fprintf(stderr, "R%lu ", (unsigned long)k);
#endif
    soundTick();
    uint32_t t0 = micros();
    bool ok = card::read(lba, slotMem(s));
    if (!ok) {
        // On this board the first command after a frame can come back garbled
        // whatever the driver (tests/DriverAB3, DriverAB4): try again at once,
        // then start the card again and try once more.
        bool first = !stats.errs;
        if (first) readWhy = card::why();
        stats.errs++;
        ok = card::read(lba, slotMem(s));
        if (!ok) {
            if (first) retryWhy = card::why();
            stats.restarts++;
            ok = card::begin() && card::read(lba, slotMem(s));
        }
        if (!ok) stats.lost++;
    }
    uint32_t us = micros() - t0;
    stats.reads++;
    if (us > stats.slowUs) stats.slowUs = us;
    if (!ok) { tag[s] = -1; return nullptr; }
    tag[s] = (int32_t)k;
    age[s] = ++clock_;
    return slotMem(s);
}

uint8_t fxByte(uint32_t a) {
    if (a >= dataSize) return 0;
    const uint8_t *b = block(a >> 9);
    return b ? b[a & 511] : 0;
}

void fxRead(uint32_t a, uint8_t *dst, uint32_t n) {
    while (n) {
        uint32_t off = a & 511, k = 512 - off < n ? 512 - off : n;
        const uint8_t *b = a < dataSize ? block(a >> 9) : nullptr;
        if (b) memcpy(dst, b + off, k); else memset(dst, 0, k);
        dst += k; a += k; n -= k;
    }
}

// n blocks from a (block-aligned) to fn(block, i), i = 0, 1 ...: one CMD18
// stream when they lie in one run of the file, block by block otherwise or if
// the stream breaks off (fn then sees the first blocks again).
static void (*streamFn)(const uint8_t *, uint8_t);
static uint8_t streamI;
static void streamTo(const uint8_t *b, void *) { streamFn(b, streamI++); }
void fxStream(uint32_t a, uint8_t n, void (*fn)(const uint8_t *, uint8_t)) {
    uint32_t k = a >> 9, lba = lbaOf(k);
    streamFn = fn; streamI = 0;
    if (lba && lbaOf(k + n - 1) == lba + n - 1) {
        tag[0] = -1;                                        // slot 0 is the stream's buffer
        soundTick();
        if (card::stream(lba, n, slotMem(0), streamTo, nullptr)) return;
        stats.errs++;
    }
    for (uint8_t i = 0; i < n; i++) { const uint8_t *b = block(k + i); if (b) fn(b, i); }
}

// Reads a stream of bytes in order, a block at a time.
struct Reader {
    uint32_t a;
    const uint8_t *b = nullptr;
    uint8_t next() {
        if (!b || !(a & 511)) b = a < dataSize ? block(a >> 9) : nullptr;
        uint8_t v = b ? b[a & 511] : 0;
        a++;
        return v;
    }
};

// As ArduboyFX draws: a 4-byte header (width, height, big-endian 16-bit), then
// per frame, per 8-pixel page, per column: a byte (bit 0 the top pixel), and in
// masked mode its mask byte after it.
void fxDrawBitmap(int16_t x, int16_t y, uint32_t addr, uint8_t frame, uint8_t mode) {
    uint8_t hdr[4];
    fxRead(addr, hdr, 4);
    int16_t w = (int16_t)(hdr[0] << 8 | hdr[1]), h = (int16_t)(hdr[2] << 8 | hdr[3]);
    int16_t pages = (h + 7) >> 3;
    bool masked = mode & dbmMasked;
    Reader r{addr + 4 + (uint32_t)frame * w * pages * (masked ? 2 : 1)};
    for (int16_t pg = 0; pg < pages; pg++) {
        int16_t y0 = y + pg * 8;
        if (y0 >= 64) break;
        soundTick();
        if (y0 <= -8) { r.a += (uint32_t)w * (masked ? 2 : 1); r.b = nullptr; continue; }
        for (int16_t i = 0; i < w; i++) {
            uint8_t v = r.next(), m = masked ? r.next() : 0xFF;
            int16_t xx = x + i;
            if ((uint16_t)xx >= 128) continue;
            for (uint8_t j = 0; j < 8; j++) {
                int16_t yy = y0 + j;
                if (pg * 8 + j >= h) break;
                if ((m >> j) & 1) Arduboy2Base::drawPixel(xx, yy, (v >> j) & 1);
            }
        }
    }
}

// A problem with the card: say so, and try again when A is pressed (reseat
// the card first if it needs it).
static void waitRetry(const char *a, const char *b) {
    message(a, b, "A: TRY AGAIN", C_CRIMSON);
    do { show(); poll(); chgame.pollButtons(); delay(30); } while (!chgame.justPressed(A_BUTTON));
    message("READING THE CARD", "", "", C_SAND);
    show();
}

bool fxBegin() {
    uint8_t *buf = gfx_chunkScratch();
    card::File f;
    for (;;) {
        dropCache();
        // card::begin(): CHSdSave's start-up (Filmote's sequence: CMD0 for up to 2 s)
        if (!card::begin()) { waitRetry("NO SD CARD", "UNDERTOW.DAT GOES ON IT"); continue; }
        if (card::mount(buf) != card::OK) { waitRetry("THE CARD HAS NO FAT VOLUME", "FORMAT IT FAT32"); continue; }
        if (card::find("UNDERTOWDAT", f, buf) != card::OK) { waitRetry("NO UNDERTOW.DAT", "COPY IT TO THE CARD"); continue; }
        int8_t r = card::runs(f, runs, MAX_RUNS, buf);
        if (r <= 0) { waitRetry("UNDERTOW.DAT IS IN TOO", "MANY PIECES: COPY IT AGAIN"); continue; }
        nRuns = (uint8_t)r;
        break;
    }
    dataSize = f.size;
    // The save file: without it the game still plays, it just can't keep a save.
    int8_t s = savefile::open("UNDERTOWSAV", "UNDT", SLOTS_N, KINDS, buf);
    saveNote = s == savefile::OK ? "" : s == savefile::E_NOFILE ? "NO UNDERTOW.SAV: NO SAVES" : "UNDERTOW.SAV IS OLD: COPY THE NEW ONE";
    dropCache();
    if (s != savefile::OK) {                    // the game plays on, but say why nothing will be kept
        message("SAVES ARE OFF", saveNote, "A: PLAY ANYWAY", C_CRIMSON);
        do { show(); poll(); chgame.pollButtons(); delay(30); } while (!chgame.justPressed(A_BUTTON));
    }
    return true;
}

// ---- saves: three records, each the chapter save and a suspend ----------------------------
// UNDERTOW.SAV: 3 slots x 4 kinds. Kind 0 the chapter save (the game's EEPROM
// save area); kinds 1-3 a suspend: SNAP_VARS (every global of the game, a table
// sync_game.py writes) and ee[], end to end, cut into records of MAX_DATA.
static const uint8_t NO_SLOT = 255;
static uint8_t curSlot = NO_SLOT;
static uint16_t saveAt, saveLen = 0;            // the game's save area in ee[] (from its first restore)
static uint8_t saveMagic;

void selectSlot(uint8_t s) {
    curSlot = s;
    memset(ee, 0xFF, sizeof ee);
    if (saveLen && savefile::isOpen() &&
        (savefile::load(s, KIND_CHAPTER, DATA_VERSION, &ee[saveAt], saveLen, gfx_chunkScratch()) != savefile::OK || ee[saveAt] != saveMagic))
        memset(&ee[saveAt], 0xFF, saveLen);
    dropCache();
}
uint8_t slot() { return curSlot; }

void saveStore(uint16_t at, uint16_t len) {
    if (!savefile::isOpen() || curSlot == NO_SLOT) return;
    savefile::store(curSlot, KIND_CHAPTER, DATA_VERSION, &ee[at], len, gfx_chunkScratch());
    dropCache();
}

// At power-on the game restores its save: no record is chosen yet, so this
// only learns where the save lives; the title's records do the loading.
void saveRestore(uint16_t at, uint16_t len, uint8_t magic) {
    saveAt = at; saveLen = len; saveMagic = magic;
    if (curSlot != NO_SLOT) selectSlot(curSlot);
}

struct Var { void *p; uint16_t n; };
}  // namespace port
extern const port::Var SNAP_VARS[];
extern const uint8_t SNAP_N;
namespace port {

static const uint16_t SUSP_HEAD = 8;            // 'S', chapter, turn, version, total size (2), 2 spare
static uint16_t suspTotal() {
    uint16_t n = SUSP_HEAD + sizeof ee;
    for (uint8_t i = 0; i < SNAP_N; i++) n += SNAP_VARS[i].n;
    return n;
}
static uint16_t partSize(uint16_t total, uint8_t k) {   // kinds 1..3
    uint16_t before = (k - 1) * savefile::MAX_DATA;
    if (total <= before) return 0;
    return total - before > savefile::MAX_DATA ? savefile::MAX_DATA : total - before;
}
// Walks the suspend's bytes in order: the header, every var, then ee[]; copies
// [from, from + n) of them to or from buf.
static void suspCopy(uint8_t *buf, uint16_t from, uint16_t n, bool save, const uint8_t *head) {
    uint16_t at = 0;
    auto span = [&](uint8_t *p, uint16_t len) {
        uint16_t a = at > from ? at : from, b = at + len < from + n ? at + len : from + n;
        if (a < b) { if (save) memcpy(buf + (a - from), p + (a - at), b - a); else memcpy(p + (a - at), buf + (a - from), b - a); }
        at += len;
    };
    uint8_t h[SUSP_HEAD];
    if (head) memcpy(h, head, SUSP_HEAD);
    span(h, SUSP_HEAD);
    for (uint8_t i = 0; i < SNAP_N; i++) span((uint8_t *)SNAP_VARS[i].p, SNAP_VARS[i].n);
    span(ee, sizeof ee);
}

bool suspendSave() {
    if (!savefile::isOpen() || curSlot == NO_SLOT) return false;
    uint16_t total = suspTotal();
    if (total > 3 * savefile::MAX_DATA) return false;
    extern uint8_t suspChapter(), suspTurn();
    uint8_t head[SUSP_HEAD] = { 'S', suspChapter(), suspTurn(), SUSP_VERSION, (uint8_t)total, (uint8_t)(total >> 8), 0, 0 };
    uint8_t *src = gfx_chunkScratch(), *buf = gfx_chunkScratch() + 512;
    bool ok = true;
    for (uint8_t k = 1; k <= 3 && ok; k++) {
        uint16_t n = partSize(total, k);
        if (!n) { savefile::erase(curSlot, k, buf); continue; }
        suspCopy(src, (k - 1) * savefile::MAX_DATA, n, true, head);
        ok = savefile::store(curSlot, k, SUSP_VERSION, src, n, buf) == savefile::OK;
    }
    dropCache();
    return ok;
}

bool suspendLoad() {
    if (!savefile::isOpen() || curSlot == NO_SLOT) return false;
    uint16_t total = suspTotal();
    uint8_t *dst = gfx_chunkScratch(), *buf = gfx_chunkScratch() + 512;
    // check every part loads before changing anything
    for (uint8_t k = 1; k <= 3; k++) {
        uint16_t n = partSize(total, k);
        if (n && savefile::load(curSlot, k, SUSP_VERSION, dst, n, buf) != savefile::OK) { dropCache(); return false; }
        if (k == 1 && (dst[0] != 'S' || (uint16_t)(dst[4] | dst[5] << 8) != total)) { dropCache(); return false; }
    }
    for (uint8_t k = 1; k <= 3; k++) {
        uint16_t n = partSize(total, k);
        if (!n) continue;
        savefile::load(curSlot, k, SUSP_VERSION, dst, n, buf);
        suspCopy(dst, (k - 1) * savefile::MAX_DATA, n, false, nullptr);
    }
    dropCache();
    return true;
}

void suspendClear() {
    if (!savefile::isOpen() || curSlot == NO_SLOT) return;
    uint8_t *buf = gfx_chunkScratch();
    savefile::Info inf;
    for (uint8_t k = 1; k <= 3; k++)
        if (savefile::view(curSlot, k, buf, &inf)) savefile::erase(curSlot, k, buf);
    dropCache();
}

void eraseSlot(uint8_t s) {
    if (!savefile::isOpen()) return;
    uint8_t *buf = gfx_chunkScratch();
    for (uint8_t k = 0; k < KINDS; k++) savefile::erase(s, k, buf);
    dropCache();
}

struct SlotInfo { bool used, suspended; uint8_t chapter, turn, army, cls[7]; uint16_t gold; };
// For the title's record screen. The chapter save is the game's EEPROM save:
// magic, chapter, story flags (2), gold (2), then the army (Unit x NUM_HEROES:
// cls at +2, flags at +10, 21 bytes each).
void slotInfo(SlotInfo *out) {
    uint8_t *buf = gfx_chunkScratch();
    savefile::Info inf;
    for (uint8_t s = 0; s < SLOTS_N; s++) {
        SlotInfo &o = out[s];
        memset(&o, 0, sizeof o);
        if (!savefile::isOpen()) continue;
        const uint8_t *d = savefile::view(s, KIND_CHAPTER, buf, &inf);
        if (d && inf.size == saveLen && d[0] == saveMagic) {
            o.used = true; o.chapter = d[1]; o.gold = d[4] | d[5] << 8;
            for (uint8_t h = 0; h < 14 && o.army < 7; h++) {
                const uint8_t *u = d + 6 + h * 21;
                if ((u[10] & 0x80) && !(u[10] & 0x40)) o.cls[o.army++] = u[2];   // joined, not fallen
            }
        }
        const uint8_t *p = savefile::view(s, 1, buf, &inf);
        if (p && inf.version == SUSP_VERSION && p[0] == 'S') { o.suspended = true; o.chapter = p[1]; o.turn = p[2]; o.used = true; }
    }
    dropCache();
}

// The colour pack at the end of UNDERTOW.DAT must be the one this build was made with.
bool packOk() {
    uint8_t h[12];
    fxRead(UC_BASE, h, sizeof h);
    uint32_t id = h[8] | (uint32_t)h[9] << 8 | (uint32_t)h[10] << 16 | (uint32_t)h[11] << 24;
    return h[0] == 'U' && h[1] == 'C' && h[2] == 'O' && h[3] == 'L' && id == UC_BUILD && dataSize >= UC_BASE + UC_SIZE;
}
void packError() {
    message("UNDERTOW.DAT IS FROM", "ANOTHER BUILD OF THE GAME", "COPY THIS BUILD'S TO THE CARD", C_CRIMSON);
    for (;;) { show(); poll(); delay(30); }
}

// ---- screen and frame -------------------------------------------------------------------
#ifndef CHSIM
extern "C" volatile uint32_t CFGHR_tmpB;        // the core's shadow of GPIOB's CFGHR (write-only on this chip)
#endif

void boot() {
#ifndef CHSIM
    // The bootloader leaves the card's select (PB11) and the panel's reset
    // (PB12) driven high; neither has a pull-up on the board. chgame.boot()
    // rewrites GPIOB's CFGHR from the core's shadow, which still holds the
    // reset value (floating inputs), so both would float until gfx_begin().
    // Put them in the shadow first: they stay driven high throughout.
    GPIOB->BSHR = (1u << 11) | (1u << 12);
    CFGHR_tmpB = (CFGHR_tmpB & ~(0xFFu << 12)) | (0x33u << 12);
    GPIOB->CFGHR = CFGHR_tmpB;
#endif
    chgame.boot();
#ifdef CHSIM
    dbg::begin("UNDT 0.1");                      // the debug protocol: the simulator needs it (lockstep)
#endif
    gfx_begin(GFX_DIV2, GFX_16BPP);              // 16 bpp at 24 MHz, as Filmote's sketch and DriverAB2
    palette();
    message("READING THE CARD", "", "", C_SAND);
    show();
    memset(ee, 0xFF, sizeof ee);                // a blank EEPROM, as the game expects before a save
    chgame.pollButtons();
    silent = chgame.pressed(DOWN_BUTTON);
#ifdef PORT_SILENT
    silent = true;                              // the simulator holds no button at power-on
#endif
    if (silent) {                               // the buzzer pin is never set up, no note ever starts
        build = "COLOR 2.1 SILENT";
        return;
    }
    audio::begin(sndFx, 3);                     // two sequence buffers and a rest (see sndPlay)
}

#ifdef PORT_STATS
static void showStats() {
    static uint32_t last, lastFrame;
    uint32_t now = micros();
    uint32_t f = now - lastFrame;
    lastFrame = now;
    if (f > stats.slowFrameUs) stats.slowFrameUs = f;
    if (now - last < 1000000) return;
    last = now;
    char line[40], *o = line;
    auto put = [&](const char *t, uint32_t v) {          // the board's printf has no numbers
        while (*t) *o++ = *t++;
        char d[10]; uint8_t n = 0;
        do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (n) *o++ = d[--n];
        *o++ = ' ';
    };
    put("RD", stats.reads); put("ERR", stats.errs); put("RS", stats.restarts); put("LOST", stats.lost);
    put("", stats.slowUs / 1000); o[-1] = 'M'; *o++ = 'S'; *o++ = ' ';
    put("F", stats.slowFrameUs / 1000); o[-1] = 'M'; *o++ = 'S';
    *o = 0;
    if (stats.errs && !firstErrShown) {         // the line above: the card's answers at the first failure
        firstErrShown = true;
        char a[40], *q = a;
        auto hex = [&](uint16_t w) {               // "C:09": the step, the card's last byte
            if (!w) { *q++ = '-'; return; }
            *q++ = (char)(w >> 8); *q++ = ':';
            static const char H[] = "0123456789ABCDEF";
            *q++ = H[(w >> 4) & 15]; *q++ = H[w & 15];
        };
        const char *t = "FIRST FAIL "; while (*t) *q++ = *t++;
        hex(readWhy);
        t = " RETRY "; while (*t) *q++ = *t++;
        hex(retryWhy); *q = 0;
        gfx_fillRect(0, 102, 128, 10, C_NAVY);
        text35(64 - text35Width(a) / 2, 104, a, C_GOLD);
    }
    gfx_fillRect(0, 112, 128, 16, C_NAVY);
    text35(64 - text35Width(line) / 2, 114, line, stats.lost ? C_CRIMSON : C_SLATE);
    stats.reads = 0; stats.slowUs = 0; stats.slowFrameUs = 0;     // errs and lost keep adding up
}

#endif
// Timed animations (the battle, the walk) run on the game's 30 Hz tick, one
// tick a frame. A frame that takes longer to draw -- a big battle figure
// streamed from the card, Hale's armour more than Brannock's horse -- would
// slow them down, so the time a frame takes is counted, and every whole tick
// beyond its own is owed: the game runs that many more ticks before drawing
// again. (Before: one extra tick only when a frame took over 50 ms, so a
// 45 ms frame ran at 3/4 speed and a 90 ms one at 2/3.)
static const uint32_t TICK_US = 33333;          // the game's frame rate, 30
static const uint8_t MAX_OWED = 3;              // a frame catches up 4 ticks at most
static uint8_t owed;
uint8_t extraTicks() { return owed; }
bool late() { return owed; }
void present(bool) {
    static uint32_t prev, acc;                  // acc: time the frames have run past their ticks
    uint32_t now = micros(), dt = now - prev;
    prev = now;
    if (dt > 250000) dt = TICK_US;              // a load, a card retry, the first frame: no rush after it
    acc = acc + dt > TICK_US ? acc + dt - TICK_US : 0;   // this frame's own tick (an early frame banks nothing)
    owed = acc / TICK_US;
    if (owed > MAX_OWED) { owed = MAX_OWED; acc = 0; }
    else acc -= owed * TICK_US;
#ifdef CHSIM
    if (getenv("UC_TRACE")) fprintf(stderr, "|\n");
#endif
#ifdef PORT_STATS
    showStats();
#endif
    show();
    dropCache();                                // the flush used the chunk scratch
}

// ---- sound ------------------------------------------------------------------------------
static bool soundOn = true;

bool audioOn() { return soundOn; }
void setAudio(bool on) { soundOn = on; if (!silent) audio::setOn(on); }

// 27.5 Hz x 16 x 2^(k/24), k = 0..23: the lowest octave in quarter tones (sfx.h's pitch scale).
static const uint16_t PITCH_F[24] = {440, 453, 466, 480, 494, 508, 523, 539, 554, 571, 587, 605,
                                     622, 641, 659, 679, 698, 719, 740, 762, 784, 807, 831, 855};

// A sequence is played whole by CHGame's audio engine, stepped by its 1 kHz
// SysTick, so a slow frame or card read can't put gaps between its notes.
// (Port 1.6 fed the engine a note at a time from the main loop: the hiccups.)
// sndPlay() converts sfx.h's (pitch, 1/256 s) pairs once, into one of two
// buffers (the other may still be in the interrupt's hands):
//   - all semitones (every pitch even: p = MIDI note 21 + p/2): a melody,
//     whose pitches are exact, in 1 ms units, each note cut into pieces of
//     255 ms at most and no gap between them, so a long note stays whole;
//   - quarter tones (S_SWING, S_SEAL, S_SUMMON): effect steps, 20 Hz and
//     2 ms units, close enough for sweeps.
static const uint8_t MEL_PAIRS = 128, FX_STEPS = 48;  // S_M_CHAPTER needs 96 pairs, S_SUMMON 36 steps
static uint8_t melBuf[2][MEL_PAIRS * 2];
static audio::Melody melody_[2];
static audio::Step fxBuf[2][FX_STEPS];
static const audio::Step SND_REST[1] = {AUDIO_REST(2)};
audio::Effect sndFx[3] = {{fxBuf[0], 0, 3}, {fxBuf[1], 0, 3}, {SND_REST, 1, 3}};
static uint8_t sndCur;                          // the buffer last played
static bool asMusic;                            // the sound playing is a melody
static const uint8_t *loopSeq;                  // an effect-step sequence that loops ((1, 0)): played again when it ends

static void startSeq(const uint8_t *s) {
    uint8_t b = sndCur ^ 1;
    bool semis = true, loops = false;
    for (const uint8_t *q = s; q[1]; q += 2) if (q[0] & 1) { semis = false; break; }
    uint32_t at = 0, done = 0;                  // the sequence's time in 1/256 ms; what's written, in units
    uint8_t n = 0;
    for (const uint8_t *q = s;; q += 2) {
        uint8_t p = q[0], d = q[1];
        if (!d) { loops = p != 0; break; }
        at += (uint32_t)d * 1000;               // d/256 s
        if (semis) {
            uint32_t until = (at + 128) >> 8;   // the note's end, in whole ms
            uint8_t note = p ? (uint8_t)(21 + p / 2) : 0;
            while (until > done && n < MEL_PAIRS) {
                uint32_t t = until - done; if (t > 255) t = 255;
                melBuf[b][n * 2] = note; melBuf[b][n * 2 + 1] = (uint8_t)t;
                n++; done += t;
            }
        } else {
            uint32_t until = (at + 256) >> 9;   // in 2 ms units
            uint8_t hz = 0;
            if (p) {
                uint8_t k = p, oct = 0;
                while (k >= 24) { k -= 24; oct++; }
                uint32_t u = ((((uint32_t)PITCH_F[k] << oct) >> 4) + 10) / 20;
                hz = (uint8_t)(u < 1 ? 1 : u > 255 ? 255 : u);
            }
            while (until > done && n < FX_STEPS) {
                uint32_t t = until - done; if (t > 255) t = 255;
                fxBuf[b][n].hz = hz; fxBuf[b][n].endHz = 0; fxBuf[b][n].ms = (uint8_t)t;
                n++; done += t;
            }
        }
    }
    if (!n) { sndOn = false; return; }
    sndCur = b;
    asMusic = semis;
    if (semis) {
        loopSeq = nullptr;
        melody_[b].notes = melBuf[b]; melody_[b].count = n; melody_[b].unitMs = 1; melody_[b].gapMs = 0;
        audio::sfx((uint8_t)2);                 // cut off any effect-step sound (2 ms rest) ...
        audio::melody(melody_[b], loops);       // ... and the melody takes over (it loops by itself)
    } else {
        loopSeq = loops ? s : nullptr;
        audio::stopMusic();
        sndFx[b].n = n;
        audio::sfx(b);                          // same priority as the last: cuts it off
    }
}

// Keeps sndOn true while a sequence sounds (the game waits on it for its
// music motifs), and starts a looping effect-step sequence again. Called from
// poll() and between card reads and bitmap rows; it no longer times anything.
void soundTick() {
    if (!sndOn) return;
    if (asMusic ? audio::musicPlaying() : audio::playing()) return;
    if (!asMusic && loopSeq && soundOn && !silent) startSeq(loopSeq);
    else sndOn = false;
}

void poll() {
#ifdef CHSIM
    dbg::poll();                                // (the board leaves the debug link alone, as SdSaveTest does)
#endif
    soundTick();
}

}  // namespace port

bool sndOn;
void sndPlay(const uint8_t *s) {
    port::loopSeq = nullptr;
    if (port::silent || !port::soundOn) { sndOn = false; return; }
    sndOn = true;
    port::startSeq(s);
}
void sndStop() {
    port::loopSeq = nullptr;
    sndOn = false;
    if (port::silent) return;
    audio::stopMusic();
    audio::sfx((uint8_t)2);                     // a 2 ms rest at the same priority: cuts off an effect
}
