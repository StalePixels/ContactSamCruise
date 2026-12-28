/* Everybody as hardware sprites, and the bullets.
 *
 * A picture is 24 x 40 pixels, or 40 x 24 when somebody lies, so it takes six
 * 4-bit patterns of 16 x 16. Each person has six patterns of his own, by his
 * number. In the street they are those of his picture, and the hardware turns
 * them. Indoors, they are made for the place where he is: a block of whole cells,
 * with the parts away that walls and window frames hide. */
#include <stdint.h>
#include <string.h>
#include "view/view.h"
#include "dma/dma.h"

uint8_t map_age;

typedef struct {
    uint8_t state, x, y;        /* at the last pass */
    uint8_t left;               /* passes to the end of the move */
    uint16_t at_x, at_y;        /* where he shows, in 1/16 pixels */
    int16_t step_x, step_y;     /* for each pass */
    uint16_t to_x, to_y;
    int8_t half;                /* the picture of a stride is half a cell further on */
    /* what his patterns are */
    uint8_t picture, mode, age;
    uint16_t made_x, made_y;
    uint8_t shown;              /* 0: the front hides all of him */
    uint8_t waits;              /* 1: his patterns are of the picture before */
} move_t;

static move_t moves[PEOPLE];
static uint8_t guise_now;

/* New patterns for people indoors in one picture. Who does not get his now keeps
 * the old ones at their old place, and is first in the next picture. */
#define CUTS 3
static uint8_t cuts, waiting;

/* Sam's two timers are in the bytes of his command. */
#define TIMER_OF(p)  (((const uint8_t *)(p))[8])
#define STRIDE_OF(p) (((const uint8_t *)(p))[9])

static struct { uint16_t x, y; uint8_t there; } shots[2];

/* The base of each eight states: the slice of the palette, and the first picture. */
static const uint8_t slices[16] = { 0, 0, 8, 8, 9, 9, 10, 11, 12, 12, 13, 14, 13, 15, 14, 15 };
static const uint8_t bases[16] = {
    0, 0, PICTURE_POLICE, PICTURE_POLICE + 5, PICTURE_GANG, PICTURE_GANG + 5, PICTURE_WALKS, PICTURE_WALKS + 5,
    PICTURE_SMALL + 1, PICTURE_WALKS + 10, PICTURE_WALKS + 15, PICTURE_WALKS + 20, PICTURE_WALKS + 25, PICTURE_WALKS + 30,
    PICTURE_WALKS + 35, PICTURE_SMALL + 4
};
static const uint8_t lying[16] = { 0, 255, 0, 255, 1, 255, 2, 3, 255, 4, 5, 6, 7, 8, 9, 255 };

static uint8_t picture_of(uint8_t state, uint8_t guise)
{
    uint8_t row = state >> 3, n = state & 7;

    switch (state) {
    case 7:
        return PICTURE_SAM;
    case 9:
        return PICTURE_SAM + 2;
    case 10:
        return (guise << 3) + 7;
    case 15:
        return PICTURE_SAM + 1;
    case 31:
        return PICTURE_SAM + 3;
    case 54:
        return B(57014) == 235 ? PICTURE_SMALL + 5 : PICTURE_GANG + 2;
    case 62:
        return PICTURE_SMALL;
    case 70:
        return PICTURE_SMALL + 1;
    case 117:
    case 118:
        return PICTURE_SMALL + 2 + (n - 5);
    case 121:
        return PICTURE_SMALL + 4;
    }
    if (!row)
        return (guise << 3) + n;
    if (n == 7)
        return lying[row] == 255 ? NO_PICTURE : PICTURE_LIES + lying[row];
    return n < 5 && bases[row] ? bases[row] + n : NO_PICTURE;
}

/* --- the patterns of somebody indoors ------------------------------------- */

/* One cell of 8 lines of 4 bytes, from the picture to the patterns, without what
 * the front hides. cell_front has 32 bytes for a cell, with F for each pixel that
 * shows. The four are: to the left, to the left and a pixel further on, and the
 * same two mirrored. */
static uint8_t *cell_to;
static const uint8_t *cell_from, *cell_front;
static uint8_t cell_lines, cell_step;       /* bytes from one line to the next, less 4 */

static void cell_left(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    exx
    ld hl,(_cell_front)
    exx
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_lines)
    ld b,a
cell_left_line:
    push bc
    ld b,4
