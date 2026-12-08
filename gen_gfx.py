#!/usr/bin/env python3
"""Generates gfx.c / gfx.h (tiles, palettes, block tables) from ASCII art."""
import random

def rows(s):
    return [r.strip() for r in s.strip().splitlines() if r.strip()]

def tile_bytes(px):  # px: 8 rows of 8 ints 0..3
    out = []
    for r in px:
        lo = hi = 0
        for i, v in enumerate(r):
            lo |= (v & 1) << (7 - i)
            hi |= ((v >> 1) & 1) << (7 - i)
        out += [lo, hi]
    return bytes(out)

def parse(art, w, h, sub=None):
    rs = rows(art)
    assert len(rs) == h, (len(rs), art)
    img = []
    for r in rs:
        assert len(r) == w, (r, len(r))
        row = []
        for c in r:
            if sub and c in sub: c = sub[c]
            row.append(0 if c == '.' else int(c))
        img.append(row)
    return img

def cut(img, x, y):
    return [r[x:x+8] for r in img[y:y+8]]

def tex(seed, base, specks):
    rnd = random.Random(seed)
    t = [[base]*8 for _ in range(8)]
    for col, n in specks:
        for _ in range(n):
            t[rnd.randrange(8)][rnd.randrange(8)] = col
    return t

# ---------------------------------------------------------------- BG tiles
bg = []          # list of bytes
bg_index = {}
def add_bg(px):
    b = tile_bytes(px)
    if b in bg_index: return bg_index[b]
    bg_index[b] = len(bg); bg.append(b)
    return bg_index[b]

def blk8(a, b=None, c=None, d=None):
    a_i = add_bg(a); b_i = add_bg(b) if b else a_i
    c_i = add_bg(c) if c else b_i; d_i = add_bg(d) if d else a_i
    return [a_i, b_i, c_i, d_i]

def blk16(art, sub=None):
    img = parse(art, 16, 16, sub)
    return [add_bg(cut(img, 0, 0)), add_bg(cut(img, 8, 0)), add_bg(cut(img, 0, 8)), add_bg(cut(img, 8, 8))]

STONE = parse("""
11111113
10001113
11111113
33333333
11131111
00131100
11131111
33333333
""", 8, 8)
def ore(seed):
    rnd = random.Random(seed)
    t = [r[:] for r in STONE]
    for (x, y) in [(1, 0), (5, 1), (0, 5), (5, 5)]:
        x += rnd.randrange(2)
        for dx in (0, 1):
            for dy in (0, 1):
                t[(y+dy) % 8][(x+dx) % 8] = 2
    return t

water_a = parse("""
11111111
11001111
10110011
11111111
11111111
11110011
00101100
11111111
""", 8, 8)
water_b = parse("""
11111111
11110011
00101100
11111111
11111111
11001111
10110011
11111111
""", 8, 8)

P_GRASS, P_WOOD, P_SAND, P_WATER, P_STONE, P_IRON, P_DIAM, P_HUD = range(8)

blocks = []   # (name, tiles[4], palette)
def B(name, tiles, pal): blocks.append((name, tiles, pal))

