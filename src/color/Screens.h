// Undertow Color: every screen, drawn in colour on the whole 128x128. (Included once, by the game: not a header to share.)
//
// chgame/tools/sync_game.py cuts the FX game's drawing code out of the copy of
// Undertow.ino and includes this file in its place, just before setup(), so it
// sees all of the game's state directly. Nothing here changes that state,
// except the title's record (save slot) screen, which is the CHGame's own.
//
// Layout of the map screens: 16 x 13 tiles of map (rows 0-103), a 24-px HUD
// below. Art comes from the colour pack on the card (src/color/pack.h).
#include "../color/Render.h"

namespace port {
void selectSlot(uint8_t s);                     // the record that saves go to (and the chapter save, loaded into ee[])
uint8_t slot();
struct SlotInfo { bool used, suspended; uint8_t chapter, turn, army, cls[7]; uint16_t gold; };
void slotInfo(SlotInfo *out);                   // all three, read from the card
bool suspendSave();
bool suspendLoad();
void suspendClear();
void eraseSlot(uint8_t s);
bool packOk();
void packError();                               // the card's UNDERTOW.DAT is from another build: say so, wait
}

namespace port { uint8_t suspChapter() { return chapter; } uint8_t suspTurn() { return turn; } }

bool lastChapter();
uint8_t rankOf(int8_t score, uint16_t turns);
bool cond(uint8_t c);

namespace col {
using namespace uc;
const uint8_t MAP_ROWS = 104, HUD_Y = 104;
const uint32_t MAP_BYTES = 96u * 128;
bool ready;
void ensure() {
    if (ready) return;
    ready = true;
    if (!port::packOk()) port::packError();
}

// ---------------------------------------------------------------------------------- helpers
uint8_t unitSprite(uint8_t u) {
    const Unit &U = units[u];
    uint8_t v = (U.flags & F_ENEMY) ? ((U.flags & F_RESERVE) ? 3 : 1) : ((U.flags & F_MOVED) ? 2 : 0);
    return SPR_UNIT + v * NUM_CLASSES + U.cls;
}
const char *nm(uint8_t u) { return nameOf(u); }
void itemIcon(uint8_t id, int x, int y) { if (id) sprite(SPR_ICON + kindOf(id), x, y); }
uint8_t phase() { return (ab.frameCount >> 3) & 1; }
__attribute__((noinline)) int ts(int x, int y, uint8_t id, uint8_t c) { return textS(x, y, str(id), c); }
__attribute__((noinline)) const char *ofMax(uint8_t a, uint8_t b) {      // "19/22"
    static char t[8]; strcpy(t, nstr(a)); strcat(t, "/"); strcat(t, nstr(b)); return t;
}
__attribute__((noinline)) int tc(int x, int y, uint8_t id, uint8_t c) { return textC(x, y, str(id), c); }

// a word on a board, centred on cx (damage, MISS, the item won)
void tag(int cx, int y, const char *s, uint8_t c = C_PAPER, uint8_t scale = 1) {
    int w = textWX(s, scale) + 8;
    int px = cx - w / 2;
    if (px < 1) px = 1;
    if (px + w > 127) px = 127 - w;
    gfx_rect(px - 1, y - 1, w + 2, 5 * scale + 6, C_INK);
    plank(px, y, w, 5 * scale + 4);
    textSX(px + 4, y + 2, s, c, scale);
}

// ---------------------------------------------------------------------------------- the map
void tileRemap(int8_t tx, int8_t ty, const uint8_t *rm) { gfx_remapRect(tx * 8, ty * 8, 8, 8, rm); }

void villages() {
    for (uint8_t v = 0; v < nVill; v++) {
        if (!(villDone & (1 << v))) continue;
        int8_t tx = villX[v] - camX, ty = villY[v] - camY;
        if (tx < 0 || ty < 0 || tx >= VIEW_W || ty >= VIEW_H) continue;
        if (terrainAt(villX[v], villY[v]) == T_CHEST) sprite(SPR_ICON + ICON_CHEST_OPEN, tx * 8, ty * 8);
        else { tileRemap(tx, ty, RM_DIM); sprite(SPR_ICON + ICON_VILLAGE_DONE, tx * 8, ty * 8); }
    }
}

// 1 a square the unit can reach, 2 one it can only strike, 0 neither
__attribute__((noinline)) uint8_t rangeAt(int8_t x, int8_t y) {
    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return 0;
    uint16_t i = idx(x, y);
    return reachable(i) ? 1 : marked(i) ? 2 : 0;
}

// Ranges re-ink the ground in their colour (you still see what you'd stand on),
// with a rim where they end: blue to walk, red to strike; an enemy's reach all red.
void range(bool enemy) {
    for (uint8_t ty = 0; ty < VIEW_H; ty++)
        for (uint8_t tx = 0; tx < VIEW_W; tx++) {
            int8_t mx = camX + tx, my = camY + ty;
            uint8_t r = rangeAt(mx, my);
            if (!r) continue;
            tileRemap(tx, ty, (r == 1 && !enemy) ? RM_BLUE : RM_RED);
            uint8_t edge = r == 1 ? (enemy ? C_CRIMSON : C_AZURE) : (enemy ? C_WINE : C_CRIMSON);
            int sx = tx * 8, sy = ty * 8;
            for (uint8_t i = 0; i < 8; i++) {
                if (enemy && (i & 2)) continue;                     // an enemy's: dashed
                if (rangeAt(mx, my - 1) != r) gfx_pixel(sx + i, sy, edge);
                if (rangeAt(mx, my + 1) != r) gfx_pixel(sx + i, sy + 7, edge);
                if (rangeAt(mx - 1, my) != r) gfx_pixel(sx, sy + i, edge);
                if (rangeAt(mx + 1, my) != r) gfx_pixel(sx + 7, sy + i, edge);
            }
        }
}

void unitAtScreen(int sx, int sy, uint8_t u) {
    sprite(unitSprite(u), sx - 1, sy - 1);
}
}  // namespace col

// a card block per 8-px column of the map
namespace col { void mapColumn(const uint8_t *b, uint8_t c) { gfx_blit(b + camY * 32, c * 8, 0, 8, MAP_ROWS, -1); } }
void drawMap(bool overlay, bool dashed = false) {
    using namespace col;
    ensure();
    port::fxStream(UC_BASE + UC_MAPS + chapter * MAP_BYTES + camX * 512u, VIEW_W, col::mapColumn);
    villages();
    if (overlay) range(dashed);
    for (uint8_t i = 0; i < nUnits; i++) {
        if (!alive(i)) continue;
        if (state == ST_WALK && i == walkU) {
            uint8_t a = walkI, b = walkI + 1 < walkN ? walkI + 1 : walkI;
            unitAtScreen((walkX[a] - camX) * 8 + (walkX[b] - walkX[a]) * 8 * walkF / WALK_F,
                         (walkY[a] - camY) * 8 + (walkY[b] - walkY[a]) * 8 * walkF / WALK_F - (walkF & 1), i);
            continue;
        }
        int8_t tx = units[i].x - camX, ty = units[i].y - camY;
        if (tx < 0 || ty < 0 || tx >= VIEW_W || ty >= VIEW_H) continue;
        if (i == sel && state == ST_MOVE && (ab.frameCount & 8)) continue;   // the active unit blinks
        bool captive = !isEnemy(i) && !joined(i);
        if (captive && (ab.frameCount & 48) == 48) continue;
        unitAtScreen(tx * 8, ty * 8 - (i == sel && state == ST_MENU && (ab.frameCount & 16) ? 1 : 0), i);
        if (captive)                                                       // a captive: a dotted cage
            for (uint8_t k = 0; k < 8; k += 2) {
                gfx_pixel(tx * 8 + k, ty * 8, C_GOLD); gfx_pixel(tx * 8 + 7 - k, ty * 8 + 7, C_GOLD);
                gfx_pixel(tx * 8, ty * 8 + 7 - k, C_GOLD); gfx_pixel(tx * 8 + 7, ty * 8 + k, C_GOLD);
            }
    }
}