cell_left_byte:
    ld a,(de)
    inc de
    exx
    and (hl)
    inc hl
    exx
    ld (hl),a
    inc hl
    djnz cell_left_byte
    ld a,(_cell_step)
    add hl,a
    add de,a
    pop bc
    djnz cell_left_line
    ret
__endasm;
}

static void cell_left_1(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    exx
    ld hl,(_cell_front)
    exx
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_lines)
    ld b,a
cell_left_1_line:
    push bc
    dec de
    ld a,(de)
    inc de
    swapnib
    and 0xF0
    ld c,a
    ld b,4
cell_left_1_byte:
    ld a,(de)
    swapnib
    and 0x0F
    or c
    exx
    and (hl)
    inc hl
    exx
    ld (hl),a
    inc hl
    ld a,(de)
    inc de
    swapnib
    and 0xF0
    ld c,a
    djnz cell_left_1_byte
    ld a,(_cell_step)
    add hl,a
    add de,a
    pop bc
    djnz cell_left_1_line
    ret
__endasm;
}

static void cell_right(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    exx
    ld hl,(_cell_front)
    exx
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_lines)
    ld b,a
cell_right_line:
    push bc
    ld b,4
cell_right_byte:
    ld a,(de)
    dec de
    swapnib
    exx
    and (hl)
    inc hl
    exx
    ld (hl),a
    inc hl
    djnz cell_right_byte
    ld a,(_cell_step)
    add hl,a
    add a,8
    add de,a
    pop bc
    djnz cell_right_line
    ret
__endasm;
}

static void cell_right_1(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    exx
    ld hl,(_cell_front)
    exx
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_lines)
    ld b,a
cell_right_1_line:
    push bc
    inc de
    ld a,(de)
    dec de
    and 0xF0
    ld c,a
    ld b,4
cell_right_1_byte:
    ld a,(de)
    and 0x0F
    or c
    exx
    and (hl)
    inc hl
    exx
    ld (hl),a
    inc hl
    ld a,(de)
    dec de
    and 0xF0
    ld c,a
    djnz cell_right_1_byte
    ld a,(_cell_step)
    add hl,a
    add a,8
    add de,a
    pop bc
    djnz cell_right_1_line
    ret
__endasm;
}

/* The same in C, for the last one. In the others, cell_from goes up, or there is no
 * `rest`, or the halves of *cell_from change places:
static void cell_right_1(void)
{
    uint8_t x, rest;

    for (; cell_lines; --cell_lines, cell_to += cell_step, cell_from += cell_step + 8) {
        rest = cell_from[1] & 0xF0;
        for (x = 4; x; --x, --cell_from) {
            *cell_to++ = (*cell_from & 15 | rest) & *cell_front++;
            rest = *cell_from & 0xF0;
        }
    }
}
 */

static uint8_t cut_page;
static uint16_t cut_from;

static const uint8_t *picture_at(uint8_t n)
{
    cut_page = PAGE_CAST;
    while (n >= 10) {
        n -= 10;
        ++cut_page;
    }
    cut_from = CAST_FIRST + (uint16_t)n * 768;
    return WIN0 + cut_from;
}

static uint8_t kinds[24], numbers[24], row_open[6];
static const uint8_t open[32] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
};

/* Makes the patterns of somebody indoors, in the buffer n. x, y are pixels of the
 * town. Returns 0 when nothing of him shows. */
