/* Banknotes in the wind, the hook in the air, and the sniper. */
#include <stdint.h>
#include "rules/folk.h"

/* --- banknotes ------------------------------------------------------------ */

uint8_t note_turn(person_t *p, uint8_t always)
{
    uint8_t new = 0, x, y, r, s, i;
    const uint8_t *t;

    if (!always && THINGS & 64) {
        /* the hook needs the bytes of this note. Fault: it stays in the picture */
        mark(p);
        p->command = NOTE_RESTS;
        return DONE;
    }
    if (p->to_x)
        new = 1;                        /* Sam took it */
    p->to_x = 0;
    if (!new) {
        if (VIEW_X >= 12 && (uint8_t)(VIEW_X - 12) >= p->x)
            new = 1;
        else {
            r = VIEW_X - 12;
            if ((uint8_t)(r + 60) >= 60 && (uint8_t)(r + 60) < p->x)
                new = 1;
        }
    }
    mark(p);
    x = p->x;
    y = p->y;
    if (new) {
        y = 34;
        x = VIEW_X >= 11 ? VIEW_X - 11 : 255;
    }
    /* Fault: for a new one this compares with its x. */
    i = new ? x : p->state;
    do {
        r = chance();
        s = (r & 136) + 62;
    } while (s == i);
    t = ORIG(25344 + 1 + 5 * (uint8_t)((pavement(x) ? 45 : 46) - y));
    for (i = 5; i && *t++ <= r; --i)
        ;
    if (i >= 3) {
        ++x;
        i -= 3;
    }
    if (i)
        y += (i << 1) - 3;
    put(p, s, x, y);
    return DONE;
}

/* --- the hook --------------------------------------------------------------*/

uint8_t hook_fly(person_t *p)
{
    uint8_t x = p->x;

    mark(p);
    if (--p->delay) {
        if (p->state & RIGHT)
            ++x;
        else
            --x;
        if (x) {
            put(p, p->state, x, p->y);
            return DONE;
        }
    }
    BYTE(p, 19) = 0;
    p->flags = 0;
    if (p->y < 9 && x >= 223) {
        p->y = 50;
        rope_toggle();
        return DONE;
    }
    p->y = 50;
    --B(32028);                         /* it is back where he found it */
    return DONE;
}

/* --- the sniper -----------------------------------------------------------
 *
 * He is behind a step or an area wall. `aim` counts to his next duck, and
 * `count` from his last shot. y 34 is at full height, and 50 away. */

/* 0: in the view and 8 cells or more from Sam. 1: too near. 2: not in view. */
static uint8_t range_of(uint8_t x)
{
    uint8_t s = PERSON(SAM)->x;

    if ((s >= x ? s - x : x - s) < 8)
        return 1;
    s = VIEW_X - 2 - x;
    return s >= 224 ? 0 : 2;
}

/* His picture is that of a gangster, without what is behind the wall. */
static void sniper_put(person_t *p, uint8_t state, uint8_t y, uint8_t fires)
{
    uint8_t *t = ORIG(215 << 8 | 182), c, r, *b;

    for (c = 3; c; --c)
        for (r = 0; r != 5; ++r, t += 256)
            *t = r < (uint8_t)(38 - y) ? *(t - 20) : 0;
    if (fires) {
        B(217 << 8 | 182) = 234;
        B(218 << 8 | 182) = 0;
        B(222 << 8 | 182) = 235;
        b = ORIG(BULLETS);
        if (b[2])
            b += 4;
        b[2] = y - 18;
        b[3] = (chance() & 112) + 4 | state & RIGHT;
        b[0] = VIEW_X;
        b[1] = (state & RIGHT ? p->x + 2 : p->x) - VIEW_X;
    }
    put(p, state, p->x, y);
}

static uint8_t sniper_goes(person_t *p)
{
    BYTE(p, 15) = 0;
    p->y = 50;
    return DONE;
}

static uint8_t sniper_ducks(person_t *p)
{
    mark(p);
    if (p->y == 37)
        p->y = 50;                      /* he can come back here */
    else
        sniper_put(p, p->state, p->y + 1, 0);
    return DONE;
}

uint8_t snipe_step(person_t *p)
{
    uint8_t r;

    if (p->count)
        --p->count;
    if (p->y == 50) {
        if (!--p->aim || range_of(p->x)) {
            BYTE(p, 15) = 0;
            return AGAIN;
        }
        p->y = 37;
        p->state = PERSON(SAM)->x < p->x ? 54 : 182;
        sniper_put(p, p->state, 37, 0);
        return DONE;
    }
    if (B(57014) >= NUMBER(p)) {         /* he fires in this picture */
        sound(SOUND_SNIPER);
        sniper_put(p, p->state, p->y, 0);
        return DONE;
    }
    if (VIEW_Y != 20)
        return sniper_goes(p);
    if (!--p->aim) {
        /* Fault: he ducks by one step only, and then goes on for a long time */
        mark(p);
        if (p->y == 37)
            return sniper_goes(p);
        sniper_put(p, p->state, p->y + 1, 0);
        return DONE;
    }
    r = range_of(p->x);
    if (r == 2)
        return sniper_goes(p);
    if (r == 1)
        return sniper_ducks(p);
    if (p->y >= 36) {
        mark(p);
        sniper_put(p, p->state, p->y - 1, 0);
        return DONE;
    }
    if (!(p->aim & 3) && chance() >= 160) {
        mark(p);
        sniper_put(p, p->state, p->y ^ 1, 0);
        return DONE;
    }
    if (PERSON(SAM)->z & 1 || STATUS & (SAM_CARRIED | SAM_FALLS) || p->count)
        return DONE;
    if (chance() >= 84)
        return DONE;
    if (B(BULLETS + 2) && B(BULLETS + 6))
        return DONE;
    p->count = 12;
    mark(p);
    sniper_put(p, p->state, p->y, 1);
    return DONE;
}

/* Does he come at all? The more keys Sam has, the more often. */
uint8_t snipe(person_t *p)
{
    uint8_t k, limit = 31, i;
    const uint8_t *x = ORIG(25106);

    if (VIEW_Y != 20 || STATUS & (SAM_CARRIED | SAM_FALLS))
        return DONE;
    p->flags |= RUNS;
    if (--p->to_x & 15)
        return DONE;
    for (k = KEYS; (uint8_t)(k << 1); k <<= 1)
        if (k & 128)                    /* the first key does not count */
            limit = limit << 1 | 1;
    if (chance() >= limit)
        return DONE;
    for (i = 7; i; --i, ++x) {
        p->x = *x;
        if (range_of(*x))
            continue;
        p->count = 0;
        p->aim = (chance() & 15) + 10;
        p->sub = TO_SNIPE;
        return AGAIN;
    }
    return DONE;
}
