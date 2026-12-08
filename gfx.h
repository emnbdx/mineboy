#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#define N_BG_TILES 103
#define N_SPR_TILES 20
#define B_GRASS 0
#define B_TGRASS 1
#define B_DIRT 2
#define B_SAND 3
#define B_WATER 4
#define B_CAVE 5
#define B_BRIDGE 6
#define B_TREE 7
#define B_STONE 8
#define B_COAL 9
#define B_IRONORE 10
#define B_DIAMOND 11
#define B_PLANKS 12
#define B_COBBLE 13
#define B_BENCH 14
#define B_FURNACE 15
#define B_TORCH 16
#define N_BLOCKS 17
#define I_NONE 0
#define I_WOOD 1
#define I_PLANK 2
#define I_STICK 3
#define I_COBBLE 4
#define I_COAL 5
#define I_IRONORE 6
#define I_IRON 7
#define I_DIAMOND 8
#define I_BENCH 9
#define I_FURNACE 10
#define I_TORCH 11
#define I_APPLE 12
#define I_WPICK 13
#define I_SPICK 14
#define I_IPICK 15
#define I_WSWORD 16
#define I_SSWORD 17
#define I_ISWORD 18
#define I_DSWORD 19
#define N_ITEMS 20
#define T_HEART_FULL 35
#define T_HEART_HALF 36
#define T_HEART_EMPTY 37
#define T_SUN 38
#define T_MOON 39
#define WATER_TILE 7
#define FONT_BASE 55
#define S_DOWN 0
#define S_UP 4
#define S_SIDEA 8
#define S_SIDEB 12
#define S_CUR 16
#define S_CUR2 18
#define FONT_PUNCT ":x><-.!/*()"
extern const uint8_t bg_tiles[];
extern const uint8_t spr_tiles[];
extern const uint8_t water_alt[];
extern const uint8_t block_tiles[N_BLOCKS][4];
extern const uint8_t block_attr[N_BLOCKS];
extern const uint8_t item_icon[N_ITEMS];
extern const uint8_t item_attr[N_ITEMS];
extern const char * const item_name[N_ITEMS];
extern const uint16_t pal_bg[3][32];
extern const uint16_t pal_spr[12];
#endif
