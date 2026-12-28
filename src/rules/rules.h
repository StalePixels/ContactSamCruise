/* The rules of the game. They change the state and never draw. What must be
 * seen or heard, they ask for with the functions at the end of this file.
 * Nothing here is hardware, so the rules compile for the computer too.
 *
 * docs/map.md has the rules in words. The state is in the original's memory, at
 * the original's addresses: its event table names them.
 */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* --- the original's memory ------------------------------------------------
 *
 * The rules run with 0x6000 to 0x7FFF in MMU0 and 0xA000 to 0xFFFF in MMU1 to
 * MMU3. ORIG is for an address that is known. orig_at is for one from the data,
 * and knows that 0x5B00 to 0x60FF is a copy at 0xE700. ORIG uses its argument
 * twice, so that must have no side effects. */
#ifdef HOST
extern uint8_t orig_memory[65536];
#define ORIG(a) (orig_memory + (uint16_t)(a))
#define PACKED __attribute__((packed))
#define FASTCALL
#define LOW(p) ((uint8_t)(uintptr_t)(p))        /* orig_memory starts at a page */
#else
#define ORIG(a) ((uint8_t *)((uint16_t)(a) - ((uint16_t)(a) >= 0xA000 ? 0x8000 : 0x6000)))
#define PACKED
#define FASTCALL __z88dk_fastcall
#define LOW(p) ((uint8_t)(uint16_t)(p))
#endif
#define ORIG_LOW  0x5B00
#define ORIG_KEPT 0xE700
#define ORIG_LOW_SIZE 0x0600

uint8_t *orig_at(uint16_t a) FASTCALL;

#define B(a) (*ORIG(a))
#define ORIG_WORD(a) ((uint16_t *)ORIG(a))
#define W(a) (*ORIG_WORD(a))

/* --- everybody ------------------------------------------------------------
 *
 * A person's number is the page of his bytes. 215 to 221 have five people each,
 * 25 bytes apart, and the view decides which one is at the start of the page. */
enum {
    GROUP_FIRST = 215, GROUP_END = 222,
    POLICE_1 = 222, POLICE_2, GANGSTER, PERSON_225, PERSON_226, SNIPER,
    NOTE_1 = 228, NOTE_2, SAM = 230, PEOPLE_END
};
#define HOOK NOTE_2             /* the hook in the air has the bytes of a banknote */

typedef struct PACKED {
    uint8_t state;              /* the picture. Bit 7: faces right */
    uint8_t x, y;
    uint8_t flags;              /* bit 7: runs. Bit 6 changes at each turn */
    uint8_t z;                  /* 1 indoors, 2 before a wall, 4 in the street, 8 nowhere */
    uint8_t next_state, next_x, next_y;     /* after a stride. next_y 0: not in one */
    uint16_t command;           /* Sam: the timer, then the timer of a stride */
    uint8_t to_x, to_y;         /* or: where a walk up and down starts, and the door to listen to */
    uint8_t to_place;           /* or: added to `where` after each walk */
    uint8_t where;              /* of next_move(): 0 street, 1 in the same house, 2 in another.
                                   Or: walks left. Of a fall: 1 it knocks him out */
    uint16_t sub;               /* what goes before the command, such as a walk to `aim` */
    uint8_t aim, count;
    uint16_t busy;              /* what goes before all else, such as a fall */
    uint8_t delay, home;
    uint8_t list_at;            /* the next byte of his command list */
    uint16_t list;
    uint8_t unused[4];          /* from here on only for 222 to 230 */
    uint8_t guise, seen_x, seen_y;          /* police: a disguise that he looks at */
} person_t;

/* The original's address of a place in its tables from 0x6000 to 0x7FFF. */
#ifdef HOST
#define PHONE_AT(p) ((uint16_t)((p) - orig_memory))
#else
#define PHONE_AT(p) ((uint16_t)(p) + 0x6000)
#endif

#define PERSON(n)   ((person_t *)ORIG((uint16_t)(n) << 8))
#ifdef HOST
#define NUMBER(p)   ((uint8_t)(((uint8_t *)(p) - orig_memory) >> 8))
#else
#define NUMBER(p)   ((uint8_t)((uint16_t)(p) >> 8) + 128)
#endif
#define BYTE(p, n)  (((uint8_t *)(p))[n])
#define IS_SAM(p)   (NUMBER(p) == SAM)

