/* The police and the gangsters. */
#include <stdint.h>
#include "rules/folk.h"

/* Is he close enough to Sam to pick him up? */
static uint8_t can_reach(person_t *p)
{
    static uint8_t x, y;
    uint8_t d;

    if (STATUS == SAM_CARRIED)
        return 0;
    sam_place(&x, &y);
    if ((uint8_t)(p->y + 1 - y) >= 3)
        return 0;
    d = p->state & RIGHT ? p->x + 2 : p->x;
    if ((uint8_t)(d - x) >= 3)
        return 0;
    if (PERSON(SAM)->z == p->z)
        return 1;
    /* one of them is in a doorway */
    return spot(PERSON(SAM)) == 3 || spot(p) == 3;
}

/* Sam goes on somebody's shoulder. */
void sam_take(person_t *p)
{
    person_t *s = PERSON(SAM);

    PHONE_CALLED = 0;
    if ((p->state & 112) == 16)
        POLICE_FLAGS = 0;
    STATUS = SAM_CARRIED;
    if (p->state & 1)
        settle(p);
    mark(p);
    put(p, p->state + 8, p->x, p->y);
    BYTE(p, 9) = 0;
    BYTE(s, 8) = 1;
    BYTE(s, 9) = 0;
}

/* --- gangsters ------------------------------------------------------------
 *
 * Before the command list of one who watches are 10 bytes: the region in which
 * he hunts, the one in which he watches, a disguise that he lets pass, and
 * where his list goes on when Sam comes. */
static uint8_t inside(const uint8_t *region, const person_t *p)
{
    return p->x >= region[0] && p->x < region[1] && p->y >= region[2] && p->y < region[3];
}

uint8_t gangster_near(person_t *p)
{
    p->flags |= RUNS;
    return can_reach(p);
}

uint8_t gangster_watch(person_t *p)
{
    const uint8_t *r;

    if (p->state & 4)
        return arm_down(p);
    if (strides(p))
        return DONE;
    r = ORIG(p->list - 6);
    if (!inside(r, PERSON(SAM)) || r[4] == GUISE)
        return pace_step(p);
    p->list_at = r[5];
    BYTE(p, 15) = 0;
    return command_end(p);
}

uint8_t gangster_chase(person_t *p)
{
    const uint8_t *r;
    uint8_t way;

    if (STATUS & (SAM_CARRIED | SAM_FALLS))
        return DONE;
    if (gangster_near(p)) {
        sam_take(p);
        return DONE;
    }
    if (strides(p))
        return DONE;
    r = ORIG(p->list - 10);
    if (!inside(r, PERSON(SAM)))
        return list_restart(p);
    if (!inside(r + 4, p))
        return DONE;
    aim_at_sam(p);
    way = next_move(p);
    if (way >= 5)
        return at_door(p, way);
    return way ? go(p, way) : DONE;
}

/* --- the police ------------------------------------------------------------*/

/* Does everybody outside see him? */
static uint8_t in_sight(const person_t *p)
{
    uint8_t x = p->x, part = x + 1 & 248;

    if (!(p->z & 1) || part == 8 || part == 136 || part == 192 || part == 24)
        return 1;
    if (x >= 56 && x < 104)
        return 0;
    /* Fault: this wants to know if he is on the roof, but compares his picture
     * with the height of the roof. */
    return ((x >= 104 && x < 123) || (x >= 207 && x < 222) ? 14 : 8) >= p->state;
}

static uint8_t guise_bit(uint8_t guise)
{
    return B((uint16_t)(160 + guise) << 8 | 21);
}

static void goal_set(const person_t *p)
{
    POLICE_TO_X = p->to_x;
    POLICE_TO_Y = p->to_y;
    POLICE_TO = p->to_place;
}

static void goal_take(person_t *p)
{
    p->to_x = POLICE_TO_X;
    p->to_y = POLICE_TO_Y;
    p->to_place = POLICE_TO;
}

static void guise_known(person_t *p)
{
    uint8_t g = p->guise >> 5;

    p->guise = 0;
    GUISES_KNOWN |= guise_bit(g);
    show_guise();
}

