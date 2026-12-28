/* The start: the tape becomes the original's memory, and that becomes the town,
 * the cast and the panel. Runs once, with interrupts off.
 *
 * After load_unpack, MMU0 to MMU3 hold the original's 0x8000 to 0xFFFF, and
 * MEM() is a pointer into it. Where the program writes, MMU0 has another page,
 * and base() puts the tiles of the town back. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "game.h"

#define MEM(a) ((uint8_t *)((uint16_t)(a) - 0x8000))
#define slot0(page) ZXN_NEXTREGA(REG_MMU0, page)
#define base() slot0(PAGE_ORIG + 2)

/* --- the tape --------------------------------------------------------------
 *
 * tools/map/orig.py says the same in Python. The region has 132 bytes of the
 * fast block, then the long one. */
#define HOLES 132
#define PLAIN 16572U
#define REST  32891U
#define STEP  247

static uint16_t from_at;
static uint8_t from_page;

static uint8_t tape_next(void)
{
    uint8_t v = *(uint8_t *)from_at;

    if (++from_at == 0x2000) {
        from_at = 0;
        slot0(++from_page);
    }
    return v;
}

/* Bytes of the original, through MMU1. */
static void byte_put(uint16_t to, uint8_t v)
{
    ZXN_NEXTREGA(REG_MMU1, PAGE_ORIG - 2 + (uint8_t)(to >> 13));
    *(uint8_t *)(to & 0x1FFF | 0x2000) = v;
}

static uint8_t byte_get(uint16_t from)
{
    ZXN_NEXTREGA(REG_MMU1, PAGE_ORIG - 2 + (uint8_t)(from >> 13));
    return *(uint8_t *)(from & 0x1FFF | 0x2000);
}

static void copy(uint16_t to, uint16_t from, uint16_t n)
{
    for (; n; --n)
        byte_put(to++, byte_get(from++));
}

void *load_unpack(void)
{
    uint16_t n, to;
    uint8_t i;

    from_page = PAGE_TAPE;
    from_at = 0;
    slot0(from_page);
    for (to = 33149U + STEP * (HOLES - 1), i = HOLES; i; --i, to -= STEP)
        byte_put(to, tape_next());
    for (n = 0; n != PLAIN; ++n)
        byte_put(0x4000 + n, tape_next());
    /* each byte goes 247 further on. Past the end it starts again near 0x7F00.
     * The loader's pointer is 20 less than the place. */
    for (to = 0x4000 + PLAIN, n = REST; n; --n) {
        i = tape_next();
        if (to + 20 >= 0x4000)          /* some go to the ROM */
            byte_put(to + 20, i);
        to += STEP;
        if (to < STEP)
            to = to & 0xFF | 0x7F00;
    }
    /* what the original does at its start */
    for (i = 0; i != 8; ++i) {
        copy(23904 + 32 * i, 16384 + 256 * i, 32);
        copy(24160 + 32 * i, 20704 + 256 * i, 32);
    }
    copy(32768, 32256, 512);
    /* room for what is below 0x6100: rules.h */
    copy(ORIG_KEPT, ORIG_LOW, ORIG_LOW_SIZE);
    ZXN_NEXTREGA(REG_MMU0, 255);
    ZXN_NEXTREGA(REG_MMU1, 255);
    return 0;
}

/* --- cells of the town ---------------------------------------------------- */

static uint8_t c_kind, c_front;
static uint8_t c_lines[8];

static const uint8_t *half_tile(uint8_t half, uint8_t n)
{
    return MEM(0x8000) + *(MEM(192 << 8 | n) + ((uint16_t)half << 8));
}

/* The lines of a cell. Windows have none: the view draws them. */
static uint8_t b_block, b_halves;

static void block_open(uint8_t part, uint8_t floor)
{
    b_block = *MEM((uint16_t)(184 + floor) << 8 | part);
    b_halves = *MEM(191 << 8 | b_block);
}

static void cell_read(uint8_t column, uint8_t row)
{
    uint8_t page = 160 + (row << 1), t, t2, i;
    const uint8_t *p, *f;

    if (b_halves & (uint8_t)(128 >> column))
        page += 12;
    p = MEM((uint16_t)page << 8 | *MEM((uint16_t)(184 + column) << 8 | 128 | b_block));
    t = *p;
    t2 = p[256];
    c_kind = t >> 6;
    if (c_kind == 2)
        return;
    if (c_kind != 3) {
        p = MEM((uint16_t)(128 + ((t & 0x1C) << 1)) << 8 | t2);
        for (i = 0; i != 8; ++i, p += 256)
            c_lines[i] = *p;
        return;
    }
    c_front = t2 | 128;
    p = MEM(128 << 8 | 128 | (t & 0x3C) >> 1 | t2 >> 7);
    f = half_tile(0, c_front);
    for (i = 0; i != 8; ++i, p += 256, f += 512) {
        if (i == 4)
            f = half_tile(1, c_front);
        c_lines[i] = (*p | *f) & f[256];
    }
}

