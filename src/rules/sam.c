/* What Sam does, and the pass of the rules. */
#include <stdint.h>
#include "rules/play.h"

/* the routines of the original's key table */
#define K_UP       60626
#define K_DOWN     60631
#define K_RIGHT    60636
#define K_LEFT     60641
#define K_KNOCK    62192
#define K_FUSE     29866
#define K_LIGHT    30070
#define K_BLIND    30092
#define K_GET      31204
#define K_PHONE    30458
#define K_HOOK     31713
#define K_GUISE    64218
#define K_ROLL     25784
#define K_SAULT    25789
#define K_STICK    24951
#define K_SPEED    28635

#define ROLL_AT    ORIG_WORD(58892)     /* where he is in one of these: */
#define ROLL       25724
#define SAULT      25748

uint8_t letter_get(void)
{
    uint8_t c = key_get();

    return c >= 48 && c < 128 ? c : 0;
}

static void acts(uint8_t passes)
{
    sound(SOUND_STEP);
    TIMER = passes;
    if (ME->next_y)
        STRIDE = passes;
}

void sam_acts(void)
{
    acts(8);
}

/* The end of a stride or a gesture. */
void sam_settles(void)
{
    sound(SOUND_STEP);
    settle(ME);
    camera();
}

/* A gesture. The picture of before comes back after it. */
static void gesture(uint8_t status, uint8_t picture)
{
    person_t *s = ME;

    STATUS = status;
    s->next_state = s->state;
    s->next_x = s->x;
    s->next_y = s->y;
    mark(s);
    put(s, picture, s->x, s->y);
}

static void reaches(uint8_t status)
{
    gesture(status, ME->state & 248 | 4);
    sam_acts();
}

/* --- rolls and somersaults ------------------------------------------------ */

static void note_catch(void)
{
    uint8_t n, r;
    person_t *q;

    for (n = NOTE_2; n >= NOTE_1; --n) {
        q = PERSON(n);
        if (q->y != ME->y || q->x != ME->x)
            continue;
        r = q->state & 127;
        if (r != 62 && r != 70)
            return;
        ++q->to_x;                      /* the note sees that it is gone */
        r = chance();
        money_add(r < 128 ? 1 : r < 210 ? 5 : r < 248 ? 10 : 20);
        sound(SOUND_NOTE);
        return;
    }
}

static void roll_step(void)
{
    person_t *s = ME;
    const uint8_t *t = ORIG(*ROLL_AT);
    uint8_t right = s->state & RIGHT, x, y, foot, picture;

    TIMER = 6;
    mark(s);
    x = s->x + t[right ? 1 : 0];
    y = s->y + t[2];
    picture = t[3] & 127;
    *ROLL_AT += 4;
    if (t[3] & 128) {                   /* has he landed? */
        foot = !picture ? x : right ? x + 1 : x - 1;
        if (on_street(foot, y) || on_street(foot, ++y))
            if (!picture)
                STATUS = 0;
    }
    put(s, right | picture, x, y);
    if (STATUS)
        return;
    sound(SOUND_STEP);
    if ((uint8_t)*ROLL_AT & 32)         /* it was a somersault */
        note_catch();
    camera();
}

static void roll(uint16_t table)
{
    const person_t *s = ME;

    if (!on_street(s->x, s->y) || (s->state & RIGHT ? s->x >= 250 : s->x < 4))
        return;
    STATUS = SAM_ROLLS;
    *ROLL_AT = table;
    roll_step();
}

/* --- things that he does with his hands ----------------------------------- */

static uint8_t fuse_here(void)
{
    const uint8_t *f = ORIG(29635);
    uint8_t bit;

    for (bit = 1; bit != 64; bit <<= 1, f += 2)
        if (f[0] == ME->y && f[1] == ME->x)
            return FUSES_BLOWN & bit ? 0 : bit;
    return 0;
}

static void fuse_blow(void)
{
    uint8_t bit = fuse_here(), n = 162;

    if (bit) {
        FUSES_BLOWN |= bit;
        for (; bit != 1; bit >>= 1)
            ++n;
        B(0x7F00 + n) = 96;
        fuse_mark(n);
    }
    reaches(SAM_REACHES);
}

static void light(void)
{
    if (light_switch(ME)) {
        if (fixture & 32)
            lights_toggle(window_at);
        else
            window_toggle(window_at, 32);
    }
    reaches(SAM_REACHES);
}