B('GRASS', blk8(tex(1, 1, [(0, 5), (2, 2)]), tex(2, 1, [(0, 4), (2, 3)])), P_GRASS)
tg = parse("""
11111111
12111211
12121211
11121111
11111121
11211121
21212111
11211111
""", 8, 8)
B('TGRASS', blk8(tg, tex(1, 1, [(0, 5), (2, 2)])), P_GRASS)
B('DIRT', blk8(tex(3, 1, [(2, 6), (0, 3)]), tex(4, 1, [(2, 5), (0, 4)])), P_WOOD)
B('SAND', blk8(tex(5, 0, [(1, 6)]), tex(6, 0, [(1, 5), (2, 1)])), P_SAND)
WATER_TILE = add_bg(water_a)
B('WATER', [WATER_TILE]*4, P_WATER)
B('CAVE', blk8(tex(7, 2, [(3, 6), (1, 2)]), tex(8, 2, [(3, 5), (1, 3)])), P_STONE)
B('BRIDGE', blk8(parse("""
12111211
12111211
12111211
12111211
12111211
12111211
22222222
12111211
""", 8, 8)), P_WOOD)
B('TREE', blk16("""
1111122222211111
1112222002222111
1122200222222211
1222022222222221
1220222222222221
2222222222212222
2222222222122222
2222222221222222
2222222222222222
1222222222222221
1222212222222221
1122222222222211
1111222332222111
1111113333111111
1111113333111111
1111133333311111
"""), P_GRASS)
B('STONE', blk8(STONE), P_STONE)
B('COAL', blk8(ore(11), ore(12)), P_STONE)
B('IRONORE', blk8(ore(13), ore(14)), P_IRON)
B('DIAMOND', blk8(ore(15), ore(16)), P_DIAM)
B('PLANKS', blk8(parse("""
00000003
11111113
11111113
33333333
00030000
11131111
11131111
33333333
""", 8, 8)), P_WOOD)
B('COBBLE', blk8(parse("""
30003300
00000300
00000033
33003330
00330000
00030000
00033003
33300330
""", 8, 8)), P_STONE)
B('BENCH', blk16("""
3333333333333333
3000000000000003
3011111111111103
3013111111131103
3011311111311103
3011131113111103
3011113131111103
3011111311111103
3011113131111103
3011131113111103
3011311111311103
3013111111131103
3011111111111103
3000000000000003
3222222222222223
3333333333333333
"""), P_WOOD)
B('FURNACE', blk16("""
3333333333333333
3000000000000003
3011111111111103
3011111111111103
3013333333333103
3013333333333103
3011111111111103
3011111111111103
3013333333333103
3013322332233103
3013222222223103
3013222222223103
3013333333333103
3011111111111103
3000000000000003
3333333333333333
"""), P_IRON)
B('TORCH', blk16("""
3333333333333333
3333333003333333
3333330110333333
3333301111033333
3333301221033333
3333301221033333
3333330220333333
3333333223333333
3333333223333333
3333333223333333
3333333223333333
3333333223333333
3333333223333333
3333332222333333
3333322222233333
3333333333333333
"""), P_SAND)

# ---------------------------------------------------------------- HUD tiles
def hud(art, sub=None): return add_bg(parse(art, 8, 8, sub))
HEART = """
00000000
01101100
11311110
11111110
11111110
01111100
00111000
00010000
"""
T_HEART_FULL = hud(HEART)
himg = parse(HEART, 8, 8)
T_HEART_HALF = add_bg([[ (2 if (v and x >= 4) else v) for x, v in enumerate(r)] for r in himg])
T_HEART_EMPTY = add_bg([[ (2 if v else 0) for v in r] for r in himg])
T_SUN = hud("""
00030000
03000030
00333300
00333300
30333303
00333300
03000030
00030000
""")
T_MOON = hud("""
00033000
00330000
03320000
03320000
03320000
03332030
00333300
00033000
""")