/* The original's ink turns the bits of the mask over. */
static void ink_put(uint8_t *to) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)to;
__asm
    ld de,_c_lines
    ld b,8
ink_line:
    ld a,(de)
    inc de
    or a
    jr z,ink_done             ; no ink: the mask is the picture
    ld c,a
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    rl c
    sbc a,a
    xor (hl)
    ld (hl),a
    inc l
    ld a,l                    ; back 8. l can be 0 here
    sub 8
    ld l,a
ink_done:
    inc h
    djnz ink_line
    ret
__endasm;
}
/* The same in C:
static void ink_put(uint8_t *to)
{
    uint8_t y, x, c;

    for (y = 0; y != 8; ++y, to += 248)
        for (c = c_lines[y], x = 8; x; --x, ++to, c <<= 1)
            if (c & 128)
                *to = ~*to;
}
 */

static void town_make(void)
{
    uint8_t part, floor, row, column, y, *to;

    for (floor = 0; floor != 7; ++floor)
        for (part = 0; part != 32; ++part) {
            base();
            block_open(part, floor);
            y = 6 * floor;
            for (row = 0; row != 6 && y != 40; ++row, ++y) {
                to = (uint8_t *)((uint16_t)(y & 3) << 11 | (uint8_t)(part << 6));
                for (column = 0; column != 8; ++column, to += 8) {
                    base();
                    cell_read(column, row);
                    if (c_kind == 2)
                        continue;
                    slot0(PAGE_TOWN + 10 * (part >> 2) + (y >> 2));
                    ink_put(to);
                }
            }
        }
    base();
}

/* The other state of each door: its block of the town is changed for a moment. */
static void doors_make(void)
{
    uint8_t d, column, was, was2, x, y, *z;

    for (d = 0; d != 10; ++d) {
        base();
        column = *MEM(65462 + d) >> 3;
        z = MEM(48384 + column);
        was = *z;
        was2 = z[256];
        *z &= ~4;
        if (!(*z & 3))
            z[256] = 79;
        for (y = 0; y != 10; ++y)
            for (x = 0; x != 8; ++x) {
                base();
                block_open(column, y < 6 ? 5 : 6);
                cell_read(x, y < 6 ? y : y - 6);
                if (c_kind == 2)
                    continue;
                slot0(PAGE_DOORS + d);
                /* 64 bytes a line: a cell in a buffer of 256 a line, and back */
                {
                    static uint8_t line[8];
                    uint8_t *p = (uint8_t *)((uint16_t)y << 9 | x << 3), i, b, c;

                    memcpy(line, c_lines, 8);
                    for (i = 0; i != 8; ++i, p += 56)
                        for (c = line[i], b = 8; b; --b, ++p, c <<= 1)
                            if (c & 128)
                                *p = ~*p;
                }
            }
        base();
        *z = was;
        z[256] = was2;
    }
}

static void rope_make(void)
{
    uint8_t x, y, i, b, c, *p;

    base();
    *MEM(47386) = *MEM(47387) = 9;
    for (y = 0; y != 6; ++y)
        for (x = 0; x != 16; ++x) {
            base();
            block_open(26 + (x >> 3), 1);
            cell_read(x & 7, y);
            slot0(PAGE_ROPE);
            p = (uint8_t *)((uint16_t)y << 10 | x << 3);
            if (c_kind != 2)
                for (i = 0; i != 8; ++i, p += 120)
                    for (c = c_lines[i], b = 8; b; --b, ++p, c <<= 1)
                        if (c & 128)
                            *p = ~*p;
        }
    base();
    *MEM(47386) = *MEM(47387) = 11;
}

