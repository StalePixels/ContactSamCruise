/* The town, and how people stand and walk in it: in main memory, because all
 * the rules use it. docs/map.md describes the tables. */
#include <stdint.h>
#include "rules/rules.h"
#include "rules/routines.h"

uint8_t spot_dirs, spot_more, stair_up, stair_down;
uint8_t icons, thing_near, phone_rings;
uint8_t cut_message, cut_window, cut_x, cut_y;
uint16_t cells[4];
uint16_t window_at;
uint8_t fixture;

uint8_t *orig_at(uint16_t a) FASTCALL
{
#ifndef HOST
    if (a < ORIG_LOW + ORIG_LOW_SIZE)
        a += ORIG_KEPT - ORIG_LOW;
#endif
    return ORIG(a);
}

/* --- cells ----------------------------------------------------------------
 *
 * The town has 256 x 42 cells, in blocks of 8 x 6. Page 184 + y / 6 has the
 * number of each block, page 191 a bit for each of its columns, and page
 * 184 + x % 8 the column of the tiles. */
uint8_t cell_kind(uint8_t x, uint8_t y)
{
    uint8_t page = 184, block, column = x & 7, bit = 128;

    while (y >= 6) {
        y -= 6;
        ++page;
    }
    block = *ORIG((uint16_t)page << 8 | x >> 3);
    page = 160 + (y << 1);
    if (*ORIG(191 << 8 | block) & (uint8_t)(bit >> column))
        page += 12;
    return *ORIG((uint16_t)page << 8 | *ORIG((uint16_t)(184 + column) << 8 | 128 | block)) >> 6;
}

/* The first tile of a picture that faces left. A standing picture is that of
 * two states later. */
static uint8_t tile_column(uint8_t state)
{
    if (!(state & 7))
        state += 2;
    return state | 128;
}

/* Notes the cells of a person's picture that are in the view. */
void mark(person_t *p) FASTCALL
{
    static uint8_t rows, columns, bit, to, left;
    static int16_t step;
    uint8_t s = p->state & 127, r, at;
    int8_t c;
    uint8_t *tile;

    rows = 5;
    columns = 3;
    if (s >= 120)
        rows = columns = 2;
    else if ((s & 7) == 7) {
        rows = 3;
        columns = 5;
    }
    if ((VIEW_Y >= rows && VIEW_Y - rows >= p->y) || (uint8_t)(VIEW_Y + 19) < p->y)
        return;
    if ((VIEW_X >= columns && VIEW_X - columns >= p->x) || (uint8_t)(VIEW_X + 31) < p->x)
        return;
    at = (p->y - VIEW_Y + 4) << 2;
    c = p->x - VIEW_X;
    tile = ORIG(215 << 8) + tile_column(s);
    step = (int16_t)rows << 8;
    if (p->state & RIGHT) {
        for (r = columns - 1; r; --r)
            tile += step;
        step = -step;
    }
    left = columns;
    while (c < 0) {
        tile += step;
        --left;
        ++c;
    }
    bit = 128 >> (c & 7);
    at += (uint8_t)c >> 3;
    for (; left; --left, tile += step) {
        uint8_t *t = tile;

        for (r = rows, to = at; r; --r, t += 256, to += 4)
            if (*t)
                ORIG(32512)[to] |= bit;
        bit >>= 1;
        if (!bit) {
            bit = 128;
            ++at;
            if (!(at & 3))
                return;
        }
    }
}

void put(person_t *p, uint8_t state, uint8_t x, uint8_t y)
{
    p->state = state;
    p->x = x;
    p->y = y;
    mark(p);
}

void flush(void)
{
    uint8_t *r = REFRESH, y = VIEW_Y, n, x, b;

    for (n = 0; n != 80; ++n, ++r) {
        if (n && !(n & 3))
            ++y;
        b = *r;
        if (!b)
            continue;
        *r = 0;
        for (x = VIEW_X + ((n & 3) << 3); b; b <<= 1, ++x)
            if (b & 128)
                ++cells[cell_kind(x, y)];
    }
}

