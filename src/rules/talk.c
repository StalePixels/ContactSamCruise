/* The line of messages. A message has letters, and numbers of other messages.
 * It shows a part of 32 letters at a time. */
#include <stdint.h>
#include "rules/play.h"

#define SAVED  ORIG(32512)      /* where the line stood at the last space */
#define QUEUED(n) B(QUEUE + ((n) & 7))
#define NEW_LINE  96
#define SOMEBODY  97            /* one of eight people, at random */
#define DOING     98            /* one of eight verbs */

uint8_t message_waits(void)
{
    uint8_t n;

    for (n = 0; n != 8; ++n)
        if (B(QUEUE + n) == MESSAGE_WATCH)
            return 1;
    return 0;
}

static uint8_t one_of_eight(uint8_t what)
{
    uint8_t *last = ORIG(28613 - SOMEBODY + what), n;

    do
        n = (*last & 248) + (chance() & 7);
    while (n == *last);
    *last = n;
    return n;
}

static void enter(uint8_t n)
{
    SUBMESSAGE += 2;
    W(0x7F80 | SUBMESSAGE) = B(27648 + n) | (uint16_t)B(27904 + n) << 8;
}

/* The next part of the message, or the next message, to the line. */
void message_next(void)
{
    uint8_t *line = MESSAGE_LINE, at = 0, i, c;
    uint16_t *from;

    for (i = 0; i != 32; ++i)
        line[i] = ' ';
    if (!SUBMESSAGE) {
        i = QUEUE_AT++;
        QUEUED(i) = 0;
        c = QUEUED(i + 1);
        if (c)
            enter(c);
    }
    while (SUBMESSAGE) {
        from = ORIG_WORD(0x7F80 | SUBMESSAGE);
        c = *orig_at((*from)++);
        if (!c)
            SUBMESSAGE -= 2;
        else if (c < 32 || c >= 100)
            enter(c);
        else if (c == NEW_LINE)
            break;
        else if (c > NEW_LINE)
            enter(one_of_eight(c));
        else {
            if (c == ' ')
                for (i = 0; i != 16; ++i)
                    SAVED[i] = (&SUBMESSAGE)[i];
            line[at++] = c;
            if (at == 33) {             /* back to the last space */
                for (i = 0; i != 16; ++i)
                    (&SUBMESSAGE)[i] = SAVED[i];
                line[32] = 0;
                for (i = 32; line[i - 1] != ' ' && c != ' '; )
                    line[--i] = ' ';
                break;
            }
        }
    }
    show_message();
}

/* In parts of 0.64 seconds. An urgent message does not wait. */
static uint8_t display_time(void)
{
    uint8_t n, i;

    if (URGENT) {
        /* Fault: the search does not go round at the end of the queue. */
        n = (QUEUE_AT + 1) & 7;
        for (i = 7; i; --i, ++n)
            if (B(QUEUE + n) == URGENT)
                return 1;
        URGENT = 0;
    }
    return MESSAGE_SPEED;
}

void message_update(void)
{
    uint16_t t, wait;

    if (QUEUED(QUEUE_AT)) {
        wait = (uint16_t)display_time() << 5;
        t = frames_now();
        if ((uint16_t)(t - MESSAGE_TIME) < wait)
            return;
    } else {
        t = frames_now();
        if (!QUEUED(QUEUE_AT + 1))
            return;
    }
    MESSAGE_TIME = t;
    message_next();
}

void talk_add(uint8_t n)
{
    uint8_t i, k, c, was;

    i = QUEUE_AT + 7;
    if (QUEUED(i))                      /* it is full: the second one goes */
        for (k = 7, c = 0; k; --k, --i) {
            was = QUEUED(i);
            QUEUED(i) = c;
            c = was;
        }
    i = QUEUE_AT;
    do
        ++i;
    while (QUEUED(i));
    QUEUED(i) = n;
    message_update();
}

void message_urgent(uint8_t n)
{
    URGENT = n;
    message_add(n);
}

#ifdef HOST
void message_add(uint8_t n) FASTCALL
{
    talk_add(n);
}

void money_add(int16_t n) FASTCALL
{
#else
void talk_money(void)
{
    int16_t n = money_wanted();

#endif
    BUCKS += n;
    if (BUCKS >= 0xFF00)
        BUCKS = 0;
    show_number(NUMBER_BUCKS);
}