/* Does he see Sam and know him? Then he goes after him. */
static uint8_t sees_sam(person_t *p)
{
    static uint8_t x, y;
    person_t *s = PERSON(SAM);
    uint8_t dx = s->x - p->x, dy, faces = p->state & RIGHT, z, how;
    const uint8_t *reach;

    if (s->x < p->x) {
        dx = -dx;
        faces ^= RIGHT;
    }
    if ((!faces && dx >= 3) || dx >= 16)
        return 0;
    dy = s->y >= p->y ? s->y - p->y : p->y - s->y;
    if ((uint8_t)(dx + dy) >= 33)
        return 0;
    how = in_sight(s) ? 6 : light_switch(s) && !(*ORIG(window_at) & 32) ? 4 : 0;
    if (guise_bit(GUISE) & GUISES_KNOWN)
        ++how;
    if (how < 6 && in_sight(p))
        how += 2;
    reach = ORIG(29194 + 3 * how);
    if (reach[0] < dy || reach[1] < dx || reach[2] < (uint8_t)(dx + dy))
        return 0;
    if (how & 1) {
        if (p->guise)
            guise_known(p);
        aim_at_sam(p);
        goal_set(p);
        return 1;
    }
    /* he sees somebody that he does not know, and thinks about it */
    p->guise = (p->guise & 31 ? p->guise & 31 : 16) | GUISE << 5;
    z = sam_place(&x, &y);
    p->seen_x = x;
    p->seen_y = y | (z & 3) << 6;
    return 0;
}

/* The same, or he now knows who it was. */
static uint8_t recognises(person_t *p)
{
    uint8_t z;

    if (sees_sam(p))
        return 1;
    if (!p->guise)
        return 0;
    --p->guise;
    if (p->guise & 31)
        return 0;
    z = p->seen_y >> 6;
    p->to_x = p->seen_x;
    p->to_y = p->seen_y & 63;
    p->to_place = place_at(p->to_x, p->to_y, z ? z : 4);
    goal_set(p);
    guise_known(p);
    return 1;
}

/* A place in the street. */
static uint8_t stroll(person_t *p)
{
    uint8_t x = (chance() | POLICE_NEAR) & 253;

    p->to_x = x;
    p->to_y = pavement(x) ? 34 : 35;
    p->to_place = place_at(x, p->to_y, 0);
    return AGAIN;
}

/* The next step. When he is there, he takes another place. */
static uint8_t police_step(person_t *p)
{
    uint8_t way, again = 0;

    for (;;) {
        way = next_move(p);
        if (way >= 5)
            return at_door(p, way);
        if (way)
            return go(p, way);
        if (p->command == HUNTS) {
            if (POLICE_TO_Y) {
                if (POLICE_TO_Y != p->y || POLICE_TO_X != p->x) {
                    /* On the porch of the hotel, below Sam's column, he is
                     * there and not there. The original stops for ever. */
                    if (again)
                        return DONE;
                    again = 1;
                    goal_take(p);
                    continue;
                }
                POLICE_TO_Y = 0;
            }
            p->flags &= ~RUNS;
            p->command = LOOKS;
        }
        stroll(p);
    }
}

static uint8_t wanted(void)
{
    return STATUS & (SAM_CARRIED | SAM_FALLS) ? 0 : POLICE_FLAGS & 1;
}

static void lights_on(person_t *p)
{
    if (!light_switch(p) || !(*ORIG(window_at) & 32))
        return;
    if (fixture & 32)
        lights_toggle(window_at);
    else
        window_toggle(window_at, 32);
}

static void arrest(person_t *p)
{
    POLICE_TO_Y = 0;
    p->guise = 0;
    if (BUCKS >= 46) {
        sam_take(p);
        return;
    }
    money_add(-90);
    cut_message = 48;           /* in the cell */
    cut_window = 58;
    cut_x = 112;
    cut_y = 20;
}

uint8_t police_turn(person_t *p)
{
    switch (p->command) {
    case PATROL:
        p->command = PATROLS;
        stroll(p);
        return police_step(p);
    case PATROLS:
        if (strides(p))
            return DONE;
        if (wanted())
            p->command = LOOKS;
        else
            return police_step(p);
        break;
    case HUNTS:
        if (wanted()) {
            if (guise_bit(GUISE) & GUISES_KNOWN && can_reach(p)) {
                arrest(p);
                return DONE;
            }
            if (strides(p))
                return DONE;
            recognises(p);
            lights_on(p);
            return police_step(p);
        }
        break;
    case LOOKS:
        break;
    default:
        return DONE;
    }
    if (strides(p))
        return DONE;
    if (!wanted()) {
        p->guise = 0;
        p->flags &= ~RUNS;
        p->command = PATROLS;
        return police_step(p);
    }
    if (!recognises(p)) {
        if (!POLICE_TO_Y)
            return police_step(p);
        goal_take(p);
    }
    p->flags |= RUNS;
    p->command = HUNTS;
    return police_step(p);
}

/* The jailer lets Sam out, for some money that he has. */
void sam_free(person_t *p)
{
    uint8_t tens;

    BYTE(p, 9) = 0;
    if (!(POLICE_FLAGS & 128))
        return;
    POLICE_FLAGS = 0;
    do
        tens = (chance() & 7) + 2;
    while (tens * 10 >= BUCKS);         /* Fault: for ever, when he has too little */
    MESSAGE_1 = tens + '0';
    money_add(-(int16_t)(tens * 10));
    message_add(52);
}