/* Six rows of a part of the view, from y down. e is a column of the town. */
static void rows_mark(uint8_t e, uint8_t y, uint8_t bits)
{
    uint8_t at, n;

    e -= VIEW_X;
    if (e >= 32)
        return;
    at = ((uint8_t)(y - VIEW_Y) << 2) + (e >> 3);
    for (n = 6; n && at < 96; --n, at += 4)
        ORIG(32512)[at] |= bits;
}

/* --- where somebody is ----------------------------------------------------*/

uint8_t pavement(uint8_t x) FASTCALL
{
    return x < 7 || (x >= 15 && x < 164) || x >= 199;
}

uint8_t on_street(uint8_t x, uint8_t y)
{
    return y == 34 ? pavement(x) : y > 34;
}

static uint8_t door_closed(uint8_t x)
{
    return B(48384 + ((uint8_t)(x + 1) >> 3)) & 4;
}

/* What somebody can do where he stands: 1 in the street, 2 a usual place, 3 an
 * open entrance, 4 at a closed door, 5 a special place. spot_dirs has a bit for
 * each way: 128 left, 64 right, 32 and 16 up to the left and right, 8 and 4
 * down. spot_more is for 3 and 5. */
uint8_t spot(person_t *p) FASTCALL
{
    static uint8_t key, q, type;
    const uint8_t *d;
    uint8_t x = p->x;

    if (on_street(x, p->y)) {
        p->z = 4;
        spot_dirs = B(50176 + x);
        return 1;
    }
    if (p->z == 4)
        p->z = 2;
    key = (uint8_t)(p->y - 4) << 2;
    if (!(p->z & 1))
        key |= 128;
    type = 2;
    d = ORIG(B(50432 + x) | (uint16_t)B(50688 + x) << 8);
    for (;;) {
        q = *d;
        if (q == 255 || !LOW(d)) {
            spot_dirs = 192;
            return type;
        }
        ++d;
        if (!(q & 128)) {
            if ((uint8_t)(q << 1) == key) {
                spot_dirs = *d;
                return type;
            }
            ++d;
            continue;
        }
        q <<= 1;
        if (!(q & 128)) {
            q <<= 1;
            if (q == key) {
                spot_dirs = *d++;
                spot_more = *d;
                return type == 4 ? 4 : 5;
            }
        } else {
            q <<= 1;
            if (q == (key & 127)) {
                if (d[1] & 1 && door_closed(x))
                    type = 4;       /* one of the next is for his side of it */
                else {
                    spot_dirs = *d++;
                    spot_more = *d;
                    return type == 4 ? 4 : 3;
                }
            }
        }
        d += 2;
    }
}

/* The number of a place: the house in the high half, the floor in the low one,
 * and bit 0 for the stairs. 0 is the street, 255 the fire escape or the air.
 * Also where the stairs to the next floors start. */
uint8_t place_at(uint8_t x, uint8_t y, uint8_t z)
{
    uint8_t floor, a, id;
    const uint8_t *t;

    stair_up = x;
    stair_down = y;
    if (!(z & 1) && y < 31)
        return 255;
    if (on_street(x, y))
        return 0;
    for (a = 31, floor = 10; a >= y; a -= 6)
        ++floor;
    for (t = ORIG(61184 + B(61184 + floor)); x >= *t; t += 4)
        ;
    id = t[1];
    stair_down = t[2];
    stair_up = t[3];
    floor = y == (uint8_t)(a + 6);
    if (id < 80 || (floor && (id & 15) == 4))
        return z & 1 ? id : id - 2;
    return floor ? id : id + 1;
}

/* Sam, as somebody who comes for him sees him. */
uint8_t sam_place(uint8_t *x, uint8_t *y)
{
    const person_t *s = PERSON(SAM);

    *x = s->x;
    *y = s->y;
    if (STATUS & SAM_ROLLS) {
        if ((s->state & 127) >= 15)
            *x += 2;
        *y = pavement(*x) ? 34 : 35;
        return 4;
    }
    if (STATUS & (SAM_FALLS | SAM_CARRIED)) {
        *x = 168;                       /* out of reach */
        *y = 38;
        return 2;
    }
    return s->z;
}

