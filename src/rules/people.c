/* The turns of the people, and what their command lists ask for. */
#include <stdint.h>
#include "rules/folk.h"

uint8_t command_end(person_t *p)
{
    BYTE(p, 9) = 0;
    return AGAIN;
}

static uint8_t sub_end(person_t *p)
{
    BYTE(p, 15) = 0;
    return AGAIN;
}

static uint8_t busy_end(person_t *p)
{
    BYTE(p, 19) = 0;
    return AGAIN;
}

uint8_t list_restart(person_t *p)
{
    p->list_at = 0;
    return command_end(p);
}

uint8_t list_byte(person_t *p)
{
    uint16_t at = p->list + p->list_at++;

    return *ORIG(at);
}

static void command_next(person_t *p)
{
    uint8_t low = list_byte(p);

    p->command = low | (uint16_t)list_byte(p) << 8;
}

uint8_t strides(person_t *p)
{
    if (!(p->state & 1))
        return 0;
    settle(p);
    return 1;
}

static uint8_t arm_up(person_t *p)
{
    mark(p);
    put(p, p->state & 248 | 4, p->x, p->y);
    return DONE;
}

uint8_t arm_down(person_t *p)
{
    mark(p);
    put(p, p->state & 248, p->x, p->y);
    return DONE;
}

/* --- lights: people save electricity -------------------------------------- */

#define LIGHT_CHANCE 110        /* of 256 */

static void light_perhaps(void)
{
    if (chance() < LIGHT_CHANCE)
        window_toggle(window_at, 32);
}

/* A person who comes puts on a light for more windows, and may put off one. */
static void light_coming(person_t *p)
{
    uint8_t off;

    if (!light_switch(p))
        return;
    off = *ORIG(window_at) & 32;
    if (fixture & 32) {
        if (off)
            lights_toggle(window_at);
    } else if (!off)
        light_perhaps();
}

/* One who crosses a room does the opposite. */
static void light_crossing(person_t *p)
{
    uint8_t off;

    if (!light_switch(p))
        return;
    off = *ORIG(window_at) & 32;
    if (fixture & 32) {
        if (!off)
            lights_toggle(window_at);
    } else if (off)
        light_perhaps();
}

static void light_leaving(person_t *p)
{
    if (light_switch(p) && !(*ORIG(window_at) & 32)) {
        if (fixture & 32)
            lights_toggle(window_at);
        else
            light_perhaps();
    }
}

/* --- to a place ----------------------------------------------------------- */

uint8_t go(person_t *p, uint8_t way)
{
    switch (way) {
    case 1:
        move_right(p);
        break;
    case 2:
        move_left(p);
        break;
    case 3:
        move_up(p);
        break;
    default:
        move_down(p);
    }
    return DONE;
}

uint8_t at_door(person_t *p, uint8_t way)
{
    uint8_t door;

    if (way == 5) {
        door = door_of(p);
        if (!(B(0x7F00 + door) & 7))
            door_unlock(door);
        return DONE;
    }
    p->sub = KNOCKS_1;
    return arm_up(p);
}

static void place_take(person_t *p)
{
    p->to_x = list_byte(p);
    p->to_y = list_byte(p);
    p->to_place = place_at(p->to_x, p->to_y, 1);
}

static uint8_t goes(person_t *p)
{
    uint8_t way;

    if (strides(p))
        return DONE;
    way = next_move(p);
    if (!way)
        return command_end(p);
    if (way >= 5)
        return at_door(p, way);
    if (!p->where) {
        p->sub = TO_STREET;
        p->aim = aim_x;
    } else if (p->y < 31) {
        p->sub = TO_FLOOR;
        p->aim = 31;
        if (p->where == 1) {
            p->aim = p->to_y;
            if (p->y == p->to_y) {
                p->sub = TO_COLUMN;
                p->aim = p->to_x;
            }
        }
    } else if (p->z & 1) {
        if (p->where == 1)
            light_coming(p);
        else
            light_leaving(p);
    }
    return go(p, way);
}