#define RIGHT       0x80        /* in state */
#define RUNS        0x80        /* in flags */

/* --- the state ------------------------------------------------------------*/

#define REFRESH        ORIG(32528)      /* 20 rows of 32 bits: cells that changed */
#define MESSAGE_LINE   ORIG(32608)      /* 32 letters */
#define SUBMESSAGE     B(32641)
#define DIALLED        ORIG(32658)
#define PHONE_ENTRY    W(32663)
#define RING_TIME      B(32665)
#define PHONE_CALLED   B(32666)
#define PHONE_FLAGS    B(32667)
#define SCORE          W(32668)
#define BUCKS          W(32670)
#define MESSAGE_TIME   W(32672)
#define FUSE_DELAYS    32674            /* six */
#define ICONS          B(32680)
#define TASK_TIMER     B(32681)
#define KNOCKS         32682            /* ten, one for each door */
#define FUSE_ANY       B(32692)
#define FUSES_BLOWN    B(32694)
#define QUEUE_AT       B(32695)
#define QUEUE          32696            /* eight messages */
#define BULLETS        32704            /* two, 4 bytes each: view x, x, y, flags */
#define GUISE          B(32713)
#define MESSAGE_1      B(32720)         /* a digit or a name inside a message */
#define MESSAGE_WATCH  B(32722)
#define PHONE_HELD     B(32723)
#define SCORE_TIME     W(32724)
#define POLICE_TO_X    B(32731)
#define POLICE_TO_Y    B(32732)
#define POLICE_TO      B(32733)
#define BULLET_TIMER   B(32743)
#define GUISES_KNOWN   B(32744)
#define THINGS         B(32745)         /* bit 7 the budgie, 6 the hook */
#define KEYS           B(32746)         /* bits 3 to 7 */
#define POLICE_FLAGS   B(32747)         /* bit 0 they want Sam, 7 he is in jail */
#define HISCORE        W(32748)
#define MODE           B(32750)         /* 0 the demo, 1 to 4 the parts of the story */
#define AID_KITS       B(32751)
#define DOORS          32752            /* ten. Bits 0 to 2: how long it stays open */
#define STICK          B(32762)
#define MOVED          B(32763)
#define STATUS         B(32764)
#define KEY            B(32765)
#define VIEW_X         B(32766)
#define VIEW_Y         B(32767)

#define NEXT_HISCORE   W(65516)         /* what a new game takes over */
#define NEXT_MODE      B(65518)
#define NEXT_STICK     B(65530)
#define EVENT_ACTION   W(29964)         /* what the event table asks for */
#define POLICE_NEAR    B(29540)         /* a bit pattern that keeps them near the office */
#define MESSAGE_SPEED  B(28612)
#define URGENT         B(30153)
#define ROPE           B(47386)         /* 11: no rope */

/* STATUS of Sam */
#define SAM_CARRIED    0x01
#define SAM_LANA       0x02
#define SAM_ROLLS      0x08
#define SAM_PHONES     0x10
#define SAM_REACHES    0x20
#define SAM_KNOCKS     0x40
#define SAM_FALLS      0x80

/* --- main memory: town.c --------------------------------------------------*/

extern uint8_t spot_dirs, spot_more;    /* of spot() */
extern uint8_t stair_up, stair_down;    /* of place_of() */
extern uint8_t icons, thing_near, phone_rings;  /* for the panel */
extern uint8_t cut_message, cut_window, cut_x, cut_y;   /* a scene that must start: 0 none */
extern uint16_t cells[4];               /* drawn again in this pass, by kind */

uint8_t pavement(uint8_t x) FASTCALL;
uint8_t on_street(uint8_t x, uint8_t y);
uint8_t cell_kind(uint8_t x, uint8_t y);        /* 0 people in front, 1 a wall, 2 a window, 3 bars */

void mark(person_t *p) FASTCALL;
void put(person_t *p, uint8_t state, uint8_t x, uint8_t y);
void flush(void);                               /* the original draws the marked cells */

uint8_t spot(person_t *p) FASTCALL;
uint8_t place_at(uint8_t x, uint8_t y, uint8_t z);
void aim_at_sam(person_t *p) FASTCALL;
uint8_t sam_place(uint8_t *x, uint8_t *y);      /* returns his z */