void aim_at_sam(person_t *p) FASTCALL
{
    static uint8_t x, y;
    uint8_t z = sam_place(&x, &y);

    p->to_x = x;
    p->to_y = y;
    p->to_place = place_at(x, y, z);
}

/* --- steps ----------------------------------------------------------------*/

void settle(person_t *p) FASTCALL
{
    uint8_t y = p->next_y;

    mark(p);
    p->next_y = 0;
    put(p, p->next_state, p->next_x, y);
}

void stand_up(person_t *p) FASTCALL
{
    mark(p);
    put(p, p->state & 248, p->state & RIGHT ? p->x + 2 : p->x, p->y - 2);
}

static uint8_t turn(person_t *p)
{
    mark(p);
    put(p, p->state ^ RIGHT, p->x, p->y);
    return 1;
}

/* Into a stride. */
static uint8_t stride(person_t *p, uint8_t way)
{
    uint8_t y = p->y;

    p->next_state = p->state ^ 2;
    p->next_x = p->state & RIGHT ? p->x + 1 : p->x - 1;
    p->next_y = way & 48 ? y - 1 : way & 12 ? y + 1 : y;
    mark(p);
    put(p, p->state + 1, p->x, way & 48 ? y - 1 : y);
    return 1;
}

/* Sam comes in at the front of a house without its key. */
static void sam_enters(uint8_t flags)
{
    const person_t *s = PERSON(SAM);

    if (KEYS & flags)
        return;
    POLICE_TO_X = s->x;
    POLICE_TO_Y = s->y;
    POLICE_TO = place_at(s->x, s->y, 1);
    POLICE_FLAGS = 1;
}

static void through_door(person_t *p, uint8_t way)
{
    uint8_t inside = p->z == 1, door;

    p->z = 1;
    if (inside) {
        if (!(way & spot_more))
            p->z = 2;
        return;
    }
    if (!(way & spot_more)) {
        p->z = 2;
        return;
    }
    if (!IS_SAM(p) || !(spot_more & 1))
        return;
    door = door_of(p);
    if (door != 245 && B(0x7F00 + door) & 248)      /* number 19 never minds */
        sam_enters(B(0x7F00 + door));
}

void rope_toggle(void)
{
    ROPE ^= 2;
    B(47387) = ROPE;
    rows_mark(208, 10, 255);
    rows_mark(216, 10, 255);
    show_rope();
}

/* Off the edge of a roof. `from` is 2 to 6, a kind of edge, or 1: somebody
 * drops Sam. The rules for Sam go on in sam.c when his STATUS says so.
 * Returns 1 when he did something. */
uint8_t step_off(person_t *p, uint8_t from)
{
    uint8_t to;

    if (from == 2 && p->x >= 206) {                 /* a rope can be there */
        if (p->x != 206 && p->state & RIGHT) {
            if (ROPE != 11)
                rope_toggle();
            return stride(p, 64);
        }
        if (ROPE != 11)
            return stride(p, p->state & RIGHT ? 64 : 128);
    }
    p->where = 0;
    if (from & 1) {
        if (!IS_SAM(p))
            return 1;                               /* nobody else dares */
        p->where = 1;
    }
    if (from == 1) {
        to = pavement(p->x) ? 34 : 35;
        p->delay = 0;
    } else {
        to = B(64326 - 2 + from);
        p->delay = 7;
    }
    p->home = to;
    if (IS_SAM(p)) {
        STATUS = SAM_FALLS;
        return 0;
    }
    BYTE(p, 15) = 0;
    if (!BYTE(p, 19)) {
        p->busy = FALLS;
    }
    if (fall_step(p) != 2)
        BYTE(p, 19) = 0;
    return 1;
}

