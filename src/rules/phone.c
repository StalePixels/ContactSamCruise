/* The telephone. */
#include <stdint.h>
#include "rules/play.h"

#define OFFICE 92
#define POLICE 112
#define RINGING ORIG(27467)     /* phone, name that it wants, message */
#define WAITING ORIG(27506)     /* the same, for who rings there */

/* PHONE_FLAGS */
#define P_ANSWERED  0x80        /* he took one that was ringing */
#define P_NAME      0x40        /* 'who is there?' */
#define P_CALLS     0x20
#define P_CLICKS    0x10
#define P_OVER      0x02

uint8_t phone_id;

/* The entry of a phone, or its end. */
static uint8_t *entry_of(uint8_t *t, uint8_t phone, uint8_t *found)
{
    for (; *t != phone; t += 3)
        if (*t >= 254) {
            *found = 0;
            return t;
        }
    *found = 1;
    return t;
}

uint8_t phone_here(void)
{
    uint8_t x = front_of(ME), found;

    if (!(x & 7) || (x & 7) == 7 || !fixture_find(x, ME->y, 2))
        return 0;
    phone_id = ((uint8_t)(window_at >> 8) - 185) << 5 | (uint8_t)window_at & 31;
    if ((uint8_t)((uint8_t)(frames_now() >> 8) - RING_TIME) < 3)
        return 1;
    entry_of(RINGING, phone_id, &found);
    return found + 1;
}

void phone_take(void)
{
    uint8_t what = phone_here(), i;

    if (!what)
        return;
    for (i = 0; i != 5; ++i)
        DIALLED[i] = 0;
    PHONE_FLAGS = what == 2 ? P_ANSWERED : 0;
    STATUS = SAM_PHONES;
    PHONE_HELD = phone_id;
    if (what == 2)
        RING_TIME = (uint8_t)(frames_now() >> 8);
    else
        money_add(-2);
    message_urgent(41);
    sam_acts();
}

/* A key, in small letters, or 0. H hangs up, and that is 1. */
static uint8_t phone_key(void)
{
    uint8_t c;

    TIMER = 4;
    c = letter_get();
    if (!c)
        return 0;
    c |= 32;
    if (c != 'h')
        return c;
    STATUS = 0;
    PHONE_CALLED = 0;
    sam_acts();
    return 1;
}

static void says_last(uint8_t message)
{
    PHONE_CALLED = 0;
    PHONE_FLAGS = P_OVER;
    message_urgent(message);
}

static void says_entry(uint8_t *e)
{
    *e = 0;                             /* only once */
    says_last(e[2]);
}

static void asks_name(void)
{
    message_urgent(37);
    PHONE_FLAGS |= P_NAME;
}

void police_call(void)
{
    static uint8_t x, y;
    uint8_t z = sam_place(&x, &y);

    POLICE_FLAGS = 1;
    POLICE_TO_X = x;
    POLICE_TO_Y = y;
    POLICE_TO = place_at(x, y, z);
}

/* Somebody answers. */
static void answer(uint8_t phone, uint8_t *table)
{
    uint8_t found, n, *e = entry_of(table, phone, &found);

    if (found) {
        if (!e[1]) {
            says_entry(e);
            return;
        }
        PHONE_ENTRY = PHONE_AT(e + 1);
        asks_name();
        return;
    }
    PHONE_ENTRY = PHONE_AT(e);
    if (phone == OFFICE)
        says_last(50);
    else if (phone == POLICE) {
        police_call();
        says_last(51);
    } else {
        n = chance() & 3;
        if (n)
            says_last(42 + n);
        else
            asks_name();
    }
}

static void name_given(void)
{
    uint8_t c = phone_key(), *e;

    if (c < 'a' || (c >= 'h' && c != 's'))
        return;
    if (c == 's')
        c = 'h';
    c += 7;                             /* the message with that name */
    MESSAGE_1 = c;
    message_urgent(40);
    e = ORIG(PHONE_ENTRY);
    if (*e == c)
        says_entry(e - 1);
    else
        says_last(46);
}

/* Is somebody there to take it? One that is not in the view always answers. */
static uint8_t somebody_there(void)
{
    uint8_t id = PHONE_CALLED, x = (id & 31) << 3, y, n;
    const person_t *p;

    if (id != OFFICE && (x < VIEW_X || (x >= 32 && (uint8_t)(x - 32) >= VIEW_X)))
        return 1;
    y = (id >> 5) * 6 + 7;
    for (n = GROUP_FIRST; n != SAM; ++n) {
        p = PERSON(n);
        if (p->y == y && (p->x & 248) == x)
            return 1;
    }
    return 0;
}

/* The phone with the number that he dialled, or 0. */
static uint8_t number_find(void)
{
    const uint8_t *t = ORIG(27392);
    uint8_t n, i;

    for (n = 15; n; --n, t += 5) {
        for (i = 0; i != 4 && t[i + 1] == DIALLED[i]; ++i)
            ;
        if (i == 4)
            return *t;
    }
    return 0;
}

static void digit_done(void)
{
    uint8_t *d = DIALLED, id;

    PHONE_FLAGS = 0;
    id = 0;
    if (*d != '0') {
        if ((uint8_t)(d[0] + d[1] + d[2]) == 171)
            id = POLICE;                /* 999, and nothing else adds up to it */
        else {
            if (!(d[3] & 32))
                return;
            id = number_find();
        }
    }
    if (!id || id == PHONE_HELD) {
        says_last(47);
        return;
    }
    PHONE_CALLED = id;
    PHONE_FLAGS = P_CALLS;
    message_urgent(49);
}

void phone_does(void)
{
    uint8_t f = PHONE_FLAGS, c, *d;

    if (f & P_NAME) {
        name_given();
        return;
    }
    if (!(f & (P_OVER | P_ANSWERED | P_CALLS)) && f & P_CLICKS) {
        TIMER = 3;
        if (--ME->delay)
            sound(SOUND_STEP);
        else
            digit_done();
        return;
    }
    c = phone_key();
    if (c == 1 || f & P_OVER)
        return;
    if (f & P_ANSWERED)
        answer(PHONE_HELD, RINGING);
    else if (f & P_CALLS) {
        if (somebody_there())
            answer(PHONE_CALLED, WAITING);
    } else if (c >= '0' && c <= '9') {
        for (d = DIALLED; *d & 32; ++d)
            ;
        *d = c;
        ME->delay = (c == '0' ? 10 : c - '0') + 1;
        PHONE_FLAGS = P_CLICKS;
        message_urgent(42);
    }
}
