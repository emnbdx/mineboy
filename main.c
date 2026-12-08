/* MINEBOY - top-down dig & craft sandbox for Game Boy Color (GBDK-2020)
 *
 * World: 128x128 blocks of 16x16 px, stored live in battery-backed SRAM
 * (banks 0-1), player state in SRAM bank 2. MBC5+RAM+BATTERY.
 */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include "gfx.h"

#define WORLD_BASE ((uint8_t *)0xA000u)
#define MAX_HP 10
#define N_MOBS 4

#define PH_DAY 0
#define PH_DUSK 1
#define PH_NIGHT 2

static const int8_t DX[4] = {0, 0, -1, 1};
static const int8_t DY[4] = {1, -1, 0, 0};

/* ---- block properties ---- */
/* hardness (hits by hand / base), 0 = not breakable */
static const uint8_t blk_hard[N_BLOCKS] = {0, 0, 0, 0, 0, 0, 2, 5, 8, 9, 10, 12, 3, 4, 3, 4, 1};
/* pickaxe tier required */
static const uint8_t blk_tier[N_BLOCKS] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 3, 0, 0, 0, 0, 0};
static const uint8_t blk_drop[N_BLOCKS] = {0, 0, 0, 0, 0, 0, I_PLANK, I_WOOD, I_COBBLE, I_COAL, I_IRONORE,
                                           I_DIAMOND, I_PLANK, I_COBBLE, I_BENCH, I_FURNACE, I_TORCH};
static const uint8_t blk_floor[N_BLOCKS] = {0, 0, 0, 0, 0, 0, B_WATER, B_GRASS, B_CAVE, B_CAVE, B_CAVE,
                                            B_CAVE, B_DIRT, B_DIRT, B_DIRT, B_DIRT, B_DIRT};
/* item -> block placed (0 = not placeable) */
static const uint8_t item_block[N_ITEMS] = {0, 0, B_PLANKS, 0, B_COBBLE, 0, 0, 0, 0, B_BENCH, B_FURNACE,
                                            B_TORCH, 0, 0, 0, 0, 0, 0, 0, 0};

/* ---- recipes ---- */
typedef struct {
    uint8_t out, n, in1, n1, in2, n2, station; /* station: 0 none, 1 workbench, 2 furnace */
} recipe_t;
#define N_RECIPES 13
static const recipe_t recipes[N_RECIPES] = {
    {I_PLANK, 4, I_WOOD, 1, 0, 0, 0},
    {I_STICK, 4, I_PLANK, 2, 0, 0, 0},
    {I_BENCH, 1, I_PLANK, 4, 0, 0, 0},
    {I_TORCH, 4, I_COAL, 1, I_STICK, 1, 0},
    {I_WPICK, 1, I_PLANK, 3, I_STICK, 2, 1},
    {I_WSWORD, 1, I_PLANK, 2, I_STICK, 1, 1},
    {I_SPICK, 1, I_COBBLE, 3, I_STICK, 2, 1},
    {I_SSWORD, 1, I_COBBLE, 2, I_STICK, 1, 1},
    {I_FURNACE, 1, I_COBBLE, 8, 0, 0, 1},
    {I_IRON, 1, I_IRONORE, 1, I_COAL, 1, 2},
    {I_IPICK, 1, I_IRON, 3, I_STICK, 2, 1},
    {I_ISWORD, 1, I_IRON, 2, I_STICK, 1, 1},
    {I_DSWORD, 1, I_DIAMOND, 2, I_STICK, 1, 1},
};

/* ---- state ---- */
uint8_t cgb;
uint8_t px, py, pdir, psub, hp, sel;
uint8_t spawnx, spawny;
uint16_t gtime;
uint8_t inv[N_ITEMS];
uint8_t tick, phase, turn_wait;
uint8_t mine_x, mine_y, mine_hits, mine_cd, atk_cd;
uint8_t msg_timer, hurt_timer, water_frame;
uint8_t prev_joy;
int16_t camx, camy;

uint8_t m_on[N_MOBS], m_x[N_MOBS], m_y[N_MOBS], m_dir[N_MOBS], m_sub[N_MOBS];
uint8_t m_hp[N_MOBS], m_wait[N_MOBS], m_flash[N_MOBS];

uint8_t tbuf[20];
uint16_t rs = 0xACE1u;