/* The tiles of windows, and what each front shows of somebody behind it. */
static void fronts_make(void)
{
    static uint8_t ink[8], through[8];
    uint8_t n = 0, i, b, c, d, *p;
    const uint8_t *f, *blank;

    do {
        base();
        blank = MEM(128 << 8 | 159);
        f = half_tile(0, n);
        for (i = 0; i != 8; ++i, f += 512, blank += 256) {
            if (i == 4)
                f = half_tile(1, n);
            ink[i] = (*blank | *f) & f[256];
            through[i] = ~*f & f[256];
        }
        slot0(PAGE_PANES + (n >> 7));
        p = (uint8_t *)((uint16_t)(n & 127) << 6);
        for (i = 0; i != 8; ++i)
            for (c = ink[i], d = through[i], b = 8; b; --b, ++p, c <<= 1, d <<= 1) {
                if (c & 128)
                    *p = ~*p;
                if (d & 128)
                    *p ^= 0x55;
            }
        slot0(PAGE_FRONTS);
        p = (uint8_t *)((uint16_t)n << 5);
        for (i = 0; i != 8; ++i)
            for (d = through[i], b = 4; b; --b, d <<= 2)
                *p++ = (d & 128 ? 0xF0 : 0) | (d & 64 ? 0x0F : 0);
    } while (++n);
    base();
}

/* --- the cast --------------------------------------------------------------- */

static uint8_t mask_page, mask_of[480];
static uint16_t mask_at;

/* Where a picture goes: 768 bytes, 16 a line, or 24 a line when it is wide. */
static uint8_t *picture_open(uint8_t n)
{
    uint8_t page = PAGE_CAST;

    while (n >= 10) {
        n -= 10;
        ++page;
    }
    slot0(page);
    return (uint8_t *)(CAST_FIRST + (uint16_t)n * 768);
}

/* The shape of a picture of 24 x 40: a bit for each pixel with ink, and one for each
 * with paper. The others are the ground. */
static uint8_t inks[40][3], papers[40][3];

static void tile_shape(uint8_t column, uint8_t row, uint8_t page, uint8_t ref)
{
    const uint8_t *t = MEM((uint16_t)page << 8 | ref);
    uint8_t i, *p = &inks[row << 3][column], *q = &papers[row << 3][column];

    if (!ref || column > 2)
        return;
    for (i = 8; i; --i, t += 512, p += 3, q += 3) {
        *p = *t & t[256];
        *q = ~t[256];
    }
}

static void shape_clear(void)
{
    memset(inks, 0, sizeof inks);
    memset(papers, 0, sizeof papers);
}

static void state_shape(uint8_t state)
{
    uint8_t w = 3, h = 5, c, r, low = state & 7 ? state | 128 : state + 130;

    if (state >= 120)
        w = h = 2;
    shape_clear();
    for (c = 0; c != w; ++c)
        for (r = 0; r != h; ++r)
            tile_shape(c, r, 199, *MEM((uint16_t)(215 + c * h + r) << 8 | low));
}

static void ball_shape(void)
{
    static const uint8_t tiles[9][4] = {
        { 1, 1, 199, 170 }, { 0, 2, 199, 2 }, { 1, 2, 199, 3 }, { 2, 2, 199, 4 }, { 0, 3, 215, 181 },
        { 1, 3, 199, 6 }, { 2, 3, 199, 7 }, { 0, 4, 215, 189 }, { 1, 4, 215, 197 }
    };
    uint8_t i;
    const uint8_t *arms = MEM(215 << 8 | 205), *middle = MEM(199 << 8 | 6);

    shape_clear();
    for (i = 0; i != 9; ++i)
        tile_shape(tiles[i][0], tiles[i][1], tiles[i][2], tiles[i][3]);
    for (i = 0; i != 8; ++i, arms += 512, middle += 512) {
        inks[24 + i][1] = (*middle | *arms) & arms[256];
        papers[24 + i][1] = ~inks[24 + i][1];
    }
}

/* The next picture of cast.msk, in the shape of the original's. */
static void picture_make(uint8_t n)
{
    static const uint8_t ink_half[4] = { 0, 0x0F, 0xF0, 0xFF }, paper_half[4] = { 0, 0x06, 0x60, 0x66 };
    uint8_t y, x, k, i, q;
    const uint8_t *from = mask_of, *a = &inks[0][0], *b = &papers[0][0];
    uint8_t *to;
    uint16_t part = 0x2000 - mask_at;

    slot0(mask_page);
    if (part > 480)
        part = 480;
    memcpy(mask_of, (const uint8_t *)mask_at, part);
    mask_at += part;
    if (mask_at == 0x2000) {
        slot0(++mask_page);
        mask_at = 480 - part;
        memcpy(mask_of + part, (const uint8_t *)0, mask_at);
    }
    to = picture_open(n);
    memset(to, 0, 768);
    for (y = 40; y; --y, to += 4)
        for (x = 3; x; --x) {
            i = *a++;
            q = *b++;
            for (k = 4; k; --k, i <<= 2, q <<= 2)
                *to++ = *from++ ^ (ink_half[i >> 6] | paper_half[q >> 6]);
        }
    base();
}

