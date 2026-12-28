/* The town on Layer 2.
 *
 * The whole town is in RAM. Pixel x, y of it is always in column x & 255 and
 * line y % 192 of Layer 2, so a part has the same place in its page of the town
 * and in its page of Layer 2, and a move of the view is a scroll and some new
 * columns or rows. */
#include <stdint.h>
#include <string.h>
#include "view/view.h"

#include "sprite/sprite.h"

/* --- cells --------------------------------------------------------------- */

static uint8_t c_attr;
static uint8_t c_front;

/* The kind of a cell, its attribute and its front. The original is in MMU0 to
 * MMU3. */
static uint8_t cell_look(uint8_t x, uint8_t y)
{
    uint8_t page = 184, block, column = x & 7, t, w, part = x >> 3;
    const uint8_t *p;

    while (y >= 6) {
        y -= 6;
        ++page;
    }
    p = ORIG((uint16_t)page << 8 | part);
    block = *p;
    w = p[64];
    t = page;
    page = 160 + (y << 1);
    if (*ORIG(191 << 8 | block) & (uint8_t)(128 >> column))
        page += 12;
    c_attr = p[32];
    p = ORIG((uint16_t)page << 8 | *ORIG((uint16_t)(184 + column) << 8 | 128 | block));
    t = *p;
    c_attr = *ORIG((uint16_t)(168 + (t & 3)) << 8 | c_attr);
    if (t < 128)
        return t >> 6;
    c_front = p[256];
    if (t & 64) {
        c_front |= 128;
        return 3;
    }
    if (B(0x7F00 + B(65472 + part)))
        w |= 32;                        /* the fuse is blown */
    if (t & 4) {
        w = (w & 35) + 96;
        w = w >> 2 | w << 6;
    }
    c_front |= w & 0xE0;
    return 2;
}

static uint16_t cell_at(uint8_t x, uint8_t y)
{
    return (uint16_t)(y & 3) << 11 | (uint8_t)(x << 3);
}

static uint8_t town_page(uint8_t x, uint8_t y)
{
    return PAGE_TOWN + 10 * (x >> 5) + (y >> 2);
}

/* A cell of the town to Layer 2, when it is in the view. */
static void cell_show(uint8_t x, uint8_t y)
{
    uint8_t page;

    if ((uint8_t)(x - VIEW_COLUMN) >= 32 || (uint8_t)(y - VIEW_ROW) >= 20)
        return;
    page = y >> 2;
    win1(town_page(x, y));
    win0(PAGE_L2 + (page >= 6 ? page - 6 : page));
    block_out(8, 8, cell_at(x, y));
}

static void map_set(uint8_t x, uint8_t y, uint8_t kind)
{
    uint8_t *p, shift = (x & 3) << 1;

    win0(PAGE_MAP);
    win1(PAGE_MAP + 1);
    WIN0[(uint16_t)y << 8 | x] = c_front;
    p = WIN0 + KINDS + ((uint16_t)y << 6) + (x >> 2);
    *p = *p & ~(3 << shift) | kind << shift;
}

/* --- windows ------------------------------------------------------------- */

static uint8_t room[64];        /* the colours of a room for the codes of a tile */

/* A tile of 64 codes in WIN0 becomes pixels in WIN1. */
static void pane_put(const uint8_t *from, uint8_t *to) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)from;
    (void)to;
__asm
    pop bc
    pop hl
    pop de
    push bc
    ld a,8
pane_line:
    push af
    ld b,8
pane_pixel:
    push hl
    ld a,(hl)
    ld hl,_room
    add hl,a
    ld a,(hl)
    pop hl
    ld (de),a
    inc hl
    inc e
    djnz pane_pixel
    ld a,e
    sub 8
    ld e,a
    inc d
    pop af
    dec a
    jr nz,pane_line
    ret
__endasm;
}
/* The same in C:
static void pane_put(const uint8_t *from, uint8_t *to)
{
    uint8_t y, x;

    for (y = 8; y; --y, to += 248)
        for (x = 8; x; --x)
            *to++ = room[*from++];
}
 */

/* The windows of a block of 8 x 6 cells. `all`: also the map of its other cells. */
static void block_windows(uint8_t part, uint8_t floor, uint8_t all)
{
    static uint8_t x, y, kind, last;
    uint8_t c, r, n;

    last = 255;
    for (r = 0; r != 6; ++r) {
        y = 6 * floor + r;
        if (y >= 40)
            return;
        for (c = 0; c != 8; ++c) {
            x = (part << 3) + c;
            win_end();
            kind = cell_look(x, y);
            if (kind != 2 && !all)
                continue;
            map_set(x, y, kind);
            if (kind != 2)
                continue;
            n = c_attr >> 3 & 15;
            if (n != last) {
                last = n;
                win0(PAGE_ROOMS);
                memcpy(room, WIN0 + ((uint16_t)n << 6), 64);
            }
            win0(PAGE_PANES + (c_front >> 7));
            win1(town_page(x, y));
            pane_put(WIN0 + ((uint16_t)(c_front & 127) << 6), WIN1 + cell_at(x, y));
            cell_show(x, y);
        }
    }
}