/* ------------------------------------------------------------------ utils */
uint8_t rnd(void) {
    rs ^= rs << 7;
    rs ^= rs >> 9;
    rs ^= rs << 8;
    return (uint8_t)rs;
}

uint8_t ch(char c) {
    const char *p;
    uint8_t i;
    if (c == ' ') return FONT_BASE;
    if (c >= 'A' && c <= 'Z') return FONT_BASE + 1 + (c - 'A');
    if (c >= '0' && c <= '9') return FONT_BASE + 27 + (c - '0');
    for (p = FONT_PUNCT, i = 0; *p; p++, i++)
        if (*p == c) return FONT_BASE + 37 + i;
    return FONT_BASE;
}

uint8_t wtext(uint8_t x, uint8_t y, const char *s) {
    uint8_t n = 0;
    while (*s && n < 20) tbuf[n++] = ch(*s++);
    if (n) set_win_tiles(x, y, n, 1, tbuf);
    return x + n;
}

/* prints 0..99, returns next x */
uint8_t wnum(uint8_t x, uint8_t y, uint8_t v) {
    uint8_t n = 0;
    if (v >= 10) tbuf[n++] = FONT_BASE + 27 + v / 10;
    tbuf[n++] = FONT_BASE + 27 + v % 10;
    set_win_tiles(x, y, n, 1, tbuf);
    return x + n;
}

void wclear(uint8_t y, uint8_t h) {
    fill_win_rect(0, y, 20, h, FONT_BASE);
    if (cgb) {
        VBK_REG = 1;
        fill_win_rect(0, y, 20, h, 7);
        VBK_REG = 0;
    }
}

/* ------------------------------------------------------------------ sound */
void sfx_noise(uint8_t env, uint8_t freq) {
    NR41_REG = 0x20;
    NR42_REG = env;
    NR43_REG = freq;
    NR44_REG = 0xC0;
}
void sfx_tone(uint8_t lo, uint8_t hi) {
    NR10_REG = 0x00;
    NR11_REG = 0x80;
    NR12_REG = 0xA1;
    NR13_REG = lo;
    NR14_REG = 0xC0 | hi;
}

/* ------------------------------------------------------------------ world */
/* note: built step by step on purpose, SDCC truncated the one-line form to 8 bits */
uint8_t *wptr(uint8_t x, uint8_t y) {
    uint16_t o = y & 63;
    o <<= 7;
    o += x;
    SWITCH_RAM(y >> 6);
    return WORLD_BASE + o;
}

uint8_t get_block(uint8_t x, uint8_t y) {
    if ((x | y) & 0x80) return B_WATER;
    return *wptr(x, y);
}

void draw_block(uint8_t bx, uint8_t by) {
    uint8_t b = get_block(bx, by);
    uint8_t tx = (bx & 15) << 1, ty = (by & 15) << 1;
    set_bkg_tiles(tx, ty, 2, 2, block_tiles[b]);
    if (cgb) {
        VBK_REG = 1;
        fill_bkg_rect(tx, ty, 2, 2, block_attr[b]);
        VBK_REG = 0;
    }
}

void set_block(uint8_t x, uint8_t y, uint8_t b) {
    if ((x | y) & 0x80) return;
    *wptr(x, y) = b;
    draw_block(x, y);
}

#define WALKABLE(b) ((b) <= B_BRIDGE && (b) != B_WATER)

void draw_col(uint8_t bx) {
    uint8_t i, by = py - 4;
    for (i = 0; i != 9; i++) draw_block(bx, by++);
}
void draw_row(uint8_t by) {
    uint8_t i, bx = px - 5;
    for (i = 0; i != 11; i++) draw_block(bx++, by);
}
void redraw_all(void) {
    uint8_t i, by = py - 4;
    for (i = 0; i != 9; i++) draw_row(by++);
}

