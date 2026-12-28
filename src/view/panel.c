/* The panel and the line of messages: the tilemap, 40 x 32 tiles of 8 x 8. The
 * line is row 24, and the panel the three rows below it. tools/scene.py has the
 * tiles, and src/load/load.c their numbers. */
#include <stdint.h>
#include "view/view.h"

#define LEFT   4                /* the first column of the 256 pixels */
#define TOP    24
#define LETTERS 0
#define PANEL  96
#define GUISES 168
#define EMPTY  177

/* Slices of the palette. An icon that is off has only the colour of its ground. */
enum { S_LOGO, S_ICONS_OFF, S_SCORE, S_LINE, S_ICON, S_NEAR, S_RINGS, S_KIT, S_GUISE, S_COUNT };

static uint8_t *cell(uint8_t row, uint8_t column)
{
    return WIN0 + (((uint16_t)(TOP + row) * 40 + LEFT + column) << 1);
}

static void attributes(uint8_t row, uint8_t column, uint8_t w, uint8_t h, uint8_t slice)
{
    uint8_t *p, x;

    for (; h; --h, ++row)
        for (p = cell(row, column) + 1, x = w; x; --x, p += 2)
            *p = slice << 4;
}

static void letters(uint8_t row, uint8_t column, const uint8_t *text, uint8_t n, uint8_t slice)
{
    uint8_t *p = cell(row, column);

    for (; n; --n) {
        *p++ = *text++ - 32;
        *p++ = slice << 4;
    }
}

static uint8_t text[32];
static uint8_t was_icons, was_near, was_things, was_keys, was_kits, was_ring, clock;

void panel_start(void)
{
    uint8_t row, column, *p;

    win0(PAGE_TILEMAP);
    for (row = 0; row != 3; ++row)
        for (column = 0; column != 32; ++column) {
            p = cell(1 + row, column);
            *p++ = column < 24 ? PANEL + 3 * column + row : EMPTY;
            *p = (column < 8 ? S_LOGO : column < 20 ? S_ICONS_OFF : column < 29 ? S_SCORE : S_GUISE) << 4;
        }
    for (column = 0; column != 32; ++column) {
        p = cell(0, column);
        *p++ = LETTERS;
        *p = S_LINE << 4;
    }
    for (row = 0; row != 3; ++row)
        for (column = 0; column != 3; ++column)
            *cell(1 + row, 29 + column) = GUISES + 3 * row + column;
    win_end();
    was_icons = was_near = was_things = was_keys = was_kits = 255;
    was_ring = 0;
    ZXN_NEXTREG(REG_TILEMAP_BASE_ADDRESS, 0x00);
    ZXN_NEXTREG(REG_TILE_DEFINITIONS_BASE_ADDRESS, 0x20);
    ZXN_NEXTREG(REG_TILEMAP_TRANSPARENCY_INDEX, 0x00);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x08);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 16);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 143);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 192);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 223);
    ZXN_NEXTREG(REG_TILEMAP_CONTROL, 0x80);
}

void *view_message(void)
{
    uint8_t i;
    const uint8_t *from = MESSAGE_LINE;

    for (i = 0; i != 32; ++i)
        text[i] = from[i] < 32 || from[i] > 127 ? ' ' : from[i];
    win0(PAGE_TILEMAP);
    letters(0, 0, text, 32, S_LINE);
    win_end();
    return 0;
}

/* Rows of the box: the best score, the score, the money. */
void *view_number(uint8_t which)
{
    uint16_t v = which == NUMBER_SCORE ? SCORE : which == NUMBER_BUCKS ? BUCKS : HISCORE;
    uint8_t i = 5, row = which == NUMBER_SCORE ? 2 : which == NUMBER_BUCKS ? 3 : 1;

    do {
        text[--i] = '0' + v % 10;
        v /= 10;
    } while (v);
    while (i)
        text[--i] = ' ';
    win0(PAGE_TILEMAP);
    letters(row, 24, text, 5, S_COUNT);
    win_end();
    return 0;
}

/* Sam's head and shoulders, from his picture, and the colour that says if the
 * police know him. */
void *view_guise(void)
{
    static uint8_t bytes[32];
    uint8_t g = GUISE, known = *ORIG((uint16_t)(160 + g) << 8 | 21) & GUISES_KNOWN, n = g << 3, page = PAGE_CAST, r, c, i, k;
    const uint8_t *from;
    uint8_t *to;

    while (n >= 10) {
        n -= 10;
        ++page;
    }
    for (r = 0; r != 3; ++r)
        for (c = 0; c != 3; ++c) {
            win0(page);
            from = WIN0 + CAST_FIRST + (uint16_t)n * 768 + ((uint16_t)r << 7) + (c << 2) + 64;
            for (i = 0; i != 32; i += 4, from += 12)
                for (k = 0; k != 4; ++k)
                    bytes[i + k] = *from++;
            win0(PAGE_TILES);
            to = WIN0 + ((uint16_t)(GUISES + 3 * r + c) << 5);
            for (i = 0; i != 32; ++i) {
                k = bytes[i];
                if (!(k & 0xF0)) k |= 0x30;         /* 3 is the ground of this box */
                if (!(k & 0x0F)) k |= 0x03;
                *to++ = k;
            }
        }
    /* the colours of this disguise, with the ground of the box */
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x24);         /* reads and writes the sprites' */
    for (i = 0; i != 16; ++i) {
        ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x24);
        ZXN_NEXTREGA(REG_PALETTE_INDEX, g << 4 | i);
        r = ZXN_READ_REG(REG_PALETTE_VALUE_8);
        c = ZXN_READ_REG(REG_PALETTE_VALUE_16);
        if (i == 3) {
            r = known ? 0xA0 : 0x02;
            c = 0;
        }
        ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x34);     /* the tilemap's */
        ZXN_NEXTREGA(REG_PALETTE_INDEX, S_GUISE << 4 | i);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, r);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, c & 1);
    }
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x04);
    win_end();
    return 0;
}

/* What changed since the last picture. */
void panel_frame(void)
{
    static uint8_t things, keys, kits, rings;
    uint8_t i, b;

    things = THINGS;
    keys = KEYS;
    kits = AID_KITS;
    rings = phone_rings && ++clock & 32;
    if (icons == was_icons && thing_near == was_near && things == was_things && keys == was_keys && kits == was_kits && rings == was_ring)
        return;
    was_icons = icons;
    was_near = thing_near;
    was_things = things;
    was_keys = keys;
    was_kits = kits;
    was_ring = rings;
    win0(PAGE_TILEMAP);
    for (i = 0, b = 128; i != 4; ++i, b >>= 1)
        attributes(1, 8 + (i << 1), 2, 2, !(icons & b) ? S_ICONS_OFF : b == 16 && rings ? S_RINGS : S_ICON);
    for (i = 0, b = 128; i != 2; ++i, b >>= 1)
        attributes(1, 16 + (i << 1), 2, 2, things & b ? S_ICON : thing_near & b ? S_NEAR : S_ICONS_OFF);
    for (i = 0, b = 128; i != 8; ++i, b >>= 1)
        attributes(3, 8 + i, 1, 1, kits & b ? S_KIT : S_ICONS_OFF);
    for (i = 0, b = 64; i != 4; ++i, b >>= 1)
        attributes(3, 16 + i, 1, 1, keys & b ? S_ICON : S_ICONS_OFF);
    win_end();
}