/* With Sam on the shoulder. */
static uint8_t carries(person_t *p)
{
    uint8_t way;

    if (strides(p))
        return DONE;
    way = next_move(p);
    if (!way)
        return command_end(p);
    return way >= 5 ? at_door(p, way) : go(p, way);
}

static uint8_t to_column(person_t *p)
{
    uint8_t right;

    if (strides(p))
        return DONE;
    if (p->x == p->aim)
        return sub_end(p);
    right = p->x < p->aim;
    if (p->sub == TO_COLUMN)
        light_crossing(p);
    return go(p, right ? 1 : 2);
}

static uint8_t to_floor(person_t *p)
{
    uint8_t down;

    if (strides(p))
        return DONE;
    if (p->y == p->aim)
        return sub_end(p);
    down = p->y < p->aim;
    light_coming(p);
    return go(p, down ? 4 : 3);
}

/* --- up and down ---------------------------------------------------------- */

/* The next walk of a few steps, or the end: somebody knocks, or the time is
 * over. The list then goes on after what opens the door. */
static uint8_t pace(person_t *p, uint16_t sub)
{
    uint8_t *knock = ORIG(0x7F00 + p->to_y);

    if (*knock & 128) {
        *knock ^= 192;
        return command_end(p);
    }
    p->where += p->to_place;
    if (!p->where) {
        if (p->to_y > 168)
            p->list_at += 6;
        return command_end(p);
    }
    p->aim = (chance() | 249) + 1 + p->to_x;
    p->sub = sub;
    return AGAIN;
}

static uint8_t pace_start(person_t *p)
{
    p->where = (chance() & 31) + 32;
    p->to_x = p->x;
    p->command = PACES;
    return pace(p, TO_PACE);
}

/* One step of it. Now and then there is a light or a blind to see to. */
uint8_t pace_step(person_t *p)
{
    uint8_t what;

    if (!--p->count) {
        p->count = 4;
        what = blind_or_switch(p);
        if (what && !(what >= 64 && fixture & 32)) {
            window_toggle(window_at, what >= 64 ? 32 : what == 8 ? 1 : 64);
            p->count = (chance() & 127) + 32;
            return arm_up(p);
        }
    }
    if (p->x == p->aim)
        return sub_end(p);
    return go(p, p->x < p->aim ? 1 : 2);
}

static uint8_t to_pace(person_t *p)
{
    if (strides(p))
        return DONE;
    if (p->state & 4)
        return arm_down(p);
    return pace_step(p);
}

/* --- doors ---------------------------------------------------------------- */

static uint8_t door_open_for(person_t *p)
{
    return B(0x7F00 + door_of(p)) & 7;
}

static uint8_t knocks_1(person_t *p)
{
    static uint8_t knock;

    if (door_try(p, &knock) == 1) {
        p->aim = knock;
        p->count = 30;
        p->sub = KNOCKS_2;
    } else {
        p->aim = 20;
        p->sub = KNOCKS_3;
    }
    return arm_down(p);
}

/* He waits for somebody to open. */
static uint8_t knocks_2(person_t *p)
{
    if (door_open_for(p))
        return sub_end(p);
    if (--p->count)
        return DONE;
    p->count = 255;
    if (B(0x7F00 + p->aim) & 64)        /* somebody comes */
        return DONE;
    BYTE(p, 15) = 0;
    return list_restart(p);
}

/* It is open, or he is a policeman. The police knock 20 times, then break in. */
static uint8_t knocks_3(person_t *p)
{
    if (p->state & 4)
        return arm_down(p);
    if (door_open_for(p))
        return sub_end(p);
    if (--p->aim)
        return arm_up(p);
    door_unlock(door_of(p));
    return DONE;
}

static uint8_t open_door(person_t *p)
{
    at_door(p, 5);
    p->list_at -= 14;                   /* back to the walk up and down */
    return command_end(p);
}

