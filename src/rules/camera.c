/* The view follows Sam. */
#include <stdint.h>
#include "rules/play.h"

#define KEEP ORIG(32608)

/* The view moves by a block, and the next one of five takes the place of a
 * person of the groups. */
static void group_turn(uint8_t x, uint8_t to_right)
{
    uint8_t *g, i;

    while (x >= 56)
        x -= 56;
    g = ORIG((uint16_t)(215 + (x >> 3)) << 8);
    if (to_right) {
        for (i = 0; i != 25; ++i)
            KEEP[i] = g[i];
        for (i = 0; i != 100; ++i)
            g[i] = g[i + 25];
        for (i = 0; i != 25; ++i)
            g[100 + i] = KEEP[i];
    } else {
        for (i = 0; i != 25; ++i)
            KEEP[i] = g[100 + i];
        for (i = 124; i != 24; --i)
            g[i] = g[i - 25];
        for (i = 0; i != 25; ++i)
            g[i] = KEEP[i];
    }
}

/* One block, with or without the picture of it. */
void view_step(uint8_t way, uint8_t shown)
{
    if (way == SCROLL_LEFT)
        group_turn(VIEW_X - 8, 0);
    else if (way == SCROLL_RIGHT)
        group_turn(VIEW_X, 1);
    if (shown)
        show_scroll(way);
    switch (way) {
    case SCROLL_LEFT:
        VIEW_X -= 8;
        break;
    case SCROLL_RIGHT:
        VIEW_X += 8;
        break;
    case SCROLL_UP:
        VIEW_Y -= 6;
        break;
    default:
        VIEW_Y += 6;
    }
}

/* Keeps Sam in the view. */
void camera(void)
{
    const person_t *s = PERSON(SAM);
    uint8_t t = VIEW_X - s->x;

    if (!t || t >= 247) {
        if (VIEW_X) {
            flush();
            view_step(SCROLL_LEFT, 1);
        }
    } else if (t < 235 && VIEW_X != 224) {
        flush();
        view_step(SCROLL_RIGHT, 1);
    }
    t = VIEW_Y - 3 - s->y;
    if (t >= 252) {
        if (VIEW_Y != 2) {
            flush();
            view_step(SCROLL_UP, 1);
        }
    } else if (t < 240 && VIEW_Y != 20) {
        flush();
        view_step(SCROLL_DOWN, 1);
    }
}