void gen_world(void) {
    static uint8_t g[81], f[81];
    uint8_t x, y, cx, rx, ry, i, b, r, adx, ady, d;
    int16_t l, rr, v, dv, fl, fr, fv, dfv, h, fo;
    uint8_t *p;

    for (i = 0; i != 81; i++) {
        g[i] = rnd();
        f[i] = rnd();
    }
    for (y = 0; y != 128; y++) {
        ry = y & 15;
        p = wptr(0, y);
        ady = y < 64 ? 64 - y : y - 64;
        x = 0;
        for (cx = 0; cx != 8; cx++) {
            i = (y >> 4) * 9 + cx;
            l = g[i] + ((((int16_t)g[i + 9] - (int16_t)g[i]) * ry) >> 4);
            rr = g[i + 1] + ((((int16_t)g[i + 10] - (int16_t)g[i + 1]) * ry) >> 4);
            fl = f[i] + ((((int16_t)f[i + 9] - (int16_t)f[i]) * ry) >> 4);
            fr = f[i + 1] + ((((int16_t)f[i + 10] - (int16_t)f[i + 1]) * ry) >> 4);
            v = l << 4;
            dv = rr - l;
            fv = fl << 4;
            dfv = fr - fl;
            for (rx = 0; rx != 16; rx++, x++) {
                h = v >> 4;
                fo = fv >> 4;
                v += dv;
                fv += dfv;
                adx = x < 64 ? 64 - x : x - 64;
                d = adx > ady ? adx + (ady >> 1) : ady + (adx >> 1);
                if (d > 58) h -= (int16_t)(d - 58) << 3;
                h += rnd() & 7;
                r = rnd();
                if (h < 82 || x < 2 || x > 125 || y < 2 || y > 125) b = B_WATER;
                else if (h < 90) b = B_SAND;
                else if (h < 166) {
                    b = B_GRASS;
                    if (r < (fo > 170 ? 120 : (fo > 120 ? 28 : 5))) b = B_TREE;
                    else if (r > 232) b = B_TGRASS;
                } else {
                    b = B_STONE;
                    if (h >= 192 && r < 8) b = B_DIAMOND;
                    else if (h >= 176 && r < 26) b = B_IRONORE;
                    else if (r < 52) b = B_COAL;
                }
                *p++ = b;
            }
        }
    }
    /* spawn: a grass tile near the centre */
    spawnx = 64;
    spawny = 64;
    for (i = 0; i != 255; i++) {
        x = 44 + (rnd() & 31) + (rnd() & 7);
        y = 44 + (rnd() & 31) + (rnd() & 7);
        if (get_block(x, y) == B_GRASS) {
            spawnx = x;
            spawny = y;
            break;
        }
    }
    *wptr(spawnx, spawny) = B_GRASS;
}

/* ------------------------------------------------------------------ save */
#define SAVE_BASE ((uint8_t *)0xA000u)
void save_state(void) {
    uint8_t *p = SAVE_BASE;
    uint8_t i;
    SWITCH_RAM(2);
    *p++ = 'M'; *p++ = 'B'; *p++ = '0'; *p++ = '1';
    *p++ = px; *p++ = py; *p++ = pdir; *p++ = hp; *p++ = sel;
    *p++ = spawnx; *p++ = spawny;
    *p++ = (uint8_t)gtime; *p++ = (uint8_t)(gtime >> 8);
    for (i = 0; i != N_ITEMS; i++) *p++ = inv[i];
}
uint8_t has_save(void) {
    uint8_t *p = SAVE_BASE;
    SWITCH_RAM(2);
    return p[0] == 'M' && p[1] == 'B' && p[2] == '0' && p[3] == '1';
}
void load_state(void) {
    uint8_t *p = SAVE_BASE + 4;
    uint8_t i;
    SWITCH_RAM(2);
    px = *p++; py = *p++; pdir = *p++ & 3; hp = *p++; sel = *p++;
    spawnx = *p++; spawny = *p++;
    gtime = *p++;
    gtime |= (uint16_t)(*p++) << 8;
    for (i = 0; i != N_ITEMS; i++) inv[i] = *p++;
    if (sel >= N_ITEMS) sel = 0;
    if (!hp || hp > MAX_HP) hp = MAX_HP;
}