void drawCursor() { col::ensure(); uc::cursor((curX - camX) * 8, (curY - camY) * 8, col::phase()); }

// HUD: the unit under the cursor (or walking), and the ground it's on
void drawHud() {
    using namespace col;
    const int y0 = HUD_Y;
    gfx_fillRect(0, y0, 128, 24, C_INK);
    uint8_t u = state == ST_WALK ? walkU : unitAt(curX, curY);
    uint8_t tx = curX, ty = curY;
    if (u != NONE) { tx = units[u].x; ty = units[u].y; }
    if (u != NONE) {
        bool foe = isEnemy(u);
        uint8_t body = foe ? C_CRIMSON : C_AZURE, shade = foe ? C_WINE : C_NAVY;
        gfx_fillRect(1, y0 + 1, 82, 22, shade); gfx_rect(1, y0 + 1, 82, 22, body);
        gfx_hline(2, y0 + 2, 80, foe ? C_GOLD : C_PAPER);
        textS(5, y0 + 5, nm(u), C_PAPER);
        Unit &U = units[u];
        if (!foe && !joined(u)) {                                       // the captive: what to do about them
            ts(5, y0 + 14, U_CAPTIVE, C_GOLD);
            if (capLeaves) { textR(80, y0 + 5, str(U_BYT), C_SAND); }
        } else {
            char t[24]; strcpy(t, str(STR_CLASS + U.cls)); strcat(t, " LV"); strcat(t, nstr(U.lv));
            textR(80, y0 + 5, t, C_SAND);
            textS(5, y0 + 14, "HP", C_GOLD);
            textR(37, y0 + 14, ofMax(U.hp, U.maxHp), C_PAPER);
            hpBar(40, y0 + 14, 40, U.hp, U.maxHp);
        }
    } else {                                                            // no unit: the turn and the goal
        gfx_fillRect(1, y0 + 1, 82, 22, C_NAVY); gfx_rect(1, y0 + 1, 82, 22, C_SLATE);
        int x = ts(5, y0 + 5, U_TURN, C_SAND);
        x = numS(x, y0 + 5, turn, C_PAPER);
        if (objType == OBJ_SURVIVE) { x = textS(x + 1, y0 + 5, "/", C_SAND); numS(x + 1, y0 + 5, objTurns, C_PAPER); }
        textS(5, y0 + 14, "SELECT: MAP", C_SLATE);
    }
    // the ground
    uint8_t t = terrainAt(tx, ty);
    plank(85, y0 + 1, 42, 22);
    char tn[16]; strcpy(tn, str(STR_TERRAIN + t));
    textC(106, y0 + 3, tn, C_PAPER);
    if (tCost(t) == NO_PASS) { textC(106, y0 + 14, "-", C_SAND); return; }
    uint8_t v = villageAt(tx, ty);
    if (v != NONE) {
        bool done = villDone & (1 << v);
        textC(106, y0 + 14, done ? str(t == T_CHEST ? U_EMPTY : U_VISITED) : str(t == T_CHEST ? U_OPEN : U_VISIT), done ? C_SAND : C_GOLD);
        return;
    }
    textS(89, y0 + 10, "DEF", C_SAND); numR(123, y0 + 10, tDef(t), C_PAPER);
    textS(89, y0 + 16, "AVO", C_SAND); numR(123, y0 + 16, tAvoid(t), C_PAPER);
}

// Hold B: the whole map, 5 px a square, the view framed
void drawMinimap() {
    using namespace col;
    ensure();
    static const uint8_t TC[] = { C_GRASS, C_MOSS, C_EARTH, C_SEA, C_STONE, C_GOLD, C_SHALLOW, C_CRIMSON, C_GOLD,
                                  C_EARTH, C_SAND, C_WINE, C_SLATE, C_EARTH, C_SAND };
    gfx_clear(C_INK);
    for (uint8_t y = 0; y < MAP_H; y++)
        for (uint8_t x = 0; x < MAP_W; x++) {
            uint8_t t = terrainAt(x, y);
            gfx_fillRect(4 + x * 5, 4 + y * 5, 5, 5, TC[t]);
            if (t == T_WOOD) gfx_pixel(6 + x * 5, 5 + y * 5, C_GRASS);
            if (t == T_HILL) gfx_pixel(6 + x * 5, 5 + y * 5, C_SAND);
        }
    int n[2] = {0, 0};
    for (uint8_t i = 0; i < nUnits; i++) {
        if (!alive(i)) continue;
        bool foe = isEnemy(i);
        n[foe]++;
        int x = 4 + units[i].x * 5, y = 4 + units[i].y * 5;
        uint8_t f = units[i].flags;
        uint8_t c = foe ? ((f & F_RESERVE) ? C_WINE : C_CRIMSON) : ((f & F_MOVED) ? C_STONE : C_AZURE);
        if (foe && !(f & F_RESERVE) && (ab.frameCount & 8)) c = C_PAPER;
        gfx_fillRect(x, y, 4, 4, C_INK); gfx_fillRect(x, y, 3, 3, c);
    }
    gfx_rect(3 + camX * 5, 3 + camY * 5, VIEW_W * 5 + 2, VIEW_H * 5 + 2, C_GOLD);
    gfx_rect(2, 2, 124, 84, C_EARTH);
    int x = ts(6, 94, U_TURN, C_SAND); numS(x, 94, turn, C_PAPER);
    x = ts(6, 104, U_US, C_AZURE); numS(x, 104, n[0], C_PAPER);
    x = ts(6, 114, U_FOES, C_CRIMSON); numS(x, 114, n[1], C_PAPER);
    if (mapOpen) textR(123, 114, "SELECT: BACK", C_SLATE);
}