PICK = """
33333333
33HHHH33
3H333SH3
3333S3H3
333S33H3
33S33333
3S333333
33333333
"""
SWORD = """
33333333
333333H3
33333HH3
3333HH33
3S3HH333
33SH3333
3S3S3333
33333333
"""
items = [('NONE', None, P_HUD, '-')]
def I(name, art, pal, label, sub=None): items.append((name, hud(art, sub), pal, label))
I('WOOD', """
33333333
32222223
32111123
32122123
32122123
32111123
32222223
33333333
""", P_WOOD, 'WOOD')
I('PLANK', """
33333333
30000003
31111113
33333333
30000003
31111113
33333333
33333333
""", P_WOOD, 'PLANK')
I('STICK', """
33333333
33333303
33333013
33330133
33301333
33013333
30133333
33333333
""", P_WOOD, 'STICK')
I('COBBLE', """
33333333
30013003
30113013
33333333
30130013
31130113
33333333
33333333
""", P_STONE, 'COBBLE')
I('COAL', """
33333333
33322333
33221233
32212223
32222123
33222233
33322333
33333333
""", P_STONE, 'COAL')
I('IRONORE', """
33333333
31111113
31221113
31221213
31112213
31211113
31111113
33333333
""", P_IRON, 'IRON ORE')
I('IRON', """
33333333
33333333
33000003
30000013
30000113
31111133
33333333
33333333
""", P_IRON, 'IRON INGOT')
I('DIAMOND', """
33333333
33322333
33200233
32022223
32222223
33222233
33322333
33333333
""", P_DIAM, 'DIAMOND')
I('BENCH', """
33333333
30000003
30131103
30313103
30131103
30000003
32222223
33333333
""", P_WOOD, 'WORKBENCH')
I('FURNACE', """
33333333
30000003
30111103
30333303
30322303
30222203
30000003
33333333
""", P_IRON, 'FURNACE')
I('TORCH', """
33333333
33303333
33010333
33121333
33323333
33323333
33323333
33333333
""", P_SAND, 'TORCH')
I('APPLE', """
00000000
00002000
00020000
00111100
01131110
01111110
01111110
00111100
""", P_HUD, 'APPLE')
I('WPICK', PICK, P_WOOD, 'WOOD PICK', {'H': '0', 'S': '2'})
I('SPICK', PICK, P_STONE, 'STONE PICK', {'H': '0', 'S': '2'})
I('IPICK', PICK, P_IRON, 'IRON PICK', {'H': '0', 'S': '2'})
I('WSWORD', SWORD, P_WOOD, 'WOOD SWORD', {'H': '0', 'S': '2'})
I('SSWORD', SWORD, P_STONE, 'STONE SWORD', {'H': '0', 'S': '2'})
I('ISWORD', SWORD, P_IRON, 'IRON SWORD', {'H': '0', 'S': '2'})
I('DSWORD', SWORD, P_DIAM, 'DIAM SWORD', {'H': '2', 'S': '1'})