/* ------------------------------------------------------------------ HUD */
void hud_hearts(void) {
    uint8_t i, h = hp;
    for (i = 0; i != 5; i++) {
        if (h >= 2) { tbuf[i] = T_HEART_FULL; h -= 2; }
        else if (h == 1) { tbuf[i] = T_HEART_HALF; h = 0; }
        else tbuf[i] = T_HEART_EMPTY;
    }
    set_win_tiles(0, 0, 5, 1, tbuf);
}
void hud_time(void) {
    set_win_tile_xy(19, 0, phase == PH_NIGHT ? T_MOON : T_SUN);
}
void hud_item(void) {
    uint8_t x;
    wclear(1, 1);
    msg_timer = 0;
    if (!sel) {
        wtext(0, 1, "- EMPTY HAND");
        return;
    }
    set_win_tile_xy(0, 1, item_icon[sel]);
    if (cgb) {
        VBK_REG = 1;
        set_win_tile_xy(0, 1, item_attr[sel]);
        VBK_REG = 0;
    }
    wtext(2, 1, item_name[sel]);
    x = wtext(16, 1, "x");
    wnum(x, 1, inv[sel]);
}
void hud_msg(const char *s) {
    wclear(1, 1);
    wtext(0, 1, s);
    msg_timer = 100;
}
void hud_all(void) {
    wclear(0, 2);
    hud_hearts();
    hud_time();
    hud_item();
}

void set_phase(uint8_t ph) {
    phase = ph;
    if (cgb) set_bkg_palette(0, 8, pal_bg[ph]);
    else BGP_REG = ph == PH_NIGHT ? 0xF9 : 0xE4;
}
uint8_t time_phase(void) {
    if (gtime < 320) return PH_DAY;
    if (gtime < 352) return PH_DUSK;
    if (gtime < 480) return PH_NIGHT;
    return PH_DUSK;
}

/* ------------------------------------------------------------------ inventory */
void add_item(uint8_t it, uint8_t n) {
    if (!it) return;
    inv[it] += n;
    if (inv[it] > 99) inv[it] = 99;
    if (!sel) sel = it;
    if (!msg_timer) hud_item();
}
void next_item(void) {
    uint8_t i, s = sel;
    for (i = 0; i != N_ITEMS; i++) {
        if (++s >= N_ITEMS) s = 1;
        if (inv[s]) { sel = s; hud_item(); return; }
    }
    sel = 0;
    hud_item();
}
uint8_t pick_tier(void) {
    if (inv[I_IPICK]) return 3;
    if (inv[I_SPICK]) return 2;
    if (inv[I_WPICK]) return 1;
    return 0;
}
uint8_t sword_dmg(void) {
    if (inv[I_DSWORD]) return 6;
    if (inv[I_ISWORD]) return 4;
    if (inv[I_SSWORD]) return 3;
    if (inv[I_WSWORD]) return 2;
    return 1;
}
uint8_t near_block(uint8_t b) {
    uint8_t i, j;
    for (j = 0; j != 5; j++)
        for (i = 0; i != 5; i++)
            if (get_block(px - 2 + i, py - 2 + j) == b) return 1;
    return 0;
}
uint8_t can_craft(const recipe_t *r) {
    if (inv[r->in1] < r->n1) return 0;
    if (r->in2 && inv[r->in2] < r->n2) return 0;
    if (inv[r->out] + r->n > 99) return 0;
    if (r->station == 1 && !near_block(B_BENCH)) return 0;
    if (r->station == 2 && !near_block(B_FURNACE)) return 0;
    return 1;
}

/* ------------------------------------------------------------------ menu */
uint8_t wait_edge(void) {
    uint8_t j, e;
    vsync();
    j = joypad();
    e = j & ~prev_joy;
    prev_joy = j;
    return e;
}

void menu_need(uint8_t y, uint8_t it, uint8_t n) {
    uint8_t x;
    if (!it) return;
    x = wnum(0, y, n);
    x = wtext(x + 1, y, item_name[it]);
    x = wtext(x + 1, y, "(");
    x = wnum(x, y, inv[it]);
    wtext(x, y, ")");
}