static void blind(void)
{
    uint8_t what = blind_or_switch(ME);

    if (what & 28)
        window_toggle(window_at, what == 8 ? 1 : 64);
    reaches(SAM_REACHES);
}

static void knock(void)
{
    static uint8_t bell;
    person_t *s = ME;
    uint8_t door;

    STATUS = 0;
    if (spot(s) != 4) {
        sam_settles();
        return;
    }
    if (!(s->z & 1)) {
        door_try(s, &bell);
        sam_settles();
        return;
    }
    sam_settles();
    door = door_of(s);
    if (!(B(0x7F00 + door) & 7))
        door_unlock(door);
}

static void hook_throw(void)
{
    person_t *s = ME, *h = PERSON(HOOK);
    uint8_t x = s->x, right = s->state & RIGHT, roof;

    if (!(THINGS & 64))
        return;
    if (s->z & 1) {
        if (x >= 222 || (x >= 25 && x < 103))
            return;
        roof = x >= 207 || (x >= 103 && x < 122) ? 13 : 7;
        if (roof < s->y)
            return;
    }
    if (BYTE(h, 19))
        return;
    h->delay = 20;
    h->busy = FLIES;
    h->z = 4;
    h->flags = RUNS;
    put(h, right | 121, right ? x + 1 : x, s->y + 1);
    THINGS &= ~64;
    reaches(SAM_REACHES);
}

static void guise_next(void)
{
    mark(ME);
    sound(SOUND_STEP);
    TIMER = 8;
    GUISE = GUISE + 1 & 7;
    show_guise();
}

static void stick_ask(void)
{
    uint8_t c, i;
    const uint8_t *keys = ORIG(25019);

    MESSAGE_WATCH = 96;
    message_urgent(96);
    message_urgent(97);
    do {
        show_pass(1);
        message_update();
    } while (message_waits());
    do {
        show_pass(1);
        c = letter_get() | 32;
    } while (c != 'k' && c != 'c' && c != 'n' && c != 'i');
    if (c == 'i')
        keys = ORIG(25029);
    STICK = NEXT_STICK = c == 'k' ? c : 0;
    for (i = 0; i != 10; ++i)
        ORIG(49968)[i] = keys[i];
}

/* --- what goes on by itself ------------------------------------------------*/

void sam_falls(void)
{
    uint8_t r;
    person_t *s = ME;

    sound(SOUND_STEP);
    TIMER = s->delay ? s->delay : 1;
    r = fall_step(s);
    if (r == 2) {
        camera();
        return;
    }
    s->next_y = 0;
    TIMER = 0;
    if (!r)
        return;
    flush();
    show_shake();
    stand_up(s);
    dark();
    r = (chance() & 7) + '2';
    MESSAGE_1 = r;
    money_add(-10 * (int16_t)(r - '0'));
    if (!BUCKS) {
        cut(35);
        return;
    }
    message_add(36);
    things_lose();
    light_all();
    show_wake();
}

static void carried(void)
{
    uint8_t n, s = 5, x;
    person_t *p, *me = ME;

    TIMER = 1;
    STRIDE = 0;
    for (n = GROUP_FIRST; n != SAM; ++n) {
        p = PERSON(n);
        x = p->state & 120;
        if (x != 24 && x != 40)
            continue;
        me->z = p->z;
        x = 1;
        if (p->state & 1) {
            x = 2;
            s = 2;
        }
        if (!(p->state & RIGHT))
            x = -x;
        mark(me);
        put(me, s | p->state & RIGHT, p->x + x, p->y - 1);
        camera();
        return;
    }
    /* nobody has him any more */
    if (me->y < 19) {
        step_off(me, 1);
        sam_falls();
        return;
    }
    STATUS = 0;
    TIMER = 8;
    mark(me);
    put(me, me->state & RIGHT, me->x, me->y + 1);
}

/* He looks at Lana, until the police come, or not. */
static void transfixed(void)
{
    uint8_t n, here = 0;
    person_t *p;

    TIMER = 8;
    if (!ME->where) {
        ME->where = 1;
        MESSAGE_WATCH = 73;
        message_urgent(73);
        return;
    }
    for (n = POLICE_1; n != GANGSTER; ++n) {
        p = PERSON(n);
        if (BYTE(p, 9) == WAIT >> 8) {
            ++here;
            continue;
        }
        if (p->y == 19 && p->x < 239 && p->x >= 224)
            p->command = WAIT;
    }
    message_update();
    if (message_waits())
        return;
    if (here)
        story_goes_on = 1;
    else {
        BUCKS = 0;
        cut(75);
    }
}