// ---------------------------------------------------------------------------------- menus
const char *menuLabel(uint8_t i) {                 // U_ATTACK.. follow the OPT_ order
    if (menuOpt[i] == OPT_SUSPEND) return i == confirmRow ? str(U_SURE) : "SUSPEND";
    uint8_t li = U_ATTACK + menuOpt[i];
    if (li == U_SOUND && !ab.audio.enabled()) li = U_SOUNDOFF;
    if (li == U_VISIT && sel != NONE && terrainAt(units[sel].x, units[sel].y) == T_CHEST) li = U_OPEN;
    if (i == confirmRow) li = U_SURE;
    if (li == U_HEAL) return itemName(units[sel].item[staffFor(sel, 255)]);
    return str(li);
}
namespace col {
int menuX(int w) { return (curX - camX) < VIEW_W / 2 ? 128 - w - 3 : 3; }

void listCard(int x, int y, int w, uint8_t n, uint8_t selRow, const char *(*label)(uint8_t), uint8_t (*right)(uint8_t),
              void (*icon)(uint8_t, int, int), bool foe = false) {
    int h = n * 9 + 5;
    gfx_rect(x - 1, y - 1, w + 2, h + 2, C_INK);
    card(x, y, w, h, false, C_NAVY, foe ? C_CRIMSON : C_AZURE);
    for (uint8_t i = 0; i < n; i++) {
        int ry = y + 3 + i * 9;
        bool on = i == selRow;
        if (on) {
            gfx_fillRect(x + 2, ry - 1, w - 4, 8, C_AZURE); gfx_hline(x + 2, ry - 1, w - 4, C_PAPER);
            gfx_pixel(x - 2, ry + 2, C_GOLD); gfx_pixel(x - 3, ry + 1, C_GOLD); gfx_pixel(x - 3, ry + 3, C_GOLD);
        }
        int tx = x + 4;
        if (icon) { icon(i, tx, ry - 1); tx += 10; }
        if (on) text(tx, ry + 1, label(i), C_INK); else textS(tx, ry + 1, label(i), C_PAPER);
        if (right) { uint8_t v = right(i); if (v != NONE) { const char *s = nstr(v); text(x + w - 4 - textW(s), ry + 1, s, on ? C_INK : C_PAPER); } }
    }
}

// What an item is and does: under the item menus, the shop and the trade.
void itemPanel(uint8_t id, uint8_t uses, int y0) {
    gfx_fillRect(0, y0, 128, 128 - y0, C_INK);
    if (!id) return;
    card(2, y0 + 1, 124, 126 - y0, false, C_NAVY, C_SAND);
    ItemDef d = idef(id);
    uint8_t k = d.kind;
    itemIcon(id, 6, y0 + 5);
    char t[17]; strcpy(t, itemName(id));
    textS(17, y0 + 6, t, C_PAPER);
    int ty = y0 + 15;
    bool weapon = k <= K_BOW || k == K_TOME || k == K_CLAW;
    if (weapon) {
        const char *L[4] = {"MT", "HIT", "CRT", "RNG"};
        char rng[6]; strcpy(rng, nstr(d.minR)); if (d.maxR != d.minR) { strcat(rng, "-"); strcat(rng, nstr(d.maxR)); }
        for (uint8_t i = 0; i < 4; i++) {
            int bx = 6 + i * 30;
            gfx_fillRect(bx, y0 + 14, 28, 9, C_INK);
            text(bx + 2, y0 + 16, L[i], C_SAND);
            const char *v = i == 0 ? nstr(d.might) : i == 1 ? nstr(d.hit) : i == 2 ? nstr(d.crit) : rng;
            text(bx + 26 - textW(v), y0 + 16, v, C_PAPER);
        }
        ty = y0 + 26;
    }
    if (d.uses > 1 && consumable(id)) {                     // a fine weapon's wear, a potion's doses
        uint8_t u = uses & 0x7F;
        textS(6, ty, "USES", C_SAND);
        int bw = 60, f = bw * u / d.uses;
        gfx_fillRect(26, ty, bw + 2, 5, C_INK);
        gfx_fillRect(27, ty + 1, f, 3, C_GOLD); gfx_hline(27, ty + 1, f, C_PAPER);
        textR(122, ty, ofMax(u, d.uses), C_PAPER);
        ty += 8;
    }
    char line[ITEM_COLS + 1];
    for (uint8_t i = 0; i < ITEM_LINES && ty + 6 < 127; i++) {
        port::fxRead(UC_BASE + UC_ITEMS + ((uint32_t)id * ITEM_LINES + i) * ITEM_COLS, (uint8_t *)line, ITEM_COLS);
        line[ITEM_COLS] = 0;
        if (!line[0]) break;
        textS(6, ty, line, i ? C_SAND : C_PAPER);
        ty += 7;
    }
}
const char *itemLabel(uint8_t i) { return itemName(units[sel].item[i]); }
uint8_t itemUses(uint8_t i) { uint8_t id = units[sel].item[i]; return consumable(id) ? units[sel].uses[i] & 0x7F : NONE; }
void itemIconRow(uint8_t i, int x, int y) { itemIcon(units[sel].item[i], x, y); }
}  // namespace col

void drawMenu() { col::listCard(col::menuX(50), 4, 50, menuN, menuSel, menuLabel, nullptr, nullptr); }
void drawItems() {
    using namespace col;
    int x = menuX(84);
    listCard(x, 4, 84, itemCount(sel), menuSel, itemLabel, itemUses, itemIconRow);
    uint8_t e = equipSlot(sel);
    if (e != NONE) gfx_fillRect(x + 2, 4 + 3 + e * 9, 2, 7, C_GOLD);     // the equipped one: a gold edge
    itemPanel(units[sel].item[menuSel], units[sel].uses[menuSel], 76);
}

// ---------------------------------------------------------------------------------- forecast
void drawForecast() {
    using namespace col;
    uint8_t A = sel, D = tgt[tgtSel];
    drawMap(false);
    gfx_remapRect(0, 0, 128, MAP_ROWS, RM_DIM2);
    gfx_fillRect(0, MAP_ROWS, 128, 128 - MAP_ROWS, C_INK);
    sprite(SPR_SHIELD + units[A].cls * 2, 3, 4);
    sprite(SPR_SHIELD + units[D].cls * 2 + 1, 93, 4);
    uint8_t lv[4] = { units[A].hp, fA.dmg, fA.hit, fA.crit };
    uint8_t rv[4] = { units[D].hp, fD.dmg, fD.hit, fD.crit };
    for (uint8_t r = 0; r < 4; r++) {
        int y = 6 + r * 10;
        textC(64, y, str(r ? U_DMG - 1 + r : U_HP), C_SAND);
        numR(52, y, lv[r], C_PAPER);
        if (r == 0 || fD.can) numS(77, y, rv[r], C_PAPER); else textS(77, y, "--", C_STONE);
        if (r < 3) for (int x = 40; x < 90; x += 2) gfx_pixel(x, y + 7, C_SLATE);
    }
    if (fA.dbl) tag(20, 36, str(U_X2), C_GOLD);
    if (fD.can && fD.dbl) tag(108, 36, str(U_X2), C_GOLD);
    plank(2, 50, 60, 10, C_NAVY, C_AZURE); textC(32, 52, nm(A), C_PAPER);
    plank(66, 50, 60, 10, C_WINE, C_CRIMSON); nameOf(D); textC(96, 52, strBuf, C_PAPER);
    uint8_t sa = equipSlot(A), sd = equipSlot(D);
    if (sa != NONE) { itemIcon(units[A].item[sa], 3, 64); textS(13, 65, itemName(units[A].item[sa]), C_PAPER); }
    if (sd != NONE) { uint8_t id = units[D].item[sd]; itemIcon(id, 116, 64); itemName(id); textR(113, 65, strBuf, C_PAPER); }
    textC(64, 116, "A FIGHT    B BACK", C_SLATE);
}

