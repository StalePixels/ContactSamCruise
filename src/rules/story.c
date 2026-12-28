/* What drives the story: events, things to find, money, bullets, and the
 * scenes between its parts. */
#include <stdint.h>
#include "rules/play.h"

uint8_t story_goes_on;

void cut(uint8_t message)
{
    cut_message = message;
    cut_window = 57;                    /* his office */
    cut_x = 216;
    cut_y = 8;
}

/* --- the event table ------------------------------------------------------
 *
 * An event is: flags, its length, conditions, and changes of memory. Bit 0 of
 * the flags: it is over. Bit 6: it is never over. Both the conditions and the
 * changes have addresses of the original. */
#define IF_EQUAL 40
#define IF_OTHER 32
#define IF_LESS  56             /* and 48: not less */

#define ACT_NONE   30051
#define ACT_POLICE 31236
#define ACT_NEXT   24914

static uint8_t holds(const uint8_t *c)
{
    uint8_t v = *orig_at(c[0] | (uint16_t)c[1] << 8);

    switch (c[2]) {
    case IF_EQUAL:
        return v == c[3];
    case IF_OTHER:
        return v != c[3];
    case IF_LESS:
        return v < c[3];
    }
    return v >= c[3];
}

void events(void)
{
    uint8_t *e = orig_at(24544), *c, n;

    EVENT_ACTION = ACT_NONE;
    for (; *e != 255; e += e[1] + 1) {
        if (*e & 1)
            continue;
        c = e + 3;
        for (n = e[2]; n && holds(c); --n)
            c += 4;
        if (n)
            continue;
        for (n = *c++; n; --n, c += 3)
            *orig_at(c[0] | (uint16_t)c[1] << 8) = c[2];
        if (!(*e & 64))
            ++*e;
    }
    if (EVENT_ACTION == ACT_POLICE)
        police_call();
    else if (EVENT_ACTION == ACT_NEXT)
        story_goes_on = 1;
}

/* --- things ---------------------------------------------------------------
 *
 * An entry is: flags, x, y, and a bit, an amount or a message. */
#define THINGS_TABLE ORIG(32028)
#define T_GONE    0x01
#define T_KEY     0x10
#define T_MESSAGE 0x20
#define T_THING   0x40          /* he has to bend for it */

void things_find(void)
{
    uint8_t *t, f, v;

    thing_near = 0;
    for (t = THINGS_TABLE; *t != 255; t += 4) {
        if (*t & T_GONE || t[1] != ME->x || t[2] != ME->y)
            continue;
        f = *t;
        v = t[3];
        if (f & T_THING) {
            if ((ME->state & 127) == 6) {
                ++*t;
                THINGS |= v;
                break;
            }
            thing_near = v;
            continue;
        }
        ++*t;
        if (f & T_MESSAGE) {
            message_add(v);
            continue;
        }
        if (f & T_KEY) {
            KEYS |= v;
            v = 100;
        }
        money_add(v);
        sound(SOUND_BONUS);
    }
}

void things_lose(void)
{
    uint8_t *t;

    for (t = THINGS_TABLE; *t != 255; t += 4)
        if (*t & T_GONE && *t & T_THING && THINGS & t[3]) {
            THINGS ^= t[3];
            --*t;
        }
}

/* --- the panel ------------------------------------------------------------ */

#define ICON_FUSE  0x80
#define ICON_DOOR  0x40
#define ICON_LIGHT 0x20
#define ICON_PHONE 0x10

void icons_set(void)
{
    const person_t *s = ME;
    const uint8_t *d = ORIG(29647);
    uint8_t n, bit;

    if (s->state & 1)
        return;
    icons = 0;
    phone_rings = 0;
    if (STATUS)
        return;
    if (POLICE_FLAGS & 128)
        icons = ICON_DOOR;
    else if (s->y == 31 || s->y == 33) {
        if (s->y == 33)
            d += 13;
        for (; *d != 255; ++d)
            if (*d == s->x)
                icons = ICON_DOOR;
    }
    if (!(s->z & 1))
        return;
    if (s->y != 33) {
        if (s->y % 6 != 1)
            return;
        d = ORIG(29635);
        for (n = 6, bit = 1; n; --n, bit <<= 1, d += 2)
            if (d[0] == s->y && d[1] == s->x && !(FUSES_BLOWN & bit))
                icons |= ICON_FUSE;
    }
    if (light_switch(ME))
        icons |= ICON_LIGHT;
    n = phone_here();
    if (n) {
        icons |= ICON_PHONE;
        phone_rings = n == 2;
    }
}

/* --- bullets ----------------------------------------------------------------
 *
 * x and y are cells of the view. The flags: bit 7 to the right, 6 not level,
 * 4 up. Bits 0 to 2: its line in the cell. */