static uint8_t cut_make(uint8_t n, uint8_t picture, uint8_t wide, uint8_t mirrored, uint16_t x, uint16_t y)
{
    static uint8_t columns, rows, stride, i, r, c, k, seen, cx, cy, lead;
    static uint8_t *to;
    static const uint8_t *from;
    static uint16_t fronts_of_line;
    static uint8_t fronts_more;
    uint8_t *p;
    const uint8_t *q;

    cx = (uint8_t)(x >> 3);
    cy = (uint8_t)(y >> 3);
    columns = wide ? 6 : 4;
    rows = wide ? 4 : 6;
    stride = wide ? 24 : 16;
    win0(PAGE_MAP);
    win1(PAGE_MAP + 1);
    seen = i = 0;
    p = WIN0 + KINDS + ((uint16_t)cy << 6) + (cx >> 2);
    k = (cx & 3) << 1;
    for (r = 0; r != rows; ++r, p += 64) {
        /* the kinds of 8 cells, from the first one that he covers */
        fronts_of_line = p[0] | (uint16_t)p[1] << 8;
        if (wide)
            fronts_more = p[2];
        for (c = k; c; c -= 2) {
            fronts_of_line >>= 2;
            if (wide) {
                fronts_of_line |= (uint16_t)(fronts_more & 3) << 14;
                fronts_more >>= 2;
            }
        }
        if ((uint8_t)fronts_of_line == 0x55 && (!wide || ((uint8_t)(fronts_of_line >> 8) & 15) == 5)) {
            row_open[r] = 0;
            i += columns;
            continue;
        }
        row_open[r] = seen = 1;
        q = WIN0 + ((uint16_t)(cy + r) << 8 | cx);
        for (c = columns; c; --c, ++q) {
            kinds[i] = (uint8_t)fronts_of_line & 3;
            numbers[i++] = *q;
            fronts_of_line >>= 2;
        }
    }
    if (!seen)
        return 0;
    to = WIN1 + (uint16_t)(n & 7) * 768;
    from = picture_at(picture);
    win0(cut_page);
    win1(PAGE_CUT + (n >> 3));
    win2(PAGE_FRONTS);
    sp_dma_fill(to, 768, 0);
    cell_step = stride - 4;
    k = (x & 7) >> 1;                   /* bytes from the left of the first cell */
    from = mirrored ? from + (wide ? 19 : 11) + k : from - k;
    for (r = i = 0; r != rows; ++r) {
        if (!row_open[r]) {
            i += columns;
            from += (uint16_t)stride * (r ? 8 : 8 - ((uint8_t)y & 7));
            to += (uint16_t)stride << 3;
            continue;
        }
        cell_lines = 8;
        lead = 0;
        if (!r) {                       /* above him is nothing */
            lead = (uint8_t)y & 7;
            cell_lines -= lead;
        }
        q = from;
        p = to + (uint16_t)stride * lead;
        for (c = columns; c; --c, ++i, p += 4) {
            if (kinds[i] != 1) {
                cell_to = p;
                cell_from = q;
                cell_front = (kinds[i] ? WIN2 + ((uint16_t)numbers[i] << 5) : open) + (lead << 2);
                if (x & 1) {
                    if (mirrored)
                        cell_right_1();
                    else
                        cell_left_1();
                } else if (mirrored)
                    cell_right();
                else
                    cell_left();
            }
            if (mirrored)
                q -= 4;
            else
                q += 4;
        }
        from += (uint16_t)stride * cell_lines;
        to += (uint16_t)stride << 3;
    }
    win2_end();
    return 1;
}

/* The first lines of a picture, for somebody behind an edge. */
static void cut_low(uint8_t n, uint8_t picture, uint8_t lines)
{
    uint8_t *to = WIN1 + (uint16_t)(n & 7) * 768;
    const uint8_t *from = picture_at(picture);

    win0(cut_page);
    win1(PAGE_CUT + (n >> 3));
    sp_dma_fill(to, 768, 0);
    memcpy(to, from, (uint16_t)lines << 4);
}

static uint8_t patterns_send(uint8_t n, uint8_t page, uint16_t from, uint8_t wide)
{
    if (uploads == UPLOADS)
        return 0;
    upload_slot[uploads] = 3 * n;
    upload_page[uploads] = page;
    upload_from[uploads] = from;
    upload_wide[uploads++] = wide;
    return 1;
}

/* --- sprites ------------------------------------------------------------- */

static uint8_t *sprite;

static void sprite_put(int16_t x, int16_t y, uint8_t pattern, uint8_t attribute)
{
    sprite[0] = (uint8_t)x;
    sprite[1] = (uint8_t)y;
    sprite[2] = attribute | (uint8_t)((uint16_t)x >> 8) & 1;
    sprite[3] = 0xC0 | pattern >> 1;
    sprite[4] = 0x80 | (pattern & 1 ? 0x40 : 0) | (uint8_t)((uint16_t)y >> 8) & 1;
    sprite += 5;
}

static uint8_t *sprites_end;

/* Hides those that the last picture had and this one has not. */
static void sprites_rest(void)
{
    uint8_t *p;

    for (p = sprite; p < sprites_end; p += 5)
        p[3] = 0x40;
    sprites_end = sprite;
}

/* A bullet: a pattern of the program's own, 4 x 2 pixels. */
static void bullet_pattern(void)
{
    uint8_t y, x;

    IO_SPRITE_SLOT = 48;
    for (y = 0; y != 16; ++y)
        for (x = 0; x != 8; ++x)
            IO_SPRITE_PATTERN = y > 1 || x > 1 ? 0 : 0xFF;
}