static uint8_t special_place(person_t *p, uint8_t way)
{
    const uint8_t *to = ORIG((uint16_t)(159 + spot_more) << 8 | 22);
    uint16_t a = *to | (uint16_t)to[1] << 8;

    if (!((uint8_t)(way << 2 | way >> 6) & spot_dirs))
        return stride(p, way);
    if (a == AT_CELL_DOOR)
        return IS_SAM(p) && POLICE_FLAGS & 128 ? 1 : stride(p, way);
    if (a == AT_EDGE)
        return step_off(p, spot_more);
    return stride(p, way);
}

/* The first way of a list that is open here. The list is the original's. */
static uint8_t move(person_t *p, uint16_t list)
{
    const uint8_t *w = ORIG(list);
    uint8_t type = spot(p), way;

    while (!(way = *w & spot_dirs))
        if (!(LOW(++w) & 4))
            continue;
        else
            return 0;
    if (!((p->state & RIGHT ? 84 : 168) & way))
        return turn(p);
    if (type == 1) {
        if ((way & 48) >> 4 & spot_dirs)
            p->z = 2;
    } else if (type == 3)
        through_door(p, way);
    else if (type == 5)
        return special_place(p, way);
    return stride(p, way);
}

uint8_t move_left(person_t *p) FASTCALL
{
    return p->state & RIGHT ? turn(p) : move(p, 40985);
}

uint8_t move_right(person_t *p) FASTCALL
{
    return p->state & RIGHT ? move(p, 41241) : turn(p);
}

uint8_t move_up(person_t *p) FASTCALL
{
    return move(p, p->state & RIGHT ? 41752 : 41496);
}

uint8_t move_down(person_t *p) FASTCALL
{
    return move(p, p->state & RIGHT ? 42264 : 42008);
}

/* --- falls ----------------------------------------------------------------*/

void knock_over(person_t *p) FASTCALL
{
    mark(p);
    put(p, p->state & 248 | 7, p->state & RIGHT ? p->x - 2 : p->x, p->y + 2);
}

/* Does he come down on somebody's head? */
static uint8_t lands_on(const person_t *p)
{
    uint8_t n, d;
    person_t *q;

    for (n = GROUP_FIRST; n != PEOPLE_END; ++n) {
        q = PERSON(n);
        if (q->y != (uint8_t)(p->y + 3))
            continue;
        d = q->x - (uint8_t)(p->x - 1);
        if (d >= 3 || (q->state & 7) >= 4 || BYTE(q, 19))
            continue;
        q->busy = d == 1 ? HIT_HARD : HIT;
        return 1;
    }
    return 0;
}

uint8_t fall_step(person_t *p) FASTCALL
{
    int8_t dx = 0, dy = 1;
    uint8_t a;

    if (p->y == p->home) {
        if (!(p->where & 1))
            return 0;
        knock_over(p);
        return 1;
    }
    if ((uint8_t)(p->y + 3) == p->home && lands_on(p))
        p->where = 0;
    if (p->where & 1)
        p->z = 4;
    if (p->delay) {
        a = --p->delay;
        dx = p->state & RIGHT ? 1 : -1;
        if (a >= 5)
            dy = 0;
        if (a > 5) {
            mark(p);
            put(p, p->state + 1, p->x, p->y);
            return 2;
        }
    }
    mark(p);
    put(p, p->state & 248, p->x + dx, p->y + dy);
    return 2;
}

/* --- doors ----------------------------------------------------------------*/

uint8_t door_of(person_t *p) FASTCALL
{
    const uint8_t *t = ORIG(65462);
    uint8_t d = 240, x = p->x;

    while (x >= *t++)
        ++d;
    return d;
}

void door_toggle(uint8_t door) FASTCALL
{
    uint8_t x = B(65462 - 240 + door) & 248, *block = ORIG(48384 + (x >> 3));

    *block ^= 4;
    if (*block & 3)
        rows_mark(x, 34, 60);
    else {
        block[256] ^= 28;               /* a shop: its door is higher */
        rows_mark(x, 36, 192);
    }
    show_door(door);
}

