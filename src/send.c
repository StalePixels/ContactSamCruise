/* What goes to the hardware in the vertical blank: the scroll, the columns and
 * rows that come into view, patterns and sprites. The interrupt calls it, so it
 * is in main memory and puts MMU0 and MMU1 back. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "game.h"

uint8_t sprites[SPRITES * 5];
uint8_t uploads, upload_slot[UPLOADS], upload_page[UPLOADS], upload_wide[UPLOADS];
uint16_t upload_from[UPLOADS];
uint16_t scroll_x, scroll_y, column_x, row_y;
uint8_t column_count, row_count;
volatile uint8_t ready;

static uint8_t strip_rows, strip_step;

/* A strip of patterns, 16 pixels wide, to the pattern RAM: strip_rows rows of 8
 * bytes, with strip_step bytes between them. */
static void strip_out(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld a,(_strip_rows)
    ld d,0
    ld bc,(_strip_step)
    ld e,c
    ld c,0x5B
strip_row:
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    outinb
    add hl,de
    dec a
    jp nz,strip_row
    ret
__endasm;
}
/* The same in C:
static void strip_out(const uint8_t *from)
{
    uint8_t y, x;

    for (y = strip_rows; y; --y, from += strip_step)
        for (x = 8; x; --x)
            IO_SPRITE_PATTERN = *from++;
}
 */

static uint8_t block_rows;
static uint16_t block_columns;

/* From 0x2000 + at to at. */
static void rows_out(uint16_t at) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)at;
__asm
    ld a,(_block_rows)
rows_row:
    ld d,h
    ld e,l
    set 5,h
    ld bc,(_block_columns)
    push de
    ldir
    pop hl
    inc h
    dec a
    jr nz,rows_row
    ret
__endasm;
}
/* The same in C:
static void rows_out(uint16_t at)
{
    uint16_t x;

    for (; block_rows; --block_rows, at += 256)
        for (x = 0; x != block_columns; ++x)
            *(uint8_t *)(at + x) = *(uint8_t *)(0x2000 + at + x);
}
 */

/* A block that is at the same place in the pages of MMU1 and MMU0. columns 0: 256. */
void block_out(uint8_t rows, uint8_t columns, uint16_t at)
{
    block_rows = rows;
    block_columns = columns ? columns : 256;
    rows_out(at);
}

/* n rows from line y of the town, and these columns of it, to Layer 2. */
static void town_out(uint16_t x, uint8_t columns, uint16_t y, uint8_t n)
{
    uint8_t part = 10 * (uint8_t)(x >> 8) + PAGE_TOWN, page, k;

    while (n) {
        page = (uint8_t)(y >> 5);
        k = 32 - ((uint8_t)y & 31);
        if (k > n)
            k = n;
        ZXN_NEXTREGA(REG_MMU1, part + page);
        ZXN_NEXTREGA(REG_MMU0, PAGE_L2 + (page >= 6 ? page - 6 : page));
        block_out(k, columns, (uint16_t)((uint8_t)y & 31) << 8 | (uint8_t)x);
        y += k;
        n -= k;
    }
}

void send_frame(void)
{
    uint8_t slot0, slot1, i, k, strips;
    const uint8_t *from;

    if (!ready)
        return;
    slot0 = ZXN_READ_REG(REG_MMU0);
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, (uint8_t)scroll_x);
    i = scroll_y >= 192 ? (uint8_t)(scroll_y - 192) : (uint8_t)scroll_y;
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, i);
    IO_SPRITE_SLOT = 0;
    z80_otir(sprites, 0x57, 245U);
    z80_otir(sprites + 245, 0x57, 245U);
    if (column_count) {
        town_out(column_x, column_count, scroll_y, AREA_ROWS);
        column_count = 0;
    }
    if (row_count) {
        k = (uint8_t)scroll_x;
        town_out(scroll_x, -k, row_y, row_count);
        if (k)
            town_out((scroll_x & 0xFF00) + 256, k, row_y, row_count);
        row_count = 0;
    }
    for (i = 0; i != uploads; ++i) {
        ZXN_NEXTREGA(REG_MMU1, upload_page[i]);
        from = (const uint8_t *)0x2000 + upload_from[i];
        IO_SPRITE_SLOT = upload_slot[i];
        strips = 2;
        strip_rows = 48;
        strip_step = 8;
        if (upload_wide[i]) {
            strips = 3;
            strip_rows = 32;
            strip_step = 16;
        }
        for (; strips; --strips, from += 8)
            strip_out(from);
    }
    uploads = 0;
    ZXN_NEXTREGA(REG_MMU0, slot0);
    ZXN_NEXTREGA(REG_MMU1, slot1);
    ready = 0;
}