/* Sam's tiles in disguise g, as the original changes them. */
static void guise_put(uint8_t g)
{
    const uint8_t *refs = MEM(56894), *list = MEM((uint16_t)(223 + g) << 8 | 62), *from;
    uint8_t *to, i, ref;

    for (; *refs; ++refs) {
        to = MEM(199 << 8 | *refs);
        ref = *list++;
        if (ref < 126) {
            from = MEM(223 << 8 | ref);
            for (i = 8; i; --i, from += 256, to += 512) {
                *to = *from;
                to[256] = from[1];
            }
        } else {
            from = MEM(215 << 8 | ref);
            for (i = 16; i; --i, from += 256, to += 256)
                *to = *from;
        }
    }
}

/* A person who lies: the four lower rows of the two left columns of a standing
 * picture, turned to the right. It is wide: 24 bytes a line. */
static uint8_t turned[32][20];
static uint8_t turned40[800];

static uint8_t half_get(const uint8_t *p, uint8_t x, uint8_t y)
{
    uint8_t v = p[((uint16_t)y << 4) + (x >> 1)];

    return x & 1 ? v & 15 : v >> 4;
}

static void half_set(uint8_t x, uint8_t y, uint8_t v)
{
    turned[y][x >> 1] |= x & 1 ? v : v << 4;
}

static void lying_make(uint8_t to, uint8_t from)
{
    const uint8_t *p = picture_open(from);
    uint8_t x, y, *q;

    memset(turned, 0, sizeof turned);
    /* source x, y (8 to 39) goes to line 8 + x, from the right: column 31 is y 8 */
    for (y = 8; y != 40; ++y)
        for (x = 0; x != 16; ++x)
            half_set(39 - y, 8 + x, half_get(p, x, y));
    q = picture_open(to);
    memset(q, 0, 768);
    for (y = 0; y != 24; ++y, q += 24)
        memcpy(q, turned[y], 20);
}

static void cast_make(void)
{
    static const uint8_t walks[8] = { 48, 56, 72, 80, 88, 96, 104, 112 };
    static const uint8_t small[5] = { 62, 70, 117, 118, 121 };
    static const uint8_t standing[10] = { 64, 73, 82, 87, 92, 97, 102, 107, 112, 117 };
    uint8_t n = 0, g, i, k;

    for (n = 0; n != 15; ++n) {
        slot0(PAGE_CAST + n);
        memset((void *)0, 0, CAST_FIRST);
    }
    n = 0;
    mask_page = PAGE_TAPE;
    mask_at = 0;
    for (g = 0; g != 8; ++g) {
        guise_put(g);
        for (i = 0; i != 7; ++i) {
            state_shape(i);
            picture_make(n++);
        }
        ball_shape();
        picture_make(n++);
    }
    guise_put(0);
    for (g = 16; g != 48; g += 16)
        for (i = 0; i != 12; ++i) {
            if (i >= 5 && i < 8)
                continue;
            state_shape(g + i);
            picture_make(n++);
        }
    for (k = 0; k != 8; ++k)
        for (i = 0; i != 5; ++i) {
            state_shape(walks[k] + i);
            picture_make(n++);
        }
    for (k = 0; k != 5; ++k) {
        state_shape(small[k]);
        picture_make(n++);
    }
    state_shape(34);
    tile_shape(0, 2, 199, 234);
    for (i = 24; i != 32; ++i)
        inks[i][0] = papers[i][0] = 0;
    tile_shape(1, 2, 199, 235);
    picture_make(n++);
    for (k = 0; k != 10; ++k)
        lying_make(PICTURE_LIES + k, standing[k]);
    base();
}

/* The pictures of Sam that are turned: he lies, and three of a roll. Each of the
 * nine tiles of a ball has a place in the picture that is not turned, and one in
 * each of the others. */