void menu(void) {
    static uint8_t list[N_ITEMS];
    uint8_t page = 0, cur = 0, n = 0, redraw = 1, e, i, x;
    const recipe_t *r;

    save_state();
    HIDE_SPRITES;
    wclear(0, 18);
    move_win(7, 0);
    prev_joy = 0xFF;
    while (1) {
        if (redraw) {
            redraw = 0;
            wclear(0, 18);
            if (page == 0) {
                wtext(0, 0, "< CRAFT >   A:MAKE");
                n = N_RECIPES;
                for (i = 0; i != N_RECIPES; i++) {
                    r = &recipes[i];
                    if (i == cur) wtext(0, 2 + i, ">");
                    if (can_craft(r)) wtext(1, 2 + i, "*");
                    x = wtext(3, 2 + i, item_name[r->out]);
                    if (r->n > 1) {
                        x = wtext(x + 1, 2 + i, "x");
                        wnum(x, 2 + i, r->n);
                    }
                }
                r = &recipes[cur];
                menu_need(15, r->in1, r->n1);
                menu_need(16, r->in2, r->n2);
                if (r->station == 1) wtext(0, 17, near_block(B_BENCH) ? "AT WORKBENCH: OK" : "NEED WORKBENCH NEAR");
                else if (r->station == 2) wtext(0, 17, near_block(B_FURNACE) ? "AT FURNACE: OK" : "NEED FURNACE NEAR");
                else wtext(0, 17, "BY HAND");
            } else {
                wtext(0, 0, "< ITEMS >   A:HOLD");
                n = 0;
                for (i = 1; i != N_ITEMS; i++)
                    if (inv[i]) list[n++] = i;
                if (!n) wtext(2, 3, "NOTHING YET");
                if (cur >= n) cur = 0;
                for (i = 0; i != n && i != 16; i++) {
                    if (i == cur) wtext(0, 2 + i, ">");
                    set_win_tile_xy(2, 2 + i, item_icon[list[i]]);
                    if (cgb) {
                        VBK_REG = 1;
                        set_win_tile_xy(2, 2 + i, item_attr[list[i]]);
                        VBK_REG = 0;
                    }
                    wtext(4, 2 + i, item_name[list[i]]);
                    x = wtext(16, 2 + i, "x");
                    wnum(x, 2 + i, inv[list[i]]);
                }
            }
        }
        e = wait_edge();
        if (e & (J_START | J_B)) break;
        if (e & (J_LEFT | J_RIGHT)) { page ^= 1; cur = 0; redraw = 1; }
        if ((e & J_DOWN) && n) { if (++cur >= n) cur = 0; redraw = 1; }
        if ((e & J_UP) && n) { cur = cur ? cur - 1 : n - 1; redraw = 1; }
        if (e & J_A) {
            if (page == 0) {
                r = &recipes[cur];
                if (can_craft(r)) {
                    inv[r->in1] -= r->n1;
                    if (r->in2) inv[r->in2] -= r->n2;
                    inv[r->out] += r->n;
                    sfx_tone(0x83, 0x07);
                    redraw = 1;
                } else sfx_noise(0x81, 0x70);
            } else if (n) {
                sel = list[cur];
                break;
            }
        }
    }
    if (sel && !inv[sel]) sel = 0;
    save_state();
    hud_all();
    move_win(7, 128);
    SHOW_SPRITES;
    prev_joy = 0xFF;
}

/* ------------------------------------------------------------------ mobs */
uint8_t mob_at(uint8_t x, uint8_t y) {
    uint8_t i;
    for (i = 0; i != N_MOBS; i++)
        if (m_on[i] && m_x[i] == x && m_y[i] == y) return i + 1;
    return 0;
}

void die(void);

void hurt_player(void) {
    if (hurt_timer) return;
    hurt_timer = 50;
    sfx_tone(0x20, 0x02);
    if (hp) hp--;
    hud_hearts();
    if (!hp) die();
}

void spawn_mob(void) {
    uint8_t i, j, k, x, y;
    int8_t ox, oy;
    for (i = 0; i != N_MOBS; i++)
        if (!m_on[i]) break;
    if (i == N_MOBS) return;
    ox = (int8_t)(rnd() & 15) - 8;
    oy = (int8_t)(rnd() & 15) - 8;
    if (ox > -6 && ox < 6 && oy > -5 && oy < 5) return; /* on screen */
    x = px + ox;
    y = py + oy;
    if (!WALKABLE(get_block(x, y)) || mob_at(x, y)) return;
    for (j = 0; j != 7; j++) /* torches keep them away */
        for (k = 0; k != 7; k++)
            if (get_block(x - 3 + k, y - 3 + j) == B_TORCH) return;
    m_on[i] = 1;
    m_x[i] = x;
    m_y[i] = y;
    m_dir[i] = 0;
    m_sub[i] = 0;
    m_hp[i] = 6;
    m_wait[i] = 20;
    m_flash[i] = 0;
}