void cast_reset(void)
{
    uint8_t n;

    for (n = 0; n != PEOPLE; ++n) {
        moves[n].picture = NO_PICTURE;
        moves[n].state = 255;
    }
    sprite = sprites;
    sprites_end = sprites + sizeof sprites;
    sprites_rest();
    uploads = 0;
    bullet_pattern();
    ready = 0;
}

/* --- moves --------------------------------------------------------------- */

static const uint8_t parts[11] = { 0, 0, 128, 85, 64, 51, 43, 37, 32, 28, 26 };    /* 256 / n */

static uint16_t distance(int16_t d)
{
    return d < 0 ? -d : d;
}

/* How long a move of this person takes, in passes. */
static uint8_t move_time(uint8_t n, const person_t *p)
{
    uint8_t t;

    if (n == SAM - GROUP_FIRST) {
        if (STATUS & SAM_CARRIED)
            return 5;
        t = STRIDE_OF(p) ? STRIDE_OF(p) : TIMER_OF(p);
        return !t ? 1 : t > 10 ? 10 : t;
    }
    return p->flags & RUNS ? 5 : 10;
}

/* After a pass: to where, and how fast. */
void cast_pass(void)
{
    move_t *m = moves;
    const person_t *p;
    uint8_t n, s, walks;
    uint8_t column = VIEW_COLUMN - 8, row = VIEW_ROW - 7;
    int8_t way;
    int16_t dx, dy;
    uint16_t x, y;

    for (n = 0; n != PEOPLE; ++n, ++m) {
        p = PERSON(GROUP_FIRST + n);
        /* somebody far away has no moves: he shows where he is when he comes near */
        if ((uint8_t)(p->x - column) >= 48 || (uint8_t)(p->y - row) >= 34) {
            m->state = 255;
            continue;
        }
        if (m->left) {
            if (--m->left) {
                m->at_x += m->step_x;
                m->at_y += m->step_y;
            } else {
                m->at_x = m->to_x;
                m->at_y = m->to_y;
                m->step_x = m->step_y = 0;
            }
        }
        s = p->state;
        if (m->x == p->x && m->state == s && m->y == p->y)
            continue;
        way = s & RIGHT ? 1 : -1;
        walks = s & 1 && ((s & 7) < 4 || (s & 127) == 117);
        x = (uint16_t)p->x << 7;
        y = (uint16_t)p->y << 7;
        m->half = walks ? way << 2 : 0;
        if (walks) {
            x += way * 64;
            if (p->next_y && (p->y < m->y || p->next_y > p->y))
                y += 64;                /* on a stair */
        }
        m->to_x = x;
        m->to_y = y;
        dx = x - m->at_x;
        dy = y - m->at_y;
        if (m->state == 255 || (m->state ^ s) & RIGHT || distance(dx) > 384 || distance(dy) > 384) {
            m->at_x = x;
            m->at_y = y;
            m->step_x = m->step_y = 0;
            m->left = 0;
        } else {
            m->left = move_time(n, p);
            m->step_x = m->step_y = 0;
            if (m->left == 1) {
                m->step_x = dx;
                m->step_y = dy;
            } else {                    /* dx and dy have 9 bits at most */
                if (dx)
                    m->step_x = (dx * parts[m->left]) >> 8;
                if (dy)
                    m->step_y = (dy * parts[m->left]) >> 8;
            }
        }
        m->state = s;
        m->x = p->x;
        m->y = p->y;
    }
    for (n = 0; n != 2; ++n) {
        const uint8_t *b = ORIG(BULLETS + 4 * n);

        shots[n].there = b[2];
        shots[n].x = (uint16_t)(VIEW_X + b[1]) << 3;
        shots[n].y = ((uint16_t)(VIEW_Y + b[2]) << 3) + (b[3] & 7);
    }
}