void *view_window(void)
{
    ++map_age;
    block_windows(arg[1], arg[0] - 184, 0);
    win_end();
    return 0;
}

/* --- doors and the rope -------------------------------------------------- */

/* A line of the town and one that is kept elsewhere change places. */
static uint8_t swap_count;

static void line_swap(uint8_t *a, uint8_t *b) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)a;
    (void)b;
__asm
    pop bc
    pop hl
    pop de
    push bc
    ld a,(_swap_count)
    ld b,a
swap_byte:
    ld c,(hl)
    ld a,(de)
    ld (hl),a
    ld a,c
    ld (de),a
    inc hl
    inc de
    djnz swap_byte
    ret
__endasm;
}
/* The same in C:
static void line_swap(uint8_t *a, uint8_t *b)
{
    uint8_t n, v;

    for (n = swap_count; n; --n) {
        v = *a;
        *a++ = *b;
        *b++ = v;
    }
}
 */

static void town_swap(uint8_t page, uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t line, r, c;
    uint8_t *kept = WIN0;

    swap_count = w << 3;
    for (r = 0; r != h; ++r) {
        win0(page);
        win1(town_page(x, y + r));
        for (line = 0; line != 8; ++line, kept += swap_count)
            line_swap(WIN1 + cell_at(x, y + r) + ((uint16_t)line << 8), kept);
        for (c = 0; c != w; ++c)
            cell_show(x + c, y + r);
    }
    ++map_age;
}

static uint16_t open_doors;     /* what the town shows */
static uint8_t rope_there;

void *view_door(uint8_t door)
{
    uint16_t bit = 1 << (door - 240);
    uint8_t part = B(65462 - 240 + door) >> 3, open = !(B(48384 + part) & 4);

    if (!open == !(open_doors & bit))
        return 0;
    open_doors ^= bit;
    town_swap(PAGE_DOORS - 240 + door, part << 3, 30, 8, 10);
    block_windows(part, 5, 1);
    block_windows(part, 6, 1);
    win_end();
    return 0;
}

void *view_rope(void)
{
    uint8_t there = ROPE != 11;

    if (there == rope_there)
        return 0;
    rope_there = there;
    town_swap(PAGE_ROPE, 208, 6, 16, 6);
    block_windows(26, 1, 1);
    block_windows(27, 1, 1);
    win_end();
    return 0;
}

/* --- the start, and what the main program asks for ------------------------ */

static void layers(void)
{
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU);
    sp_spr_transparency_set(0);
}

void *view_clip(void)
{
    uint8_t i;

    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x03);
    for (i = 0; i != 4; ++i) {
        ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, arg[i]);
        ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, arg[i]);
    }
    return 0;
}

void *view_start(void)
{
    uint8_t part, floor;

    /* no fuse is blown, whatever the tape has there */
    memset(ORIG(FUSE_DELAYS), 0, 7);
    for (part = 0; part != 32; ++part)
        for (floor = 0; floor != 7; ++floor)
            block_windows(part, floor, 1);
    win_end();
    arg[0] = 1;
    arg[1] = arg[2] = arg[3] = 0;
    view_clip();
    layers();
    cast_reset();
    panel_start();
    ZXN_NEXTREG(REG_GLOBAL_TRANSPARENCY_COLOR, 0xE3);
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0x01);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x04);     /* Layer 2 has its second palette */
    ZXN_NEXTREG(REG_LAYER_2_CONTROL, 0x00);     /* 256 x 192 */
    return 0;
}

void *view_town(void)
{
    /* the interrupt sends it, as rows that come in */
    row_y = scroll_y;
    row_count = AREA_ROWS;
    ready = 1;
    return 0;
}

void *view_pass(void)
{
    cast_pass();
    return 0;
}

void *view_frame(uint8_t part)
{
    panel_frame();
    cast_frame(part);
    win_end();
    return 0;
}

void *view_scroll(void)
{
    uint8_t n = arg[1];

    switch (arg[0]) {
    case SCROLL_LEFT:
        scroll_x -= n;
        column_x = scroll_x;
        column_count = n;
        break;
    case SCROLL_RIGHT:
        column_x = scroll_x + 256;
        column_count = n;
        scroll_x += n;
        break;
    case SCROLL_UP:
        scroll_y -= n;
        row_y = scroll_y;
        row_count = n;
        break;
    default:
        row_y = scroll_y + AREA_ROWS;
        row_count = n;
        scroll_y += n;
    }
    cast_frame(16);
    win_end();
    return 0;
}