uint8_t mob_try(uint8_t i, uint8_t d) {
    uint8_t nx = m_x[i] + DX[d], ny = m_y[i] + DY[d];
    m_dir[i] = d;
    if (nx == px && ny == py) return 0;
    if (!WALKABLE(get_block(nx, ny)) || mob_at(nx, ny)) return 0;
    m_x[i] = nx;
    m_y[i] = ny;
    m_sub[i] = 16;
    m_wait[i] = 6;
    return 1;
}

void update_mobs(void) {
    uint8_t i, adx, ady, dh, dv;
    int8_t dx, dy;
    for (i = 0; i != N_MOBS; i++) {
        if (!m_on[i]) continue;
        if (m_flash[i]) m_flash[i]--;
        if (m_sub[i]) { m_sub[i]--; continue; }
        if (phase == PH_DAY && !(tick & 31)) { /* burns in daylight */
            m_flash[i] = 8;
            if (m_hp[i] <= 1) { m_on[i] = 0; continue; }
            m_hp[i]--;
        }
        if (m_wait[i]) { m_wait[i]--; continue; }
        dx = (int8_t)(px - m_x[i]);
        dy = (int8_t)(py - m_y[i]);
        adx = dx < 0 ? -dx : dx;
        ady = dy < 0 ? -dy : dy;
        if (adx > 11 || ady > 11) { m_on[i] = 0; continue; }
        dh = dx < 0 ? 2 : 3;
        dv = dy < 0 ? 1 : 0;
        if (adx + ady == 1) {
            m_dir[i] = adx ? dh : dv;
            hurt_player();
            m_wait[i] = 45;
            continue;
        }
        if (adx >= ady) {
            if (!mob_try(i, dh) && (!ady || !mob_try(i, dv))) m_wait[i] = 20;
        } else {
            if (!mob_try(i, dv) && (!adx || !mob_try(i, dh))) m_wait[i] = 20;
        }
    }
}

/* ------------------------------------------------------------------ player */
void die(void) {
    uint8_t i;
    for (i = 0; i != N_MOBS; i++) m_on[i] = 0;
    px = spawnx;
    py = spawny;
    psub = 0;
    hp = MAX_HP;
    hurt_timer = 0;
    if (!WALKABLE(get_block(px, py))) set_block(px, py, B_DIRT);
    redraw_all();
    hud_hearts();
    hud_msg("YOU DIED! RESPAWN");
    save_state();
}

void break_block(uint8_t x, uint8_t y, uint8_t b) {
    set_block(x, y, blk_floor[b]);
    add_item(blk_drop[b], 1);
    if (b == B_TREE && rnd() < 70) add_item(I_APPLE, 1);
    sfx_noise(0xF2, 0x55);
    mine_hits = 0;
}

void use_item(uint8_t tx, uint8_t ty) {
    uint8_t b, t;
    if (!sel || !inv[sel]) return;
    if (sel == I_APPLE) {
        if (hp >= MAX_HP) return;
        hp += 2;
        if (hp > MAX_HP) hp = MAX_HP;
        hud_hearts();
        sfx_tone(0x06, 0x07);
    } else {
        b = item_block[sel];
        if (!b) return;
        t = get_block(tx, ty);
        if (mob_at(tx, ty)) return;
        if (t == B_WATER) {
            if (sel != I_PLANK) return;
            b = B_BRIDGE;
        } else if (!WALKABLE(t) || t == B_BRIDGE) return;
        set_block(tx, ty, b);
        sfx_tone(0x40, 0x06);
    }
    inv[sel]--;
    if (!inv[sel]) next_item();
    else hud_item();
}