static uint8_t hits_sam(uint8_t x, uint8_t y)
{
    const person_t *s = ME;
    const uint8_t *t;
    uint8_t rows = 5, columns = 3, state = s->state, ref, i;

    if (s->z == 1)
        return 0;
    if ((state & 7) == 7) {
        rows = 3;
        columns = 5;
    }
    x += VIEW_X - s->x;
    y += VIEW_Y - s->y;
    if (x >= columns || y >= rows)
        return 0;
    if (state & RIGHT)
        x = columns - 1 - x;
    if (!(state & 7))
        state += 2;
    ref = *ORIG((uint16_t)(215 + x * rows + y) << 8 | state | 128);
    if (!ref)
        return 0;
    if (ref >= 16 && ref < 26)
        return 1;
    for (t = ORIG(25990), i = 9; i; --i)
        if (*t++ == ref)
            return 1;
    return 0;
}

static void bullet_move(uint8_t *b)
{
    b[1] += b[0] - VIEW_X;
    b[0] = VIEW_X;
    if (b[1] >= 32 || !b[2] || VIEW_Y != 20)
        goto gone;
    b[3] ^= 32;
    b[1] += b[3] & 128 ? 1 : -1;
    if (b[1] & 32)
        goto gone;
    if (b[3] & 64) {
        if (b[3] & 16) {
            if (!(b[3] & 7))
                --b[2];
            b[3] = (b[3] | 8) - 1;
        } else {
            b[3] = (b[3] & ~8) + 1;
            if (!(b[3] & 7) && ++b[2] == 20)
                goto gone;
        }
    }
    if (!hits_sam(b[1], b[2]))
        return;
    sound(SOUND_HIT);
    if (AID_KITS & 128)
        AID_KITS <<= 1;
    else {
        AID_KITS = 0;
        BUCKS = 0;
        cut(99);
        return;
    }
gone:
    b[2] = 0;
}

void bullets_move(void)
{
    if (--BULLET_TIMER)
        return;
    BULLET_TIMER = 6 - ((uint8_t)(BUCKS >> 8) & 3);
    bullet_move(ORIG(BULLETS));
    if (!cut_message)
        bullet_move(ORIG(BULLETS + 4));
}

/* --- in turn, one for each second pass -------------------------------------*/

static void doors_close(void)
{
    uint8_t d, *f = ORIG(DOORS + 10);

    for (d = 249; d != 239; --d)
        if (*--f & 7 && !(--*f & 7))
            door_toggle(d);
}

static void fuses_mend(void)
{
    uint8_t n;

    for (n = 162; n != 168; ++n)
        if (B(0x7F00 + n) && !--B(0x7F00 + n)) {
            fuse_mark(n);
            return;
        }
}

/* Time is money, and points. */
static void time_counts(void)
{
    uint16_t t;

    if (!MODE)
        return;
    t = frames_now();
    if ((uint16_t)(t - SCORE_TIME) < 256)
        return;
    SCORE_TIME = t;
    ++SCORE;
    show_number(NUMBER_SCORE);
    money_add(-1);
    if (!BUCKS)
        cut(34);
}

void tasks(void)
{
    switch (--TASK_TIMER & 7) {
    case 0:
        if (!(TASK_TIMER & 15))
            doors_close();
        break;
    case 2:
        message_update();
        break;
    case 4:
        fuses_mend();
        break;
    case 6:
        time_counts();
    }
}

/* --- a new game, and the next part ---------------------------------------- */

static void person_start(uint8_t n, const uint8_t *from, uint8_t size)
{
    uint8_t *p = (uint8_t *)PERSON(n), i;

    for (i = 5; i != size; ++i)
        p[i] = 0;
    p[0] = from[0];
    p[1] = from[1];
    p[2] = from[2];
    p[3] = 0;
    p[4] = from[3];
    p[23] = from[4];
    p[24] = from[5];
}

static void groups_start(void)
{
    const uint8_t *from = ORIG(65198);
    uint8_t *p, n, i, k;

    for (n = GROUP_FIRST; n != GROUP_END; ++n)
        for (p = (uint8_t *)PERSON(n), i = 5; i; --i, p += 25, from += 6) {
            for (k = 3; k != 23; ++k)
                p[k] = 0;
            p[0] = from[0];
            p[1] = from[1];
            p[2] = from[2];
            p[4] = from[3];
            p[23] = from[4];
            p[24] = from[5];
        }
}