// ---------------------------------------------------------------------------------- battle
namespace col {
const int LX = 2, RX = 46, FY = FEET - FIG_GROUND;            // figure frames: heroes left facing right

uint8_t figOf(uint8_t u) { return nameInfo(units[u].name, 2) + (isEnemy(u) && units[u].name < NUM_HEROES); }

// The pose of u now, from the battle's timer (STRIKE_T down to 0; IMPACT at 30).
uint8_t poseOf(uint8_t u, int &dx) {
    dx = 0;
    uint8_t idle = ((ab.frameCount >> 4) + (u & 1)) & 1 ? P_BREATH : P_IDLE;
    bool struck = bStriker != NONE && bStriker != u && bKind && timer <= IMPACT && timer > IMPACT - 10;
    if (struck) {
        if (bKind == 2) { dx = -4; return P_DODGE; }
        dx = (timer & 2) ? -2 : 1;
        return P_HIT;
    }
    if (u != bStriker) return idle;
    int t = STRIKE_T - timer;
    if (afar()) {                                             // a shot or a spell: the striker stays put
        if (t < 6) return P_WINDUP;
        if (t < 18) return P_STRIKE;
        if (t < 28) return P_FOLLOW;
        return idle;
    }
    dx = advance(u);
    if (t < 8) return (t / 3) & 1 ? P_STEP_B : P_STEP_A;
    if (t < 12) return P_WINDUP;
    if (t < 14) return P_SWING;
    if (t < 20) return P_STRIKE;
    if (t < 30) return P_FOLLOW;
    if (timer <= 8) return (timer / 3) & 1 ? P_STEP_B : P_STEP_A;
    return idle;
}

void figure(uint8_t u, bool left) {
    int dx;
    uint8_t p = poseOf(u, dx);
    if (!units[u].hp && (bOver || (timer <= IMPACT && (timer < IMPACT - 12 || (timer & 2))))) return;   // falls
    int x = left ? LX + dx : RX - dx;
    bool flash = bStriker != NONE && bStriker != u && (bKind == 1 || bKind == 3) && timer <= IMPACT && timer > IMPACT - 3;
    sprite(SPR_FIG + figOf(u) * FIG_POSES + p, x, FY, flash ? RM_FLASH : nullptr);
}

void panel(int x, uint8_t u, Fc &f, bool flash) {
    bool foe = isEnemy(u);
    uint8_t shade = foe ? C_WINE : C_NAVY, trim = foe ? C_GOLD : C_PAPER;
    const int y = BACK_H;
    gfx_fillRect(x, y, 64, 44, shade);
    gfx_rect(x, y, 64, 44, C_INK); gfx_hline(x + 1, y + 1, 62, trim);
    plank(x + 3, y + 3, 58, 9);
    textC(x + 32, y + 5, nm(u), C_PAPER);
    uint8_t s = equipSlot(u);
    if (s != NONE) { itemIcon(units[u].item[s], x + 4, y + 14); textS(x + 14, y + 15, itemName(units[u].item[s]), C_PAPER); }
    const char *L[3] = {"HIT", "DMG", "CRT"};
    uint8_t v[3] = { f.hit, f.dmg, f.crit };
    for (uint8_t k = 0; k < 3; k++) {
        int xx = x + 3 + k * 20;
        gfx_fillRect(xx, y + 21, 18, 13, C_INK);
        text(xx + (18 - textW(L[k])) / 2, y + 22, L[k], C_SAND);
        const char *n = f.can ? nstr(v[k]) : "--";
        text(xx + (18 - textW(n)) / 2, y + 28, n, C_PAPER);
    }
    textS(x + 4, y + 37, "HP", C_GOLD);
    numR(x + 26, y + 37, units[u].hp, flash ? C_GOLD : C_PAPER);
    notchBar(x + 29, y + 36, 32, units[u].hp, units[u].maxHp, flash);
}
}  // namespace col

void drawBattle() {
    using namespace col;
    ensure();
    uint8_t L = isEnemy(bA) ? bD : bA, R = isEnemy(bA) ? bA : bD;    // heroes on the left
    uint8_t back = pgm_read_byte(&T_BACK[terrainAt(units[bD].x, units[bD].y)]);
    bool crit = bKind == 3 && timer <= IMPACT && timer > IMPACT - 2;
    image(UC_BACKS + back * 64u * BACK_H, 0, 0, 128, BACK_H);
    if (bStriker == L) { figure(R, false); figure(L, true); }         // the striker drawn last
    else { figure(L, true); figure(R, false); }
    sprite(SPR_FRONT + back, 0, 0);                                    // reeds, roots, a rail: in front of their feet
    if (bStriker != NONE) {
        bool hitsRight = bStriker == L;
        int tx = hitsRight ? RX + 80 - 24 : LX + 24, ty = FEET - 26;  // the target's chest
        bool spell = casts(bStriker);
        if (afar() && timer > IMPACT) {                               // arrow, javelin or spell in flight
            int t = STRIKE_T - timer, span = STRIKE_T - IMPACT;
            int sx = hitsRight ? LX + 40 : RX + 40, ax = sx + (tx - sx) * t / span;
            int d = hitsRight ? 1 : -1;
            if (spell) { gfx_fillCircle(ax, ty, 3, C_GOLD); gfx_fillCircle(ax, ty, 1, C_PAPER); }
            else { gfx_hline(hitsRight ? ax - 7 : ax, ty, 8, C_SAND); gfx_pixel(ax + 2 * d, ty, C_PAPER); }
        }
        if (bKind && timer <= IMPACT) {
            bool hit = bKind == 1 || bKind == 3;
            if (hit && timer > IMPACT - 7) spark(tx, ty, bKind == 3 ? 9 : 6, IMPACT - timer);
            if (hit && spell && timer > IMPACT - 12) {
                uint8_t r = (IMPACT + 4 - timer) * 2; ring(tx, ty, r, C_GOLD); ring(tx, ty, r / 2 + 2, C_PAPER);
            }
            char t[12];
            if (bKind == 2) strcpy(t, str(U_MISS));
            else { strcpy(t, bKind == 3 ? "CRIT " : "-"); strcat(t, nstr(bDmg)); }
            int yy = 4 + (IMPACT - timer < 6 ? 6 - (IMPACT - timer) : 0);      // it rises into place
            tag(tx, yy, t, bKind == 3 ? C_GOLD : bKind == 2 ? C_STONE : C_PAPER, 2);
        }
        if (bStep >= 3 && timer > 6) tag(hitsRight ? 34 : 94, 22, str(U_X2), C_GOLD);   // the follow-up blow
    }
    if (bBroke != NONE) tag(bBroke == L ? 32 : 96, 34, str(U_BROKE), C_CRIMSON);
    if (crit) gfx_remapRect(0, 0, 128, BACK_H, RM_FLASH);
    bool flashL = bStriker == R && (bKind == 1 || bKind == 3) && timer <= IMPACT && timer > IMPACT - 8;
    bool flashR = bStriker == L && (bKind == 1 || bKind == 3) && timer <= IMPACT && timer > IMPACT - 8;
    panel(0, L, L == bA ? fA : fD, flashL);
    panel(64, R, R == bA ? fA : fD, flashR);
}