# ---------------------------------------------------------------- font
FONT = {
'A':"01110 10001 10001 11111 10001 10001 10001",'B':"11110 10001 10001 11110 10001 10001 11110",
'C':"01110 10001 10000 10000 10000 10001 01110",'D':"11110 10001 10001 10001 10001 10001 11110",
'E':"11111 10000 10000 11110 10000 10000 11111",'F':"11111 10000 10000 11110 10000 10000 10000",
'G':"01110 10001 10000 10111 10001 10001 01111",'H':"10001 10001 10001 11111 10001 10001 10001",
'I':"01110 00100 00100 00100 00100 00100 01110",'J':"00111 00010 00010 00010 00010 10010 01100",
'K':"10001 10010 10100 11000 10100 10010 10001",'L':"10000 10000 10000 10000 10000 10000 11111",
'M':"10001 11011 10101 10101 10001 10001 10001",'N':"10001 11001 10101 10011 10001 10001 10001",
'O':"01110 10001 10001 10001 10001 10001 01110",'P':"11110 10001 10001 11110 10000 10000 10000",
'Q':"01110 10001 10001 10001 10101 10010 01101",'R':"11110 10001 10001 11110 10100 10010 10001",
'S':"01111 10000 10000 01110 00001 00001 11110",'T':"11111 00100 00100 00100 00100 00100 00100",
'U':"10001 10001 10001 10001 10001 10001 01110",'V':"10001 10001 10001 10001 10001 01010 00100",
'W':"10001 10001 10001 10101 10101 11011 10001",'X':"10001 10001 01010 00100 01010 10001 10001",
'Y':"10001 10001 01010 00100 00100 00100 00100",'Z':"11111 00001 00010 00100 01000 10000 11111",
'0':"01110 10001 10011 10101 11001 10001 01110",'1':"00100 01100 00100 00100 00100 00100 01110",
'2':"01110 10001 00001 00010 00100 01000 11111",'3':"11110 00001 00001 01110 00001 00001 11110",
'4':"00010 00110 01010 10010 11111 00010 00010",'5':"11111 10000 11110 00001 00001 10001 01110",
'6':"00110 01000 10000 11110 10001 10001 01110",'7':"11111 00001 00010 00100 01000 01000 01000",
'8':"01110 10001 10001 01110 10001 10001 01110",'9':"01110 10001 10001 01111 00001 00010 01100",
':':"00000 00100 00100 00000 00100 00100 00000",'x':"00000 00000 10001 01010 00100 01010 10001",
'>':"01000 00100 00010 00001 00010 00100 01000",'<':"00010 00100 01000 10000 01000 00100 00010",
'-':"00000 00000 00000 11111 00000 00000 00000",'.':"00000 00000 00000 00000 00000 00110 00110",
'!':"00100 00100 00100 00100 00100 00000 00100",'/':"00001 00001 00010 00100 01000 10000 10000",
'*':"00000 10101 01110 11111 01110 10101 00000",'(':"00010 00100 01000 01000 01000 00100 00010",
')':"01000 00100 00010 00010 00010 00100 01000",
}
ORDER = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:x><-.!/*()"
FONT_BASE = len(bg)
for ch in ORDER:
    px = [[0]*8 for _ in range(8)]
    if ch != ' ':
        for y, r in enumerate(FONT[ch].split()):
            for x, c in enumerate(r):
                if c == '1': px[y][x+1] = 3
    bg.append(tile_bytes(px))   # no dedupe: keep font contiguous
PUNCT = ORDER[37:]

# ---------------------------------------------------------------- sprites
spr = []
def add_spr16(art):
    img = parse(art, 16, 16)
    base = len(spr)
    for x in (0, 8):
        spr.append(tile_bytes(cut(img, x, 0))); spr.append(tile_bytes(cut(img, x, 8)))
    return base
S_DOWN = add_spr16("""
....33333333....
...3333333333...
...3331111333...
...3111111113...
...3131111313...
...3111111113...
....31111113....
...3222222223...
..322222222223..
..312222222213..
..312222222213..
..3.22222222.3..
....33333333....
....333..333....
....333..333....
....333.........
""")
S_UP = add_spr16("""
....33333333....
...3333333333...
...3333333333...
...3333333333...
...3333333333...
...3133333313...
....33333333....
...3222222223...
..322222222223..
..312222222213..
..312222222213..
..3.22222222.3..
....33333333....
....333..333....
....333..333....
.........333....
""")
SIDE_TOP = """
.....3333333....
....333333333...
....333333113...
....333311113...
....333113113...
....333111111...
.....33111113...
.....3222223....
....32222223....
....32221223....
....32221223....
....32222223....
"""
S_SIDEA = add_spr16(SIDE_TOP + """
.....333333.....
.....333333.....
.....333333.....
.....3333333....
""")
S_SIDEB = add_spr16(SIDE_TOP + """
.....333333.....
....333..333....
...333....333...
...3333...3333..
""")
def add_spr_half(art):   # 8x16, mirrored at draw time
    img = parse(art, 8, 16)
    base = len(spr)
    spr.append(tile_bytes(cut(img, 0, 0))); spr.append(tile_bytes(cut(img, 0, 8)))
    return base
S_CUR = add_spr_half("""
333333..
311113..
313333..
313.....
313.....
333.....
........
........
........
........
333.....
313.....
313.....
313333..
311113..
333333..
""")
S_CUR2 = add_spr_half("""
........
........
..33333.
..31113.
..3133..
..313...
..333...
........
........
..333...
..313...
..3133..
..31113.
..33333.
........
........
""")

# ---------------------------------------------------------------- palettes
def rgb(h): return ((h >> 16) & 255, (h >> 8) & 255, h & 255)
BGPAL = [
 [0x8fd84a, 0x4faa2a, 0x1f6a1f, 0x4a2f12],
 [0xe0b070, 0xa8742c, 0x6a4416, 0x2a1808],
 [0xf8eeb0, 0xe8c860, 0xd08020, 0x503010],
 [0x70c0f8, 0x3080e0, 0x1850b0, 0x082060],
 [0xc8c8c8, 0x909090, 0x505050, 0x202020],
 [0xc8c8c8, 0x909090, 0xe8a070, 0x383838],
 [0xc8c8c8, 0x909090, 0x30e8e8, 0x383838],
 [0x101020, 0xe03030, 0x808080, 0xffffff],
]
SPRPAL = [
 [0, 0xf0c090, 0x3050c8, 0x201810],
 [0, 0x70b050, 0x206868, 0x102010],
 [0, 0xffffff, 0xf8e040, 0x000000],
]
def c555(c, m=(1, 1, 1)):
    r, g, b = rgb(c)
    r = min(31, int(r * m[0]) >> 3); g = min(31, int(g * m[1]) >> 3); b = min(31, int(b * m[2]) >> 3)
    return r | (g << 5) | (b << 10)
PHASES = [(1, 1, 1), (0.85, 0.62, 0.70), (0.30, 0.36, 0.68)]

# ---------------------------------------------------------------- emit
def carr(bs): return ','.join('0x%02X' % b for b in bs)
assert len(bg) <= 128, len(bg)
with open('gfx.h', 'w') as h:
    h.write('#ifndef GFX_H\n#define GFX_H\n#include <stdint.h>\n')
    h.write('#define N_BG_TILES %d\n#define N_SPR_TILES %d\n' % (len(bg), len(spr)))
    for i, (n, _, _) in enumerate(blocks): h.write('#define B_%s %d\n' % (n, i))
    h.write('#define N_BLOCKS %d\n' % len(blocks))
    for i, (n, _, _, _) in enumerate(items): h.write('#define I_%s %d\n' % (n, i))
    h.write('#define N_ITEMS %d\n' % len(items))
    for n in ('T_HEART_FULL', 'T_HEART_HALF', 'T_HEART_EMPTY', 'T_SUN', 'T_MOON', 'WATER_TILE', 'FONT_BASE',
              'S_DOWN', 'S_UP', 'S_SIDEA', 'S_SIDEB', 'S_CUR', 'S_CUR2'):
        h.write('#define %s %d\n' % (n, globals()[n]))
    h.write('#define FONT_PUNCT "%s"\n' % PUNCT)
    h.write('extern const uint8_t bg_tiles[];\nextern const uint8_t spr_tiles[];\nextern const uint8_t water_alt[];\n')
    h.write('extern const uint8_t block_tiles[N_BLOCKS][4];\nextern const uint8_t block_attr[N_BLOCKS];\n')
    h.write('extern const uint8_t item_icon[N_ITEMS];\nextern const uint8_t item_attr[N_ITEMS];\n')
    h.write('extern const char * const item_name[N_ITEMS];\n')
    h.write('extern const uint16_t pal_bg[3][32];\nextern const uint16_t pal_spr[12];\n#endif\n')
with open('gfx.c', 'w') as c:
    c.write('#include "gfx.h"\n')
    c.write('const uint8_t bg_tiles[] = {\n%s\n};\n' % ',\n'.join(carr(t) for t in bg))
    c.write('const uint8_t spr_tiles[] = {\n%s\n};\n' % ',\n'.join(carr(t) for t in spr))
    c.write('const uint8_t water_alt[] = {%s};\n' % carr(tile_bytes(water_b)))
    c.write('const uint8_t block_tiles[N_BLOCKS][4] = {%s};\n' % ','.join('{%d,%d,%d,%d}' % tuple(t) for _, t, _ in blocks))
    c.write('const uint8_t block_attr[N_BLOCKS] = {%s};\n' % ','.join(str(p) for _, _, p in blocks))
    c.write('const uint8_t item_icon[N_ITEMS] = {%s};\n' % ','.join(str(FONT_BASE if t is None else t) for _, t, _, _ in items))
    c.write('const uint8_t item_attr[N_ITEMS] = {%s};\n' % ','.join(str(p) for _, _, p, _ in items))
    c.write('const char * const item_name[N_ITEMS] = {%s};\n' % ','.join('"%s"' % l for _, _, _, l in items))
    c.write('const uint16_t pal_bg[3][32] = {\n')
    for m in PHASES:
        vals = []
        for i, p in enumerate(BGPAL):
            vals += [c555(col, (1, 1, 1) if i == P_HUD else m) for col in p]
        c.write('{%s},\n' % ','.join('0x%04X' % v for v in vals))
    c.write('};\n')
    c.write('const uint16_t pal_spr[12] = {%s};\n' % ','.join('0x%04X' % c555(col) for p in SPRPAL for col in p))
print('bg tiles', len(bg), 'sprite tiles', len(spr), 'font base', FONT_BASE)