void update_player(uint8_t joy) {
    uint8_t d, nx, ny, b, m, need, e = joy & ~prev_joy;

    if (hurt_timer) hurt_timer--;
    if (atk_cd) atk_cd--;
    if (mine_cd) mine_cd--;
    if (turn_wait) turn_wait--;

    if (psub) {
        psub -= 2;
        return;
    }
    if (e & J_START) { menu(); return; }
    if (e & J_SELECT) next_item();

    d = 0xFF;
    if (joy & J_DOWN) d = 0;
    else if (joy & J_UP) d = 1;
    else if (joy & J_LEFT) d = 2;
    else if (joy & J_RIGHT) d = 3;
    if (d != 0xFF) {
        if (d != pdir) {
            pdir = d;
            turn_wait = 6;
            mine_hits = 0;
        } else if (!turn_wait) {
            nx = px + DX[d];
            ny = py + DY[d];
            if (WALKABLE(get_block(nx, ny)) && !mob_at(nx, ny)) {
                px = nx;
                py = ny;
                if (d == 0) draw_row(py + 4);
                else if (d == 1) draw_row(py - 4);
                else if (d == 2) draw_col(px - 5);
                else draw_col(px + 5);
                psub = 16;
                mine_hits = 0;
                return;
            }
        }
    }

    nx = px + DX[pdir];
    ny = py + DY[pdir];
    if (e & J_B) use_item(nx, ny);
    if (joy & J_A) {
        m = mob_at(nx, ny);
        if (m) {
            if (!atk_cd) {
                atk_cd = 18;
                m--;
                d = sword_dmg();
                m_flash[m] = 12;
                m_wait[m] = 25;
                sfx_noise(0xC1, 0x33);
                if (m_hp[m] <= d) m_on[m] = 0;
                else m_hp[m] -= d;
            }
            return;
        }
        b = get_block(nx, ny);
        if (!blk_hard[b]) { mine_hits = 0; return; }
        if (nx != mine_x || ny != mine_y) {
            mine_x = nx;
            mine_y = ny;
            mine_hits = 0;
        }
        if (mine_cd) return;
        d = pick_tier();
        if (d < blk_tier[b]) {
            hud_msg(blk_tier[b] == 1 ? "NEED A WOOD PICK" : (blk_tier[b] == 2 ? "NEED A STONE PICK" : "NEED AN IRON PICK"));
            sfx_noise(0x81, 0x70);
            mine_cd = 40;
            return;
        }
        need = blk_hard[b];
        if (blk_tier[b]) need -= d << 1;
        mine_cd = 10;
        mine_hits++;
        sfx_noise(0x71, 0x62);
        if (mine_hits >= need) break_block(nx, ny, b);
    } else mine_hits = 0;
}

/* ------------------------------------------------------------------ sprites */
void draw_actor(uint8_t spr, uint8_t base, uint8_t flip, uint8_t pal, uint8_t x, uint8_t y) {
    if (flip) {
        set_sprite_tile(spr, base + 2);
        set_sprite_tile(spr + 1, base);
        pal |= S_FLIPX;
    } else {
        set_sprite_tile(spr, base);
        set_sprite_tile(spr + 1, base + 2);
    }
    set_sprite_prop(spr, pal);
    set_sprite_prop(spr + 1, pal);
    move_sprite(spr, x, y);
    move_sprite(spr + 1, x + 8, y);
}

void actor_frame(uint8_t spr, uint8_t dir, uint8_t step, uint8_t pal, uint8_t x, uint8_t y) {
    if (dir == 0) draw_actor(spr, S_DOWN, step, pal, x, y);
    else if (dir == 1) draw_actor(spr, S_UP, step, pal, x, y);
    else draw_actor(spr, step ? S_SIDEB : S_SIDEA, dir == 2, pal, x, y);
}

void draw_sprites(void) {
    uint8_t i, s, t;
    int16_t sx, sy;

    camx = ((int16_t)px << 4) - 72 - DX[pdir] * (int16_t)psub;
    camy = ((int16_t)py << 4) - 56 - DY[pdir] * (int16_t)psub;
    SCX_REG = (uint8_t)camx;
    SCY_REG = (uint8_t)camy;

    if (hurt_timer & 4) { hide_sprite(0); hide_sprite(1); }
    else actor_frame(0, pdir, (psub >> 3) & 1, 0, 80, 72);

    /* target cursor */
    if (psub) { hide_sprite(2); hide_sprite(3); }
    else {
        t = (mine_hits & 1) ? S_CUR2 : S_CUR;
        set_sprite_tile(2, t);
        set_sprite_tile(3, t);
        set_sprite_prop(2, 2);
        set_sprite_prop(3, 2 | S_FLIPX);
        sx = 80 + (DX[pdir] << 4);
        sy = 72 + (DY[pdir] << 4);
        move_sprite(2, sx, sy);
        move_sprite(3, sx + 8, sy);
    }

    for (i = 0; i != N_MOBS; i++) {
        s = 4 + (i << 1);
        if (!m_on[i] || (m_flash[i] & 2)) { hide_sprite(s); hide_sprite(s + 1); continue; }
        sx = ((int16_t)m_x[i] << 4) - DX[m_dir[i]] * (int16_t)m_sub[i] - camx;
        sy = ((int16_t)m_y[i] << 4) - DY[m_dir[i]] * (int16_t)m_sub[i] - camy;
        if (sx <= -16 || sx >= 160 || sy <= -16 || sy > 112) { hide_sprite(s); hide_sprite(s + 1); continue; }
        actor_frame(s, m_dir[i], (m_sub[i] >> 3) & 1, 1, (uint8_t)(sx + 8), (uint8_t)(sy + 16));
    }
}