// ---------------------------------------------------------------------------------- after battle
void drawGot() {
    using namespace col;
    if (gotOnMap) { drawMap(false); drawHud(); } else drawBattle();
    char t[20];
    if (gotItem == GOT_GOLD) { t[0] = '+'; strcpy(t + 1, nstr(gotGold)); strcat(t, str(U_GOLDW)); tag(64, 36, t, C_GOLD); return; }
    strcpy(t, str(gotTo == NONE ? U_NOROOM : (gotTo == WAGON ? U_TOWAGON : U_TO)));
    if (gotTo < WAGON) strcat(t, nameOf(gotTo));
    tag(64, 28, t, C_SAND);
    strcpy(t, itemName(gotItem));
    int w = textW(t) + 20;
    gfx_fillRect(64 - w / 2 - 1, 41, w + 2, 13, C_INK);
    plank(64 - w / 2, 42, w, 11);
    itemIcon(gotItem, 64 - w / 2 + 4, 44);
    textS(64 - w / 2 + 15, 45, t, C_GOLD);
}

void drawExp() {
    using namespace col;
    if (xOnMap) { drawMap(false); drawHud(); } else drawBattle();
    uint16_t shown = xFrom + (uint16_t)(xT * 2 < xGain ? xT * 2 : xGain);
    gfx_fillRect(18, 30, 92, 26, C_INK);
    card(20, 32, 88, 22, false, C_NAVY, C_GOLD);
    ts(25, 36, U_EXP, C_GOLD);
    numR(103, 36, shown % 100, C_PAPER);
    gfx_fillRect(25, 45, 78, 5, C_INK);
    int f = (shown % 100) * 76 / 100;
    gfx_fillRect(26, 46, f, 3, C_GOLD); gfx_hline(26, 46, f, C_PAPER);
    if (shown >= 100 && (ab.frameCount & 4)) tag(64, 18, str(U_LEVELUP), C_GOLD);
}

void drawHealFx() {
    using namespace col;
    drawMap(false);
    int tx = (units[bD].x - camX) * 8 + 3, ty = (units[bD].y - camY) * 8 + 3;
    uint8_t t = 36 - timer;
    for (uint8_t k = 0; k < 2; k++) {
        int8_t r = 20 - (int8_t)t + k * 8;
        if (r <= 16 && r >= 1) ring(tx, ty, r, k ? C_MEADOW : C_PAPER);
    }
    if (t > 16) { char s[6] = { '+' }; strcpy(s + 1, nstr(healAmt)); tag(tx, ty > 24 ? ty - 20 : ty + 9, s, C_MEADOW); }
    drawHud();
}

// ---------------------------------------------------------------------------------- portraits
void drawPortrait(uint8_t name, int x, int y) {
    uint8_t pf = nameInfo(name, 0);
    if (pf == NONE) return;
    uc::image(UC_PORTS + pf * 28u * 64, x, y, 56, 64);
    gfx_rect(x - 1, y - 1, 58, 66, C_INK);
}

void drawLevelUp() {
    using namespace col;
    ensure();
    gfx_clear(C_INK);
    gfx_dither(0, 0, 128, 128, C_NAVY, 0);
    Unit &H = units[xHero];
    drawPortrait(H.name, 4, 6);
    plank(64, 4, 62, 11, C_NAVY, C_AZURE);
    if (promoting) { int x = ts(67, 7, U_NOW, C_GOLD); char c[16]; strcpy(c, str(STR_CLASS + H.cls)); textS(x, 7, c, C_PAPER); }
    else { int x = textS(67, 7, "LEVEL UP LV", C_GOLD); numS(x + 3, 7, H.lv, C_PAPER); }
    uint8_t val[5] = { H.maxHp, H.str, H.skl, H.spd, H.def };
    for (uint8_t r = 0; r < 5; r++) {
        int y = 20 + r * 10;
        bool shown = xT >= 20 + r * 10, rose = lvGains & (1 << r);
        uint8_t v = val[r] - (rose && !shown ? lvAmt[r] : 0);
        ts(64, y, U_HP + r, C_SAND);
        numR(92, y, v, C_PAPER);
        if (rose && shown) { char p[5] = { '+' }; strcpy(p + 1, nstr(lvAmt[r])); tag(110, y - 2, p, C_GOLD); }
    }
    textS(4, 76, nm(xHero), C_PAPER);
    char c[16]; strcpy(c, str(STR_CLASS + H.cls)); textS(4, 85, c, C_SAND);
    if (xT >= 70) chevron(118, 120, ab.frameCount);
}

// ---------------------------------------------------------------------------------- status
void drawStatus() {
    using namespace col;
    ensure();
    Unit &U = units[stU];
    bool foe = isEnemy(stU);
    gfx_clear(C_INK);
    if (nameInfo(U.name, 0) != NONE) drawPortrait(U.name, 3, 4);
    else { gfx_fillRect(3, 4, 56, 64, foe ? C_WINE : C_NAVY); sprite(SPR_FIG + figOf(stU) * FIG_POSES, foe ? -20 : -6, 14); }
    plank(62, 4, 64, 10, foe ? C_WINE : C_NAVY, foe ? C_CRIMSON : C_AZURE);
    textC(94, 6, nm(stU), C_PAPER);
    char c[16]; strcpy(c, str(STR_CLASS + U.cls));
    textS(63, 18, c, C_SAND);
    strcpy(c, "LV"); strcat(c, nstr(U.lv)); textR(125, 18, c, C_PAPER);
    textS(63, 28, "HP", C_GOLD);
    textR(125, 28, ofMax(U.hp, U.maxHp), C_PAPER);
    hpBar(63, 35, 63, U.hp, U.maxHp, foe ? C_CRIMSON : C_MEADOW);
    ts(63, 43, U_MV, C_SAND); numS(63 + textW(str(U_MV)), 43, (U.flags & F_HOLD) ? 0 : clsMov(stU), C_PAPER);
    if (!foe) {
        ts(88, 43, U_EXP, C_SAND); numR(125, 43, U.exp, C_PAPER);
    }
    // the four stats as coloured bars
    static const uint8_t BAR[4] = { C_CRIMSON, C_GOLD, C_AZURE, C_STONE };
    uint8_t s[4] = { U.str, U.skl, U.spd, U.def };
    for (uint8_t k = 0; k < 4; k++) {
        int bx = (k & 1) ? 66 : 3, by = 74 + (k >> 1) * 10;
        ts(bx, by, U_STR + k, C_SAND);
        numR(bx + 26, by, s[k], C_PAPER);
        uint8_t w = s[k] * 2; if (w > 30) w = 30;
        gfx_fillRect(bx + 29, by + 1, 31, 4, C_INK);
        gfx_fillRect(bx + 29, by + 1, w, 3, BAR[k]); gfx_hline(bx + 29, by + 1, w, C_PAPER);
    }
    gfx_hline(3, 94, 122, C_EARTH);
    uint8_t e = equipSlot(stU);
    for (uint8_t k = 0; k < ITEM_SLOTS && U.item[k]; k++) {
        int y = 97 + k * 8;
        itemIcon(U.item[k], 4, y - 1);
        textS(15, y, itemName(U.item[k]), k == e ? C_GOLD : C_PAPER);
        if (k == e) text(85, y, "E", C_GOLD);
        else if (U.uses[k] & USES_DROP) text(85, y, "*", C_CRIMSON);   // an enemy's: it drops this one
        if (consumable(U.item[k])) numR(124, y, U.uses[k] & 0x7F, C_PAPER);
    }
}