void *load_guise(void)
{
    static const uint8_t home[9] = { 0x20, 0x21, 0x22, 0x11, 0x31, 0x32, 0x30, 0x40, 0x41 };     /* row, column */
    static const uint8_t place[3][9] = {
        { 0x22, 0x12, 0x02, 0x11, 0x13, 0x03, 0x23, 0x24, 0x14 },
        { 0x32, 0x31, 0x30, 0x41, 0x21, 0x20, 0x22, 0x12, 0x11 },
        { 0x03, 0x13, 0x23, 0x14, 0x12, 0x22, 0x02, 0x01, 0x11 }
    };
    uint8_t g = arg[0] << 3, k, t, x, y, v, a, b, wide;
    const uint8_t *p;
    uint8_t *q;

    lying_make(PICTURE_SAM, g);
    for (k = 0; k != 3; ++k) {
        wide = k != 1;
        p = picture_open(g + 7);
        q = turned40;
        memset(q, 0, sizeof turned40);
        for (t = 0; t != 9; ++t)
            for (y = 0; y != 8; ++y)
                for (x = 0; x != 8; ++x) {
                    v = half_get(p, ((home[t] & 15) << 3) + x, (home[t] >> 4 << 3) + y);
                    if (k == 0) {
                        a = y;
                        b = 7 - x;
                    } else if (k == 1) {
                        a = 7 - x;
                        b = 7 - y;
                    } else {
                        a = 7 - y;
                        b = x;
                    }
                    a += (place[k][t] & 15) << 3;
                    b += place[k][t] >> 4 << 3;
                    turned40[20 * (uint16_t)b + (a >> 1)] |= a & 1 ? v : v << 4;
                }
        q = picture_open(PICTURE_SAM + 1 + k);
        memset(q, 0, 768);
        for (y = 0; y != (wide ? 24 : 40); ++y, q += wide ? 24 : 16)
            memcpy(q, turned40 + 20 * (uint16_t)y, wide ? 20 : 12);
    }
    slot0(PAGE_6000);
    return 0;
}

/* --- the panel --------------------------------------------------------------
 *
 * Tiles 0 to 95 are the letters, 96 to 167 the panel by columns, 168 to 176 Sam's
 * disguise, 177 is empty. */
static void panel_make(void)
{
    static const uint8_t shades[8] = { 1, 2, 3, 4, 5, 6, 7, 7 };
    uint8_t x, y, i, v, m, *to;
    uint16_t at, k;

    /* the ROM's letters */
    for (at = 0; at != 768; ++at) {
        ZXN_NEXTREGA(REG_MMU0, 255);
        ZXN_NEXTREGA(REG_MMU1, 255);
        v = *(const uint8_t *)(0x3D00 + at);
        slot0(PAGE_TILES);
        to = (uint8_t *)(at << 2);
        for (i = 4; i; --i, v <<= 2)
            *to++ = (v & 128 ? shades[at & 7] << 4 : 0x80) | (v & 64 ? shades[at & 7] : 8);
    }
    ZXN_NEXTREGA(REG_MMU1, PAGE_A000);
    k = 0;
    for (x = 0; x != 24; ++x)
        for (y = 0; y != 24; ++y) {
            /* five parts of 126 bytes, a page apart */
            v = *MEM(55040U + k + (uint16_t)(k / 126) * 130);
            at = k << 2;
            for (i = 0; i != 4; ++i, v <<= 2) {
                slot0(PAGE_CUT);
                m = *(uint8_t *)(at + i);
                m ^= (v & 128 ? 0xF0 : 0x60) | (v & 64 ? 0x0F : 0x06);
                slot0(PAGE_TILES);
                *(uint8_t *)(96 * 32 + at + i) = m;
            }
            ++k;
        }
    memset((uint8_t *)(168 * 32), 0, 10 * 32);
    slot0(PAGE_TILEMAP);
    to = (uint8_t *)0;
    for (at = 0; at != 1280; ++at) {
        *to++ = 177;
        *to++ = 0;
    }
}

void *load_all(void)
{
    ZXN_NEXTREGA(REG_MMU1, PAGE_A000);
    ZXN_NEXTREGA(REG_MMU2, PAGE_A000 + 1);
    ZXN_NEXTREGA(REG_MMU3, PAGE_A000 + 2);
    base();
    cast_make();
    /* the doors of the tape can be open; the picture has them closed */
    {
        uint8_t i, *z = MEM(48384);

        for (i = 0; i != 32; ++i, ++z)
            if (*z >= 80 && *z < 83) {
                if (*z == 80)
                    z[256] = 83;
                *z |= 4;
            }
        *MEM(47386) = *MEM(47387) = 11;
    }
    town_make();
    doors_make();
    rope_make();
    fronts_make();
    panel_make();
    return 0;
}