/* Returns 1 when he has finished. */
static uint8_t status_do(void)
{
    uint8_t s = STATUS;

    if (--TIMER)
        return 0;
    if (s & SAM_FALLS)
        sam_falls();
    else if (s & SAM_KNOCKS)
        knock();
    else if (s & SAM_REACHES) {
        STATUS = 0;
        sam_settles();
    } else if (s & SAM_PHONES)
        phone_does();
    else if (s & SAM_ROLLS)
        roll_step();
    else if (s & SAM_LANA)
        transfixed();
    else
        carried();
    if (!STATUS)
        return 1;
    if (TIMER)
        return 0;
    STATUS = 0;
    return 1;
}

/* --- keys ------------------------------------------------------------------*/

static void moves(uint8_t moved)
{
    if (STATUS & SAM_FALLS)
        sam_falls();
    else if (moved)
        acts(KEY & 8 ? 8 : 4);
}

static void key_do(uint8_t k)
{
    person_t *s = ME;

    KEY = k;
    switch (W(60671 + k)) {
    case K_UP:
        moves(move_up(s));
        break;
    case K_DOWN:
        moves(move_down(s));
        break;
    case K_RIGHT:
        moves(move_right(s));
        break;
    case K_LEFT:
        moves(move_left(s));
        break;
    case K_KNOCK:
        reaches(SAM_KNOCKS);
        break;
    case K_FUSE:
        fuse_blow();
        break;
    case K_LIGHT:
        light();
        break;
    case K_BLIND:
        blind();
        break;
    case K_GET:
        gesture(SAM_REACHES, s->state & RIGHT | 6);
        things_find();
        sam_acts();
        break;
    case K_PHONE:
        phone_take();
        break;
    case K_HOOK:
        hook_throw();
        break;
    case K_GUISE:
        guise_next();
        break;
    case K_ROLL:
        roll(ROLL);
        break;
    case K_SAULT:
        roll(SAULT);
        break;
    case K_STICK:
        stick_ask();
        break;
    case K_SPEED:
        MESSAGE_SPEED ^= 3;
        sam_acts();
    }
}

/* The keys of the demo: he goes from place to place. */
static uint8_t demo_key(void)
{
    person_t *s = ME;
    const uint8_t *to;
    uint8_t way;

    MESSAGE_WATCH = 38;
    if (!message_waits())
        message_add(38);
    KEYS = 248;
    for (;;) {
        if (!s->to_y) {
            way = chance() & 14;
            to = ORIG(31110 + way);
            s->to_x = to[0];
            s->to_y = to[1];
            s->to_place = place_at(s->to_x, s->to_y, 1);
        }
        way = sam_way();
        if (way)
            return B(31103 + way);
        s->to_y = 0;
    }
}

static uint8_t key_find(void)
{
    uint8_t c = letter_get();

    if (!c) {
        if (!STICK)
            return 0;
        c = stick_get();
        if (!c)
            return 0;
        c = c & 1 ? 'P' : c & 2 ? 'O' : c & 4 ? 'A' : c & 8 ? 'Q' : 'k';
    }
    return B(49920 + c);
}

/* --- a pass --------------------------------------------------------------- */

static uint8_t outcome(void)
{
    flush();
    return cut_message ? PASS_SCENE : PASS_ON;
}

uint8_t rules_pass(uint8_t late)
{
    uint8_t k;

    if (!late) {
        tasks();
        if (cut_message)
            return PASS_SCENE;
        icons_set();
        if (MODE) {
            bullets_move();
            if (cut_message)
                return PASS_SCENE;
            if (!(STATUS & (SAM_CARRIED | SAM_FALLS))) {
                events();
                if (story_goes_on) {
                    rules_next();
                    return PASS_SCENE;
                }
                if (!(ME->state & 29))
                    things_find();
            }
        }
        people_move();
        if (cut_message)
            return PASS_SCENE;
        if (STATUS) {
            k = status_do();
            if (story_goes_on)
                rules_next();
            if (cut_message)
                return PASS_SCENE;
            if (!k)
                return outcome();
            late = 1;
        }
    }
    if (late) {
        TIMER = 5;
        STRIDE = 0;
    }
    if (STRIDE) {
        if (!--STRIDE)
            sam_settles();
        return outcome();
    }
    if (--TIMER)
        return outcome();
    TIMER = 2;
    if (MODE)
        k = key_find();
    else {
        if (letter_get())
            return PASS_START;
        k = demo_key();
    }
    if (k)
        key_do(k);
    return outcome();
}