/* ------------------------------------------------------------------ main */
void title(void) {
    uint8_t e, s;
    uint16_t n = 0;
    wclear(0, 18);
    move_win(7, 0);
    s = has_save();
    wtext(3, 4, "M I N E B O Y");
    wtext(0, 6, "DIG. CRAFT. SURVIVE.");
    wtext(2, 10, s ? "START:  CONTINUE" : "START:  NEW WORLD");
    if (s) wtext(2, 12, "SELECT: NEW WORLD");
    wtext(0, 15, "A:DIG  B:PLACE/USE");
    wtext(0, 16, "SELECT:ITEM START:");
    wtext(0, 17, "       CRAFT MENU");
    DISPLAY_ON;
    prev_joy = 0xFF;
    while (1) {
        e = wait_edge();
        n++;
        if (e & J_START) break;
        if ((e & J_SELECT) && s) { s = 0; break; }
    }
    if (s) {
        load_state();
    } else {
        rs = (n << 3) ^ ((uint16_t)DIV_REG << 8) ^ 0x5EEDu;
        if (!rs) rs = 1;
        wclear(0, 18);
        wtext(3, 8, "BUILDING WORLD");
        gen_world();
        for (e = 0; e != N_ITEMS; e++) inv[e] = 0;
        px = spawnx;
        py = spawny;
        pdir = 0;
        hp = MAX_HP;
        sel = 0;
        gtime = 0;
        save_state();
    }
}

void main(void) {
    uint8_t joy;

    cgb = (_cpu == CGB_TYPE);
    DISPLAY_OFF;
    if (cgb) {
        cpu_fast();
        set_sprite_palette(0, 3, pal_spr);
        set_bkg_palette(0, 8, pal_bg[0]);
    } else {
        BGP_REG = 0xE4;
        OBP0_REG = 0xE4;
    }
    NR52_REG = 0x80;
    NR50_REG = 0x77;
    NR51_REG = 0xFF;
    ENABLE_RAM;
    set_bkg_data(0, N_BG_TILES, bg_tiles);
    set_sprite_data(0, N_SPR_TILES, spr_tiles);
    SPRITES_8x16;
    SHOW_BKG;
    SHOW_WIN;

    title();

    DISPLAY_OFF;
    psub = 0;
    set_phase(time_phase());
    redraw_all();
    hud_all();
    move_win(7, 128);
    draw_sprites();
    SHOW_SPRITES;
    DISPLAY_ON;
    prev_joy = 0xFF;

    while (1) {
        vsync();
        draw_sprites();
        joy = joypad();
        update_player(joy);
        prev_joy = joy;
        update_mobs();

        tick++;
        if (!(tick & 31)) {
            /* animate water */
            water_frame ^= 1;
            set_bkg_data(WATER_TILE, 1, water_frame ? water_alt : bg_tiles + (WATER_TILE << 4));
            if (++gtime >= 512) gtime = 0;
            joy = time_phase();
            if (joy != phase) {
                set_phase(joy);
                hud_time();
                if (joy == PH_NIGHT) hud_msg("NIGHT FALLS...");
            }
            if (!(gtime & 15)) {
                if (hp < MAX_HP && phase != PH_NIGHT) { hp++; hud_hearts(); }
                save_state();
            }
        }
        if (phase == PH_NIGHT && !(tick & 63)) spawn_mob();
        if (msg_timer && !--msg_timer) hud_item();
    }
}
