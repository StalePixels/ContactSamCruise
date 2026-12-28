/* Inside the bank `sam`. */
#ifndef PLAY_H
#define PLAY_H

#include "rules/rules.h"
#include "rules/routines.h"

#define ME PERSON(SAM)
#define TIMER  BYTE(ME, 8)      /* passes to his next move */
#define STRIDE BYTE(ME, 9)      /* passes to the end of a stride or a gesture */

/* talk.c: the line of messages */
void message_urgent(uint8_t n);
void message_update(void);
void message_next(void);
uint8_t message_waits(void);    /* is MESSAGE_WATCH in the queue? */

/* phone.c */
uint8_t phone_here(void);       /* 0 none, 1 one, 2 it rings. phone_id is its number */
extern uint8_t phone_id;
void phone_take(void);
void phone_does(void);
void police_call(void);

/* camera.c */
void view_step(uint8_t way, uint8_t shown);
void camera(void);

/* story.c: events, things, bullets, scenes */
void events(void);
void things_find(void);
void things_lose(void);
void bullets_move(void);
void tasks(void);
void icons_set(void);
void cut(uint8_t message);      /* the end of a game, in the office */
void dark(void);
void light_all(void);
extern uint8_t story_goes_on;   /* the event table asks for the next part */

/* sam.c */
uint8_t letter_get(void);       /* a key from 0 to DEL, or 0 */
void sam_acts(void);            /* the sound and the time of a gesture */
void sam_settles(void);
void sam_falls(void);

#endif