/* --- Sam comes down ------------------------------------------------------- */

static uint8_t drop_sam(person_t *p)
{
    mark(p);
    put(p, p->state & 242, p->x, p->y);
    if ((p->state & 112) == 16)
        POLICE_FLAGS = 128;             /* the drop was in the cell */
    p->flags &= ~RUNS;
    return list_restart(p);
}

static uint8_t back_to(person_t *p, uint8_t x, uint8_t y, uint8_t z)
{
    p->x = x;
    p->y = y;
    p->z = z;
    p->state = 160;
    return list_restart(p);
}

/* --- cats ----------------------------------------------------------------- */

static uint8_t cat_runs(person_t *p)
{
    p->to_y = (chance() & 15) + p->to_x;
    p->command = CAT_RUNS;
    p->sub = TO_CAT;
    return AGAIN;
}

static uint8_t to_cat(person_t *p)
{
    uint8_t s = p->state, x = p->x;

    if (s & 1) {
        ++s;
        x += s & RIGHT ? 1 : -1;
    } else {
        if (x == p->to_y)
            return sub_end(p);
        if (x < p->to_y == !(s & RIGHT))
            s ^= RIGHT;
        else
            --s;
    }
    mark(p);
    put(p, s, x, p->y);
    return DONE;
}

/* --- after a blow on the head --------------------------------------------- */

/* A dizzy step. Bit 7 of `way`: to the left. */
static uint8_t staggers_step(person_t *p, uint8_t way)
{
    uint8_t s = p->state, x = p->x, left = way & 128;

    mark(p);
    if (!(s & RIGHT) == !!left) {       /* forwards */
        if (++s & 1) {
            put(p, s, x, p->y);
            return DONE;
        }
    } else {
        if (!(--s & 1)) {
            put(p, s, x, p->y);
            return DONE;
        }
        s += 4;
    }
    put(p, s & 251, left ? x - 1 : x + 1, p->y);
    return DONE;
}

static uint8_t recovers(person_t *p)
{
    /* Fault: this should bring him back to where he was, a step at a time. The
     * original tests the wrong way round, so he only goes on from here, and one
     * who is at his place walks away to the right. */
    if (p->home == p->x)
        return staggers_step(p, 64);
    mark(p);
    put(p, p->where, p->x, p->y);
    return busy_end(p);
}

static uint8_t staggers(person_t *p)
{
    uint8_t way;

    if (!--p->delay) {
        p->busy = RECOVERS;
        return recovers(p);
    }
    if (!(p->state & 1)) {
        spot(p);
        way = spot_dirs;
        if (!(way & 128) || !(way & 64))
            return staggers_step(p, way);
    }
    way = chance();
    return staggers_step(p, way << 7);
}

static uint8_t hit(person_t *p, uint8_t delay)
{
    p->delay = delay;
    p->where = p->state;
    p->home = p->x;
    knock_over(p);
    p->busy = LIES;
    return DONE;
}

static uint8_t lies(person_t *p)
{
    if (--p->delay & 127)
        return DONE;
    p->delay = p->delay & 128 ? 20 : 40;
    stand_up(p);
    p->busy = STAGGERS;
    return DONE;
}

/* --- turns ---------------------------------------------------------------- */

static uint8_t busy_do(person_t *p)
{
    switch (p->busy) {
    case HIT:
        return hit(p, 138);
    case HIT_HARD:
        return hit(p, 20);
    case LIES:
        return lies(p);
    case STAGGERS:
        return staggers(p);
    case RECOVERS:
        return recovers(p);
    case FALLS:
        return fall_step(p) == 2 ? DONE : busy_end(p);
    case FLIES:
        return hook_fly(p);
    }
    return DONE;
}