uint8_t move_left(person_t *p) FASTCALL;
uint8_t move_right(person_t *p) FASTCALL;
uint8_t move_up(person_t *p) FASTCALL;
uint8_t move_down(person_t *p) FASTCALL;
void settle(person_t *p) FASTCALL;              /* the end of a stride */
void stand_up(person_t *p) FASTCALL;

uint8_t step_off(person_t *p, uint8_t from);
uint8_t fall_step(person_t *p) FASTCALL;        /* 0 landed, 1 landed and out, 2 falls */
void knock_over(person_t *p) FASTCALL;
void rope_toggle(void);

uint8_t door_of(person_t *p) FASTCALL;          /* 240 to 249; its flags are at 0x7F00 */
void door_unlock(uint8_t door) FASTCALL;
uint8_t door_try(person_t *p, uint8_t *knock);  /* 0 open, 1 locked, 2 locked and he has no keys */
void door_toggle(uint8_t door) FASTCALL;

extern uint16_t window_at;                      /* of the fixture that was found */
extern uint8_t fixture;
uint8_t fixture_find(uint8_t x, uint8_t y, uint8_t what);
uint8_t front_of(person_t *p) FASTCALL;
uint8_t light_switch(person_t *p) FASTCALL;
uint8_t blind_or_switch(person_t *p) FASTCALL;  /* the bit of what is there */
void window_toggle(uint16_t window, uint8_t bits);
void lights_toggle(uint16_t window) FASTCALL;   /* a switch for more windows */
void window_mark(uint16_t window) FASTCALL;
void fuse_mark(uint8_t fuse) FASTCALL;

#ifdef HOST
#define folk_turns people_move
#define folk_sam_way sam_way
#endif

/* --- the bank `folk`: people.c, law.c ------------------------------------ */

void people_move(void);         /* from any bank */
void folk_turns(void);
uint8_t sam_way(void);          /* the next move of Sam in the demo */
uint8_t folk_sam_way(void);

/* --- the bank `sam`: talk.c, phone.c, sam.c, story.c --------------------- */

#define PASS_ON     0
#define PASS_SCENE  1           /* cut_message has a scene */
#define PASS_START  2           /* a key in the demo */
uint8_t rules_pass(uint8_t late);       /* 1: from Sam's turn on, as after a scene */
void rules_new(void);                   /* NEXT_MODE has the mode. Then a scene starts */
void rules_next(void);                  /* the next part of the story */
uint8_t rules_scene(void);              /* plays it. Returns 0 when the game is over */
void message_add(uint8_t n) FASTCALL;
void money_add(int16_t n) FASTCALL;
void talk_add(uint8_t n);
#ifndef HOST
void talk_money(void);
int16_t money_wanted(void);
#endif

/* --- what the program gives and shows --------------------------------------*/

uint8_t chance(void);           /* a random number */
uint16_t frames_now(void);      /* of 50 Hz */
uint8_t key_get(void);          /* the last key, a letter or a digit, or 0 */
uint8_t stick_get(void);        /* Kempston */
void show_pass(uint8_t frames); /* a pass inside a scene or a question */

enum { SCROLL_LEFT, SCROLL_RIGHT, SCROLL_UP, SCROLL_DOWN };     /* where the view goes */
void show_scroll(uint8_t way) FASTCALL;         /* VIEW_X and VIEW_Y change after it */
void show_window(uint8_t page, uint8_t column);
void show_door(uint8_t door) FASTCALL;          /* 240 to 249 */
void show_rope(void);
void show_message(void);
enum { NUMBER_SCORE, NUMBER_BUCKS, NUMBER_HISCORE };
void show_number(uint8_t which) FASTCALL;
void show_guise(void);
void show_black(void);                          /* the town goes dark */
void show_scene(uint8_t column, uint8_t row);   /* a window of 8 x 6 cells in the dark */
void show_town(void);
void show_shake(void);
void show_wake(void);                           /* and comes back from below */

enum { SOUND_STEP, SOUND_SNIPER, SOUND_HIT, SOUND_NOTE, SOUND_BONUS };
void sound(uint8_t which) FASTCALL;

#endif
