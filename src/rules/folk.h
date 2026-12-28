/* Inside the bank `folk`. */
#ifndef FOLK_H
#define FOLK_H

#include "rules/rules.h"
#include "rules/routines.h"

/* What a routine of a turn returns: the turn is over, or the next thing of the
 * same person comes at once. */
#define DONE  0
#define AGAIN 1

/* way.c */
extern uint8_t aim_x;           /* of next_move(): the column that he goes to */
uint8_t next_move(person_t *p);

/* people.c */
uint8_t command_end(person_t *p);
uint8_t list_restart(person_t *p);
uint8_t list_byte(person_t *p);
uint8_t go(person_t *p, uint8_t way);       /* 1 to 4 of next_move() */
uint8_t at_door(person_t *p, uint8_t way);  /* 5 or 6 */
uint8_t strides(person_t *p);               /* 1: he was in a stride, and ends it */
uint8_t arm_down(person_t *p);
uint8_t pace_step(person_t *p);

/* law.c: the police and the gangsters */
uint8_t police_turn(person_t *p);
uint8_t gangster_near(person_t *p);
uint8_t gangster_chase(person_t *p);
uint8_t gangster_watch(person_t *p);
void sam_take(person_t *p);
void sam_free(person_t *p);

/* air.c: banknotes, the hook and the sniper */
uint8_t note_turn(person_t *p, uint8_t always);
uint8_t snipe(person_t *p);
uint8_t snipe_step(person_t *p);
uint8_t hook_fly(person_t *p);

#endif