// ---------------------------------------------------------------------------------- dialogue
void drawTalk() {
    using namespace col;
    ensure();
    drawMap(false);
    gfx_remapRect(0, 0, 128, MAP_ROWS, RM_DIM);
    gfx_fillRect(0, MAP_ROWS, 128, 128 - MAP_ROWS, C_INK);
    // The lines are written for the FX game's 68-px panel (17 characters, up
    // to 5 lines): the box runs the whole width under the portrait, which
    // stands on it -- heroes on the left, everyone else on the right.
    const int by = 82, bh = 45;
    bool face = talkWho != NONE && nameInfo(talkWho, 0) != NONE;
    bool right = talkWho >= NUM_HEROES;
    int px = right ? 128 - 4 - 56 : 4;
    if (face) drawPortrait(talkWho, px, by - 64);
    gfx_rect(1, by - 1, 126, bh + 2, C_INK);
    card(2, by, 124, bh, false, C_NAVY, C_SAND);
    int nw = textW(str(STR_NAME + talkWho)) + 10;
    int nx = !face ? 6 : right ? px - nw - 3 : px + 56 + 3;
    plank(nx, by - 6, nw, 11);
    textS(nx + 5, by - 4, strBuf, C_PAPER);
    int x0 = face && right ? 122 - 68 : 8, x = x0, y = by + 8;
    for (uint8_t i = 0; i < talkShown; i++) {
        char ch = FX::readIndexedUInt8(talkAddr + 3, i);
        if (ch == '\n') { x = x0; y += 7; continue; }
        glyph(x + 1, y + 1, ch, C_INK);
        x = glyph(x, y, ch, C_PAPER);
    }
    if (talkShown >= talkLen) chevron(face && right ? 6 : 118, 120, ab.frameCount);
}

// ---------------------------------------------------------------------------------- phase banner
void drawBanner() {
    using namespace col;
    drawMap(false);
    gfx_remapRect(0, 0, 128, MAP_ROWS, RM_DIM);
    gfx_fillRect(0, 38, 128, 34, C_INK);
    for (int x = 0; x < 128; x += 2) { gfx_pixel(x, 38, enemyPhase ? C_CRIMSON : C_AZURE); gfx_pixel(x + 1, 71, enemyPhase ? C_CRIMSON : C_AZURE); }
    str(enemyPhase ? U_ENEMYPH : U_PLAYERPH);
    textCX(64, 44, strBuf, enemyPhase ? C_CRIMSON : C_AZURE, 2);
    char t[20]; strcpy(t, str(U_TURN)); strcat(t, nstr(turn));
    int w = textW(t);
    plank(59 - w / 2, 58, w + 10, 10);
    textC(64, 60, t, C_PAPER);
    drawHud();
}

// ---------------------------------------------------------------------------------- deploy, shop, trade
void drawDeploy() {
    using namespace col;
    ensure();
    gfx_clear(C_INK);
    uint8_t n = rosterCount(), h = rosterAt(menuSel);
    plank(0, 0, 70, 11);
    int x = ts(4, 3, U_DEPLOY, C_PAPER);
    x = numS(x, 3, deployedCount(), C_GOLD); x = textS(x + 1, 3, "/", C_SAND); numS(x + 1, 3, n < deployMax ? n : deployMax, C_PAPER);
    uint8_t top = menuSel > 10 ? menuSel - 10 : 0;
    uint8_t shop = hasShop();
    for (uint8_t r = top; r <= n + 1 + shop && r < top + 11; r++) {
        int y = 13 + (r - top) * 10;
        uint8_t u = rosterAt(r);
        bool on = r == menuSel;
        if (on) { gfx_fillRect(0, y - 1, 70, 10, C_AZURE); gfx_hline(0, y - 1, 70, C_PAPER); }
        if (u == NONE) { textS(22, y + 1, str(r == n ? U_ITEMS : (shop && r == n + 1 ? U_SHOP : U_BEGIN)), on ? C_PAPER : C_GOLD); continue; }
        bool in = deployMask & bit16(u);
        gfx_rect(2, y + 1, 6, 6, on ? C_INK : C_SAND);
        if (in) gfx_fillRect(3, y + 2, 4, 4, C_GOLD);
        sprite(SPR_UNIT + (in ? 0 : 2 * NUM_CLASSES) + units[u].cls, 9, y - 1);
        textS(21, y + 1, nm(u), on ? C_PAPER : (in ? C_PAPER : C_STONE));
        numR(68, y + 1, units[u].lv, C_SAND);
    }
    gfx_vline(71, 0, 128, C_EARTH);
    if (h != NONE) {
        drawPortrait(units[h].name, 72, 12);
        ts(73, 80, STR_CLASS + units[h].cls, C_SAND);
    } else if (menuSel == n || (shop && menuSel == n + 1)) {
        if (menuSel == n) { ts(76, 24, U_ATRADE, C_PAPER); ts(76, 34, U_ITEMS, C_SAND); }
        else ts(76, 28, U_ABUY, C_PAPER);
        int xx = ts(76, 50, U_GOLD, C_SAND); numS(xx, 50, gold, C_GOLD);
    } else { ts(76, 24, U_ATOFIGHT, C_PAPER); ts(76, 36, U_THELORD, C_SAND); ts(76, 44, U_ALWAYS, C_SAND); }
}

__attribute__((noinline)) void drawShop() {
    using namespace col;
    ensure();
    gfx_clear(C_INK);
    plank(0, 0, 128, 11);
    ts(4, 3, U_SHOP, C_PAPER);
    int x = ts(70, 3, U_GOLD, C_SAND); numS(x, 3, gold, C_GOLD);
    for (uint8_t i = 0; i < SHOP_SIZE && shopItem(i); i++) {
        int y = 14 + i * 9;
        uint8_t id = shopItem(i);
        bool on = i == shopSel;
        if (on) { gfx_fillRect(0, y - 1, 128, 9, C_AZURE); gfx_hline(0, y - 1, 128, C_PAPER); }
        itemIcon(id, 3, y - 1);
        textS(14, y + 1, itemName(id), C_PAPER);
        uint16_t price = idef(id).price * 10;
        numR(124, y + 1, price, price > gold ? C_CRIMSON : C_GOLD);
    }
    tc(64, 69, U_BUYHINT, C_SLATE);
    itemPanel(shopItem(shopSel), idef(shopItem(shopSel)).uses, 78);
}

