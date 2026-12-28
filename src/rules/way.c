/* The way to a place, for everybody, and for Sam in the demo. */
#include <stdint.h>
#include "rules/folk.h"

uint8_t aim_x;

#define place_of(p) place_at(p->x, p->y, p->z)

/* --- the way to a place --------------------------------------------------- *
 *
 * next_move gives the next thing to do: 0 he is there, 1 right, 2 left, 3 up,
 * 4 down, 5 open a door from inside, 6 knock or use a key. */
#define HOUSE(id) ((id) & 0xF0)
#define HOTEL     0x90

static uint8_t toward(person_t *p)
{
    aim_x = p->to_x;
    return p->x == aim_x ? 0 : p->x < aim_x ? 1 : 2;
}

static uint8_t to_side(uint8_t x, uint8_t to)
{
    return x < to ? 1 : 2;
}

/* Down to the ground floor: to the stairs, and down them. */
static uint8_t go_down(person_t *p, uint8_t floor)
{
    return floor & 1 || p->x == stair_down ? 4 : to_side(p->x, stair_down);
}

/* Out of the house, from the ground floor. */
static uint8_t go_out(person_t *p)
{
    if (p->x != stair_down)
        return to_side(p->x, stair_down);
    return spot(p) == 3 ? 4 : 5;
}

static uint8_t go_up(person_t *p, uint8_t floor)
{
    return floor & 1 || p->x == stair_up ? 3 : to_side(p->x, stair_up);
}

/* The hotel has stairs and doors at both sides. Returns his place, or 128 more
 * than a move. */
static uint8_t hotel_move;

static uint8_t hotel(person_t *p)
{
    uint8_t id = place_of(p), t;

    hotel_move = 255;
    if (!id) {
        if (HOUSE(p->to_place) == HOTEL) {
            t = p->x + (p->to_place < 149 ? p->to_x : 79) - 158;
            t = t & 128 ? 67 : 88;
            B(65448) = t;
            B(65449) = t + 2;
        }
        return id;
    }
    if (id >= 149 || HOUSE(id) != HOTEL)
        return id;
    if (id != 145) {
        t = p->to_x + p->x - 158;
        stair_down = t & 128 ? 76 : 81;
        return id;
    }
    p->where = 0;                       /* the front steps */
    if (HOUSE(p->to_place) != HOTEL)
        return id;
    p->where = 1;
    if (p->to_place < 149) {
        hotel_move = toward(p);
        return id;
    }
    t = p->x < 79 ? 76 : 82;
    if (t < p->x) {
        /* Fault: this should be the move 2, to the left. It counts as a place
         * with that number, and he looks for the stairs down from there. */
        if (p->state & RIGHT)
            return 2;
    } else if (!(p->state & RIGHT))
        hotel_move = 1;
    return id;
}

/* At the outside of an entrance: is he where he can go in, and does he face it?
 * Returns 0, or the way to go. */
static uint8_t before_door(person_t *p)
{
    uint8_t x = p->x;

    if (x == stair_down && x)
        return p->state & RIGHT ? 2 : 0;
    if (x == stair_down || x == (uint8_t)(stair_down - 1))
        return p->state & RIGHT ? 0 : 1;
    return x < (uint8_t)(stair_down - 1) ? 1 : 2;
}

static uint8_t from_street(person_t *p)
{
    const uint8_t *door = ORIG(65430 + (HOUSE(p->to_place) >> 3));
    uint8_t x = p->x;

    aim_x = door[0];
    if (aim_x == x) {
        if (!(p->state & RIGHT))
            return 1;
    } else {
        if (aim_x > x)
            return 1;
        aim_x = door[1];
        if (aim_x != x || p->state & RIGHT)
            return 2;
    }
    p->where = 1;
    return 3;
}

static uint8_t on_escape(person_t *p)
{
    uint8_t up = 1;

    if (p->to_place == 255) {
        if (p->to_y == p->y)
            return toward(p);
        up = p->to_y < p->y;
    }
    spot(p);
    if (up)
        return spot_dirs & 16 ? 3 : 2;
    return spot_dirs & 8 ? 4 : 1;
}

/* To another floor of the house that he is in. */
static uint8_t same_house(person_t *p, uint8_t id)
{
    uint8_t to = p->to_place, r;

    if (id == to) {
        if (p->to_y == p->y)
            return toward(p);
        return p->to_y < p->y ? 3 : 4;
    }
    if (id > to) {
        if ((id & 15) != 4)
            return go_down(p, id & 15);
        if ((to & 15) == 2 && p->x == p->to_x && spot(p) == 3)
            return 0;
        return go_out(p);
    }
    if ((id == 252 || id == 108) && to == id + 1) {     /* to the edge of the roof */
        if (p->to_x < p->x)
            return p->state & RIGHT ? 2 : 3;
        return p->state & RIGHT ? 3 : 1;
    }
    if ((id & 15) != 2)
        return go_up(p, id & 15);
    if ((to & 15) == 4 && p->x == p->to_x && spot(p) == 3)
        return 0;
    r = before_door(p);
    if (r)
        return r;
    if (spot(p) != 3)
        return 6;
    p->z = 1;
    return 3;
}

/* Down the front steps, to the side of where he goes. */
static uint8_t down_steps(person_t *p)
{
    spot(p);
    if (p->x < p->to_x)
        return spot_dirs & 4 && !(p->state & RIGHT) ? 1 : 4;
    return spot_dirs & 8 && p->state & RIGHT ? 2 : 4;
}

uint8_t next_move(person_t *p)
{
    uint8_t id = hotel(p), here, there;

    if (hotel_move != 255)
        return hotel_move;
    p->where = 0;
    if (!id)
        return p->to_place ? from_street(p) : toward(p);
    p->where = 1;
    if (id == 255)
        return on_escape(p);
    if (p->to_place == 255 && id == 253)
        return 4;
    here = HOUSE(id);
    there = HOUSE(p->to_place);
    if (here == there)
        return same_house(p, id);
    p->where = 2;
    /* between the police station and number 27 the roofs can be shorter */
    if (((there == 0x60 && here == 0x70) || (there == 0x70 && here == 0x60)) && (uint8_t)(id + p->to_place) >= 225)
        return go_up(p, id);
    here = id & 15;
    if (here == 4)
        return go_out(p);
    return here == 1 ? down_steps(p) : go_down(p, here);
}

/* For the demo. */
uint8_t folk_sam_way(void)
{
    return next_move(PERSON(SAM));
}