/* The people of a part of the story, and the scene before it. */
static void part_start(void)
{
    uint8_t n, at = 32 + 6 * MODE;
    const uint8_t *from;

    for (n = POLICE_1; n != PEOPLE_END; ++n) {
        from = ORIG((uint16_t)n << 8 | at);
        if (from[5])
            person_start(n, from, 32);
    }
    from = ORIG(SAM << 8 | at);
    cut_window = from[1];
    cut_x = from[2];
    cut_y = from[3];
    cut_message = from[4];
}

void rules_next(void)
{
    story_goes_on = 0;
    ++MODE;
    part_start();
}

void rules_new(void)
{
    uint8_t *p = ORIG(32512), i, d, dark_houses = 0;
    uint8_t *e;

    story_goes_on = 0;
    for (i = 0; i != 6; ++i)
        dark_houses = dark_houses << 1 | (B(FUSE_DELAYS + i) != 0);
    for (i = 0; i != 222; ++i)
        p[i] = 0;
    for (i = 167; dark_houses; --i, dark_houses >>= 1)     /* a game before this one left them so */
        if (dark_houses & 1)
            fuse_mark(i);
    for (i = 0; i != 32; ++i)
        p[224 + i] = B(65504 + i);
    p = ORIG(48384);
    for (i = 0; i != 32; ++i, ++p)
        if (*p >= 80 && *p < 83) {
            if (*p == 80)
                p[256] = 83;
            *p |= 4;
        }
    for (d = 240; d != 250; ++d)
        show_door(d);
    groups_start();
    HISCORE = NEXT_HISCORE;
    show_number(NUMBER_HISCORE);
    show_number(NUMBER_SCORE);
    money_add(50);
    message_next();
    for (i = 0; i != 25; ++i)
        ORIG(27467)[3 * (uint16_t)i] = B(27544 + i);
    for (e = orig_at(24544); *e != 255; e += e[1] + 1)
        *e = *e & 0xFE | *e >> 7;
    for (e = THINGS_TABLE; *e != 255; e += 4)
        *e = *e & 0xFE | *e >> 7;
    ROPE = B(47387) = 11;
    show_rope();
    part_start();
}

/* --- scenes ----------------------------------------------------------------
 *
 * Sam walks up and down in a dark town, with a light on, until the player has
 * read the message. */
void dark(void)
{
    uint8_t i;

    for (i = 0; i != 96; ++i)
        ORIG(32512)[i] = 0;
    show_black();
}

void light_all(void)
{
    uint8_t i;

    for (i = 0; i != 80; ++i)
        REFRESH[i] = 255;
    flush();
}

static void scene_open(void)
{
    person_t *s = ME;
    uint8_t to = cut_x, x, w, *r, i;

    dark();
    s->state = 0;
    s->x = ((cut_window & 3) << 3) + 5 + to;
    s->y = ((cut_window - 12) >> 2) + cut_y;
    s->z = 1;
    VIEW_Y = cut_y;
    while (VIEW_X != to)
        view_step(VIEW_X < to ? SCROLL_RIGHT : SCROLL_LEFT, 0);
    show_scene(((cut_window & 3) << 3), (cut_window - 12) >> 2);
    x = front_of(s);
    if (fixture_find(x, s->y, 192)) {
        w = *ORIG(window_at);
        if (fixture & 32) {
            if (w & 32)
                lights_toggle(window_at);
        } else {
            if (w & 2)
                w &= ~1;
            if (w & 128)
                w &= ~64;
            *ORIG(window_at) = w & ~32;
            window_toggle(window_at, 0);
        }
    }
    r = ORIG(32512 + cut_window);
    for (i = 6; i; --i, r += 4)
        *r = 255;
    flush();
}

uint8_t rules_scene(void)
{
    person_t *s = ME;
    uint8_t n = cut_message, way, x, turns;

    scene_open();
    cut_message = 0;
    MESSAGE_WATCH = n;
    message_add(n);
    GUISE = 0;
    PHONE_CALLED = 0;
    STATUS = 0;
    show_guise();
    for (;;) {
        STRIDE = 0;
        way = s->state & RIGHT;
        turns = 0;
        if (!(s->state & 1)) {
            icons_set();
            message_update();
            if (!message_waits())
                break;
            x = s->x & 7;
            turns = way ? x == 5 : !x;
        }
        mark(s);
        if (turns)
            put(s, s->state ^ RIGHT, s->x, s->y);
        else if (s->state & 1)
            put(s, s->state + 1 & 251, way ? s->x + 1 : s->x - 1, s->y);
        else
            put(s, s->state + 1 & 251, s->x, s->y);
        sound(SOUND_STEP);
        flush();
        message_update();
        show_pass(12);
    }
    letter_get();
    if (!BUCKS) {
        if (SCORE > NEXT_HISCORE)
            NEXT_HISCORE = SCORE;
        return 0;
    }
    show_town();
    light_all();
    return 1;
}