void drawTrade() {
    using namespace col;
    ensure();
    gfx_clear(C_INK);
    uint8_t heldId = 0, heldUses = 0;
    for (uint8_t c = 0; c < 2; c++) {
        int x = c * 65;
        uint8_t h = trHero[c];
        bool on = c == trCol;
        for (uint8_t r = 0; r <= ITEM_SLOTS; r++) {
            int y = r ? 4 + r * 10 : 2;
            bool hl = on && r == trRow;
            if (hl) { gfx_fillRect(x, y - 1, 63, 9, C_AZURE); gfx_hline(x, y - 1, 63, C_PAPER); }
            if (!r) {
                if (h < WAGON) textS(x + 3, y + 1, nm(h), C_GOLD);
                else { int xx = ts(x + 3, y + 1, U_WAGON, C_GOLD); numS(xx, y + 1, h - WAGON + 1, C_GOLD); }
                continue;
            }
            uint8_t s = r - 1, id = slotItem(h, s);
            if (hl) { heldId = id; heldUses = slotUses(h, s); }
            if (trHeld == c * 8 + s && (ab.frameCount & 8)) gfx_fillRect(x + 1, y, 2, 6, C_GOLD);   // the item in hand
            itemIcon(id, x + 4, y - 1);
            textS(x + 14, y + 1, itemName(id), C_PAPER);
            if (id && consumable(id)) numR(x + 61, y + 1, slotUses(h, s) & 0x7F, C_PAPER);
        }
        if (on && (trHeld != NONE || trRow > ITEM_SLOTS)) {
            int y = 4 + (ITEM_SLOTS + 1) * 10;
            bool hl = trRow > ITEM_SLOTS;
            if (hl) { gfx_fillRect(x, y - 1, 63, 9, C_CRIMSON); gfx_hline(x, y - 1, 63, C_PAPER); }
            textS(x + 4, y + 1, str(confirmRow == trRow && trRow > ITEM_SLOTS ? U_SURE : U_DISCARD), C_PAPER);
        }
    }
    for (int y = 0; y < 62; y += 2) gfx_pixel(64, y, C_EARTH);
    itemPanel(heldId, heldUses, 66);
    gfx_fillRect(0, 118, 128, 10, C_INK);
    int x = textS(3, 120, str(trHeld == NONE ? U_TR1 : U_TR3), C_SAND); textS(x, 120, str(trHeld == NONE ? U_TR2 : U_TR4), C_SAND);
}

// ---------------------------------------------------------------------------------- chapter card, ends
void drawChapter() {
    using namespace col;
    ensure();
    uc::page(UC_CARDS + chapter * 8192u);                  // its label, name, scene and goal (tools/color/screens.py)
    textS(5, 119, str(ab.audio.enabled() ? U_SNDON : U_SNDOFF), C_STONE);
    if (ab.frameCount & 16) textR(123, 119, "A BEGIN", C_GOLD);
}

uint8_t chLabel(int x, int y, uint8_t ch, uint8_t c) {        // "3" or "3X": the chapter's own label
    uint8_t lab = FX::readIndexedUInt8(chapterAddr(ch), CH_LABEL);
    x = uc::numS(x, y, lab & 0x7F, c);
    return (lab & 0x80) ? uc::textS(x, y, "X", c) : x;
}

void drawEnd() {
    using namespace col;
    ensure();
    uc::page(UC_PAGES + (won ? 0 : 1) * 8192u);            // the words VICTORY / DEFEAT are the page's
    if (!won) { if (ab.frameCount & 16) textC(64, 118, "A  TRY AGAIN", C_GOLD); return; }
    textC(64, 64, str(lastChapter() ? U_CONTINUED : U_CLEAR), C_PAPER);   // in the page's panel, rows 58-113
    uint8_t n = 0, first = NONE;
    for (uint8_t h = 0; h < NUM_HEROES; h++)
        if ((deployMask & bit16(h)) && (units[h].flags & F_FALLEN)) { if (!n++) first = h; }
    if (n) {
        int x = ts(36, 74, U_FELL, C_CRIMSON); x = textS(x, 74, nm(first), C_PAPER);
        if (n > 1) { x = textS(x + 3, 74, "+", C_PAPER); numS(x, 74, n - 1, C_PAPER); }
    }
    for (uint8_t i = 0; i < 2; i++) {
        int y = 89 + i * 12;
        if (i == titleSel) plank(30, y - 2, 68, 10);
        textC(64, y, str(i ? U_RESTART : U_ONWARD), i == titleSel ? C_GOLD : C_SAND);
    }
}

void drawEpilogue() {
    using namespace col;
    ensure();
    uc::page(UC_PAGES + 2 * 8192u);                        // the frame, THE RECORD, the rank's box
    uint8_t allies = 0, lost = 0, found = 0;
    for (uint8_t h = 0; h < NUM_HEROES; h++) { allies += joined(h); lost += cond(0xA0 | h); }
    for (uint16_t f = storyFlags & SIDE_FLAGS; f; f >>= 1) found += f & 1;
    uint16_t turns = tally() + turn - (objType == OBJ_SURVIVE);
    uint8_t k = rankOf(found * 4 + allies * 2 - lost * 6, turns);
    static const char *const L[4] = {"ALLIES", "LOST", "SECRETS", "TURNS"};
    uint16_t v[4] = { allies, lost, found, turns };
    for (uint8_t i = 0; i < 4; i++) {
        int y = 30 + i * 9;
        textS(12, y, L[i], C_SAND);
        for (int dx = 48; dx < 56; dx += 2) gfx_pixel(dx, y + 4, C_SLATE);
        numR(70, y, v[i], C_PAPER);
    }
    char r[2] = { (char)(k ? 'A' - 1 + k : 'S'), 0 };
    textSX(93, 40, r, C_GOLD, 3);
    tc(64, 72, U_RANK0 + k, C_GOLD);
    // a stone for each hero lost
    int x = 6, y = 90;
    for (uint8_t h = 0; h < NUM_HEROES; h++) {
        if (!cond(0xA0 | h)) continue;
        gfx_fillRect(x, y, 9, 11, C_STONE); gfx_hline(x + 1, y - 1, 7, C_STONE); gfx_rect(x, y, 9, 11, C_SLATE);
        gfx_hline(x + 2, y + 4, 5, C_SLATE); gfx_vline(x + 4, y + 2, 5, C_SLATE);
        x += 12;
        if (x > 116) { x = 6; y += 14; }
    }
}