static uint8_t sub_do(person_t *p)
{
    switch (p->sub) {
    case TO_STREET:
    case TO_COLUMN:
        return to_column(p);
    case TO_FLOOR:
        return to_floor(p);
    case TO_PACE:
        return to_pace(p);
    case TO_WATCH:
        return gangster_watch(p);
    case TO_CAT:
        return to_cat(p);
    case TO_SNIPE:
        return snipe_step(p);
    case KNOCKS_1:
        return knocks_1(p);
    case KNOCKS_2:
        return knocks_2(p);
    case KNOCKS_3:
        return knocks_3(p);
    }
    return DONE;
}

static uint8_t command_do(person_t *p)
{
    switch (p->command) {
    case GO_TO:
        place_take(p);
        p->command = GOES;
        /* fall through */
    case GOES:
        return goes(p);
    case CARRY_TO:
        place_take(p);
        p->command = CARRIES;
        /* fall through */
    case CARRIES:
        return carries(p);
    case PACE_AT_DOOR:
        p->to_y = list_byte(p);
        p->to_place = list_byte(p);
        return pace_start(p);
    case PACE:
        p->to_y = 168;                  /* no door */
        p->to_place = 255;
        return pace_start(p);
    case PACES:
        return pace(p, TO_PACE);
    case WATCH:
        p->to_y = list_byte(p);
        p->to_place = list_byte(p);
        p->where = 63;
        p->to_x = p->x;
        p->command = WATCHES;
        /* fall through */
    case WATCHES:
        return pace(p, TO_WATCH);
    case OPEN_DOOR:
        return open_door(p);
    case RESTART:
        return list_restart(p);
    case DROP_SAM:
        return drop_sam(p);
    case CHASE:
        return gangster_chase(p);
    case LIE_IN_WAIT:
        if (gangster_near(p))
            sam_take(p);
        return DONE;
    case BACK_TO_15:
        return back_to(p, 248, 25, 1);
    case BACK_TO_POLICE:
        return back_to(p, 147, 34, 4);
    case FREE_SAM:
        sam_free(p);
        return DONE;
    case CAT:
        p->flags = RUNS;
        p->to_x = p->x;
        /* fall through */
    case CAT_RUNS:
        return cat_runs(p);
    case NOTE:
        return note_turn(p, 0);
    case NOTE_ALWAYS:
        return note_turn(p, 1);
    case SNIPE:
        return snipe(p);
    case WAIT:
    case NOTE_RESTS:
        return DONE;
    }
    return police_turn(p);
}

/* Somebody in a house with a blown fuse stands still in the dark. */
static uint8_t in_the_dark(const person_t *p)
{
    uint8_t fuse, roof;

    if (!(p->z & 1))
        return 0;
    fuse = B(65472 + ((uint8_t)(p->x + 1) >> 3));
    if (!B(0x7F00 + fuse))
        return 0;
    roof = fuse < 164 ? 0 : fuse < 166 ? 16 : 10;
    return roof < p->y;
}

/* Three people have a turn in each pass. Who does not run moves in every
 * second turn. */
void folk_turns(void)
{
    uint8_t n;
    person_t *p;

    FUSE_ANY = 0;
    for (n = 0; n != 6; ++n)
        FUSE_ANY |= B(FUSE_DELAYS + n);
    for (n = 3; n; --n) {
        if (++MOVED == SAM)
            MOVED = GROUP_FIRST;
        p = PERSON(MOVED);
        if (FUSE_ANY && in_the_dark(p))
            continue;
        if (!(p->flags & RUNS)) {
            p->flags ^= 64;
            if (!(p->flags & 64))
                continue;
        }
        if (BYTE(p, 19) && !busy_do(p))
            continue;
        for (;;) {
            if (BYTE(p, 15)) {
                if (!sub_do(p))
                    break;
                continue;
            }
            if (!BYTE(p, 9)) {
                if (MOVED >= GROUP_END)
                    BYTE(p, 28) = 0;
                command_next(p);
            }
            if (!command_do(p))
                break;
        }
        if (cut_message)
            return;
    }
}