static void person_show(uint8_t n, move_t *m, uint8_t part)
{
    static int16_t sx, sy;
    static uint8_t low_y[3], high_y[3];
    uint8_t *q;
    static uint16_t x, y;
    uint8_t s = m->state & 127, right = m->state & RIGHT, wide = 0, mode, picture, w = 24, attribute, i, columns, rows, a, c;
    const person_t *p = PERSON(GROUP_FIRST + n);

    x = m->at_x;
    y = m->at_y;
    if (m->left) {
        x += (m->step_x * part) >> 4;
        y += (m->step_y * part) >> 4;
    }
    x >>= 4;
    y >>= 4;
    x -= m->half;
    sx = x - scroll_x;
    sy = y - scroll_y;
    if (sx <= -40 || sx >= 256 || sy <= -40 || sy >= AREA_ROWS)
        return;
    picture = picture_of(s, guise_now);
    if (picture == NO_PICTURE)
        return;
    if ((s & 7) == 7 && s < 120) {
        wide = 1;
        w = 40;
    } else if (s >= 120)
        w = 16;
    attribute = s < 16 || s == 31 ? guise_now << 4 : slices[s >> 3] << 4;
    if (s == 62 || s == 70)
        attribute = 0xC0;
    else if (s == 54)
        attribute = 0x90;
    mode = p->z & 1 ? 2 : s == 54 ? 1 : 0;
    if (mode & 2) {                     /* 1 is behind an edge, 2 indoors */
        mode |= right;
        if (m->picture != picture || m->mode != mode || m->made_x != x || m->made_y != y || m->age != map_age) {
            if (m->mode & 2 && (cuts == CUTS || (!m->waits && cuts + waiting >= CUTS))) {
                m->waits = 1;
                x = m->made_x;
                y = m->made_y;
                sx = x - scroll_x;
                sy = y - scroll_y;
                goto old;
            }
            if (m->waits) {
                m->waits = 0;
                --waiting;
            }
            ++cuts;
            m->shown = cut_make(n, picture, wide, right, x, y);
            if (m->shown)
                patterns_send(n, PAGE_CUT + (n >> 3), (uint16_t)(n & 7) * 768, wide);
            win_end();
        }
        m->picture = picture;
        m->mode = mode;
        m->made_x = x;
        m->made_y = y;
        m->age = map_age;
    old:
        sx -= x & 7;
        sy -= y & 7;
        right = 0;
        w = 0;
    } else if (mode == 1) {
        if (y >= 304)
            return;
        a = (uint8_t)(304 - y);
        if (a > 40)
            a = 40;
        if (m->picture != picture || m->mode != mode || m->made_y != y) {
            if (uploads == UPLOADS)
                return;
            cut_low(n, picture, a);
            patterns_send(n, PAGE_CUT + (n >> 3), (uint16_t)(n & 7) * 768, 0);
            win_end();
        }
        m->shown = 1;
    } else {
        if (m->picture != picture || m->mode) {
            picture_at(picture);
            if (!patterns_send(n, cut_page, cut_from, wide))
                return;
        }
        m->shown = 1;
    }
    if (!(mode & 2)) {
        m->picture = picture;
        m->mode = mode;
        m->made_y = y;
    }
    if (!m->shown)
        return;
    columns = wide ? 3 : 2;
    rows = wide ? 2 : 3;
    i = 6 * n;
    if (right)
        attribute |= 8;
    sy += 32;
    for (a = 0; a != rows; ++a, sy += 16) {
        low_y[a] = (uint8_t)sy;
        high_y[a] = 0x80 | (uint8_t)((uint16_t)sy >> 8) & 1;
    }
    sx += 32;
    if (right)
        sx += w - 16;
    q = sprite;
    for (c = columns; c; --c) {
        x = sx;
        for (a = 0; a != rows; ++a, ++i) {
            *q++ = (uint8_t)x;
            *q++ = low_y[a];
            *q++ = attribute | (uint8_t)(x >> 8) & 1;
            *q++ = 0xC0 | i >> 1;
            *q++ = i & 1 ? high_y[a] | 0x40 : high_y[a];
        }
        if (right)
            sx -= 16;
        else
            sx += 16;
    }
    sprite = q;
}

void cast_frame(uint8_t part)
{
    static uint8_t order[PEOPLE], z_of[PEOPLE];
    uint8_t n, z, k = 0, column = VIEW_COLUMN - 5, row = VIEW_ROW - 5, i;
    const move_t *m = moves;

    sprite = sprites;
    uploads = cuts = waiting = 0;
    guise_now = GUISE;
    for (n = 0; n != PEOPLE; ++n, ++m)
        if ((uint8_t)(m->x - column) < 39 && (uint8_t)(m->y - row) < 26 && m->state != 255) {
            z_of[k] = PERSON(GROUP_FIRST + n)->z;
            if (z_of[k] == 1)
                waiting += m->waits;
            order[k++] = n;
        }
    /* those indoors, then those before the walls, then the street */
    for (z = 1; z != 8; z <<= 1)
        for (i = 0; i != k; ++i)
            if (z_of[i] == z)
                person_show(order[i], moves + order[i], part);
    for (n = 0; n != 2; ++n)
        if (shots[n].there)
            sprite_put(shots[n].x - scroll_x + 32, shots[n].y - scroll_y + 32, 96, 0xF0);
    sprites_rest();
}