// ---------------------------------------------------------------------------------- the title, and the records
namespace col {
uint8_t titleMode;          // 0 the title, 1 the three records, 2 one record's choices
uint8_t recSel, optSel, optN, opts[4];
port::SlotInfo info[3];
enum : uint8_t { O_RESUME, O_CONTINUE, O_NEW };

void openRecords() { port::slotInfo(info); titleMode = 1; confirmRow = NONE; }
void openRecord() {
    port::SlotInfo &s = info[recSel];
    optN = 0;
    if (s.suspended) opts[optN++] = O_RESUME;
    if (s.used) opts[optN++] = O_CONTINUE;
    opts[optN++] = O_NEW;
    optSel = 0; confirmRow = NONE; titleMode = 2;
}
const char *optLabel(uint8_t i) {
    if (i == confirmRow) return str(U_SURE);
    switch (opts[i]) {
        case O_RESUME: return "RESUME";
        case O_CONTINUE: return "START CHAPTER";
        default: return str(U_NEWGAME);
    }
}
}  // namespace col

__attribute__((noinline)) void updateTitle() {
    using namespace col;
    if (titleMode == 0) {
        if (ab.justPressed(A_BUTTON) || ab.justPressed(START_BUTTON)) { sfx(S_CONFIRM); openRecords(); recSel = 0; }
        return;
    }
    if (titleMode == 1) {
        menuKeys(recSel, 3);
        if (ab.justPressed(B_BUTTON)) { sfx(S_CANCEL); titleMode = 0; }
        else if (ab.justPressed(A_BUTTON)) { sfx(S_CONFIRM); openRecord(); }
        return;
    }
    if (menuKeys(optSel, optN)) confirmRow = NONE;
    if (ab.justPressed(B_BUTTON)) { sfx(S_CANCEL); titleMode = 1; return; }
    if (!ab.justPressed(A_BUTTON)) return;
    uint8_t o = opts[optSel];
    if (o == O_NEW && info[recSel].used) {                           // this loses a record: "SURE?" first
        if (confirmRow != optSel) { confirmRow = optSel; sfx(S_MENU); return; }
    }
    sfx(S_CONFIRM);
    port::selectSlot(recSel);
    titleMode = 0;
    switch (o) {
        case O_RESUME:
            if (port::suspendLoad()) {
                sel = NONE; confirmRow = NONE; menuN = 0; bHold = 0;
                state = ST_SELECT; musicStop();
                return;
            }
            startChapter(loadSave());                                // the suspend didn't load: the chapter's start
            return;
        case O_CONTINUE: startChapter(loadSave()); return;
        default: newGame(); return;
    }
}

void drawTitle() {
    using namespace col;
    ensure();
    if (titleMode == 0) {
        uc::page(UC_TITLE);                                 // UNDERTOW COLOR and the drowned sword (tools/color/screens.py)
        if (ab.frameCount & 16) textC(64, 117, "PRESS A", C_GOLD);
        return;
    }
    gfx_clear(C_INK);
    for (int y = 0; y < 128; y++) for (int x = (y * 3) % 7; x < 128; x += 7) gfx_pixel(x, y, C_NAVY);
    plank(4, 3, 120, 11);
    textC(64, 6, "CHOOSE A RECORD", C_PAPER);
    static const char *const RN[3] = {"I", "II", "III"};
    for (uint8_t k = 0; k < 3; k++) {
        port::SlotInfo &s = info[k];
        int y = 18 + k * 33;
        card(4, y, 120, 30, k == recSel, C_NAVY, C_SLATE);
        gfx_fillRect(7, y + 3, 13, 14, s.used ? C_CRIMSON : C_SLATE); gfx_rect(7, y + 3, 13, 14, C_INK);
        textC(14, y + 7, RN[k], s.used ? C_GOLD : C_STONE);
        if (!s.used) { textS(26, y + 8, "EMPTY", C_STONE); textS(26, y + 17, "A: BEGIN A NEW TALE", C_SLATE); continue; }
        int x = textS(24, y + 4, "CH ", C_GOLD); chLabel(x, y + 4, s.chapter, C_GOLD);
        for (uint8_t i = 0; i < s.army; i++) sprite(SPR_UNIT + s.cls[i], 23 + i * 9, y + 10);
        x = ts(24, y + 22, U_GOLD, C_SAND); numS(x, y + 22, s.gold, C_GOLD);
        if (s.suspended) {                                          // a red tab: a battle waits here
            gfx_fillRect(108, y - 1, 9, 12, C_CRIMSON);
            int xx = ts(80, y + 22, U_TURN, C_CRIMSON); numS(xx, y + 22, s.turn, C_PAPER);
        }
    }
    if (titleMode == 2) {
        int y = 18 + recSel * 33 + 4;
        if (y > 60) y = 60;
        listCard(54, y, 66, optN, optSel, optLabel, nullptr, nullptr);
    }
    gfx_fillRect(0, 117, 128, 11, C_INK); gfx_hline(0, 117, 128, C_EARTH);
    textS(4, 120, "A CHOOSE", C_PAPER); textS(70, 120, "B BACK", C_SAND);
}

#ifdef CHSIM
// (the simulator only) UC_FC=1: at the first map turn the lord stands beside
// the first enemy, one exp from a level, at the forecast - for screenshots.
#include <stdlib.h>
void simShot() {
    static bool done;
    // UC_FIGHT=h,n[,r[,d]]: at the first map turn, hero h fights the n-th foe still standing, d squares off (r: the foe attacks)
    if (!done && getenv("UC_FIGHT") && state == ST_SELECT) {
        done = true;
        int h = 0, n = 0, r = 0, d = 1;
        sscanf(getenv("UC_FIGHT"), "%d,%d,%d,%d", &h, &n, &r, &d);
        uint8_t e = NONE;
        for (uint8_t i = NUM_HEROES; i < MAX_UNITS && e == NONE; i++)
            if (units[i].hp && isEnemy(i) && !n--) e = i;
        if (e != NONE) {
            units[h].x = units[e].x >= d ? units[e].x - d : units[e].x + d; units[h].y = units[e].y;   // d squares apart
            if (r) startBattle(e, h, ST_SELECT); else startBattle(h, e, ST_SELECT);
        }
        return;
    }
    // UC_END=won|lost|record: at the first map turn, straight to that end screen
    if (!done && getenv("UC_END") && state == ST_SELECT) {
        done = true;
        const char *e = getenv("UC_END");
        if (!strcmp(e, "record")) state = ST_EPILOGUE;
        else { won = !strcmp(e, "won"); if (won) units[2].flags |= F_FALLEN; titleSel = 0; state = ST_END; }
        return;
    }
    if (done || !getenv("UC_FC") || state != ST_SELECT || ab.frameCount < (uint16_t)atoi(getenv("UC_FC"))) return;
    done = true;
    uint8_t e = NUM_HEROES;
    while (e < nUnits && !alive(e)) e++;
    units[0].x = units[e].x - 1; units[0].y = units[e].y; units[0].exp = 99;
    sel = 0; tgt[0] = e; tgtN = 1; tgtSel = 0;
    forecast(0, e, fA); forecast(e, 0, fD);
    centerOn(units[e].x, units[e].y);
    state = ST_FORECAST;
}
#endif