void door_unlock(uint8_t door) FASTCALL
{
    B(0x7F00 + door) += 7;
    B(0x7F00 - 70 + door) &= 63;        /* the knock is answered */
    door_toggle(door);
}

uint8_t door_try(person_t *p, uint8_t *knock)
{
    uint8_t door = door_of(p), flags = B(0x7F00 + door), keys;

    if (flags & 7)
        return 0;
    if (flags) {
        keys = IS_SAM(p) ? KEYS : B(61962 + NUMBER(p));
        if (!(keys & flags)) {
            *knock = door - 70;
            B(0x7F00 + *knock) |= 128;
            return keys ? 1 : 2;
        }
    }
    door_unlock(door);
    return 0;
}

/* --- windows, lights and fuses --------------------------------------------
 *
 * A window has flags in the page of its floor, 185 to 189, at 64 + x / 8. */
uint8_t front_of(person_t *p) FASTCALL
{
    return p->state & RIGHT ? p->x + 2 : p->x;
}

/* Is one of the things of `what` at this place of a room? */
uint8_t fixture_find(uint8_t x, uint8_t y, uint8_t what)
{
    uint8_t floor = 255;

    if (y == 33)
        y = 31;                         /* a shop is lower */
    while (y >= 6) {
        y -= 6;
        ++floor;
    }
    if (y != 1 || floor >= 5)
        return 0;
    x >>= 3;
    fixture = B(62720 + (floor << 5 | x));
    if (!(fixture & what))
        return 0;
    window_at = (uint16_t)(185 + floor) << 8 | 64 | x;
    return 1;
}

uint8_t light_switch(person_t *p) FASTCALL
{
    uint8_t x = front_of(p), side = x & 7;

    if (!(p->z & 1) || (side && side != 7))
        return 0;
    return fixture_find(x, p->y, side ? 64 : 128);
}

uint8_t blind_or_switch(person_t *p) FASTCALL
{
    static const uint8_t what[8] = { 128, 16, 16, 4, 4, 8, 8, 64 };
    uint8_t x = front_of(p), bit = what[x & 7];

    return p->z & 1 && fixture_find(x, p->y, bit) ? bit : 0;
}

void window_mark(uint16_t window) FASTCALL
{
    uint8_t page = (uint8_t)(window >> 8), column = (uint8_t)window & 31, e = column - (VIEW_X >> 3), at, bit, c, r, t;
    uint8_t block, *tile;

    show_window(page, column);
    if (e >= 4)
        return;
    at = (page - 184) * 6 - VIEW_Y + 4;
    if (at >= 21)
        return;
    at = (at << 2) + e;
    block = B((uint16_t)page << 8 | column);
    for (c = 0, bit = 128; bit; ++c, bit >>= 1) {
        tile = ORIG((B(191 << 8 | block) & bit ? 172 << 8 : 160 << 8) | *ORIG((uint16_t)(184 + c) << 8 | 128 | block));
        for (r = 0, t = at; r != 6; ++r, tile += 512, t += 4)
            if ((*tile & 192) == 128)
                ORIG(32512)[t] |= bit;
    }
}

void window_toggle(uint16_t window, uint8_t bits)
{
    *ORIG(window) ^= bits;
    window_mark(window);
}

/* A switch for the four windows of the hotel, or for a row of floors. */
void lights_toggle(uint16_t window) FASTCALL
{
    uint8_t low = (uint8_t)window, i, e;

    if (low == 72 || low == 75) {
        for (i = 72; i != 76; ++i)
            window_toggle(window & 0xFF00 | i, 32);
        return;
    }
    e = low - 32;
    for (i = 186; i != 189; ++i, e += 32)
        if (B(62720 + e) & 32)
            window_toggle((uint16_t)i << 8 | low, 32);
}

/* The windows that a fuse is for. */
void fuse_mark(uint8_t fuse) FASTCALL
{
    uint8_t i, h;

    for (i = 192; i != 224; ++i)
        if (B(0xFF00 + i) == fuse)
            for (h = 185; h != 190; ++h)
                window_mark((uint16_t)h << 8 | 64 | i & 31);
}
