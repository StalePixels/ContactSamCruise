/* Inside the bank `view`. */
#ifndef VIEW_H
#define VIEW_H

#include <arch/zxn.h>
#include "game.h"

/* The view runs with the memory of the rules, and takes MMU0 and MMU1 as
 * windows. Each function that is called from outside puts them back. */
#define WIN0 ((uint8_t *)0x0000)
#define WIN1 ((uint8_t *)0x2000)
#define win0(page) ZXN_NEXTREGA(REG_MMU0, page)
#define win1(page) ZXN_NEXTREGA(REG_MMU1, page)
#define WIN2 ((uint8_t *)0x4000)       /* only for a moment: the original has its place */
#define win2(page) ZXN_NEXTREGA(REG_MMU2, page)
#define win2_end() ZXN_NEXTREGA(REG_MMU2, PAGE_A000 + 1)
#define win_end()  { ZXN_NEXTREGA(REG_MMU0, PAGE_6000); ZXN_NEXTREGA(REG_MMU1, PAGE_A000); }

/* The first cell of the view. VIEW_X and VIEW_Y are behind a window here. */
#define VIEW_COLUMN ((uint8_t)(scroll_x >> 3))
#define VIEW_ROW    ((uint8_t)(scroll_y >> 3))

/* PAGE_MAP: a front number for each cell, 256 a row, and then two bits for each
 * cell, 64 bytes a row: 0 nothing is in front of people indoors, 1 a wall, 2 and 3
 * the front with that number. */
#define KINDS 0x2A00

/* cast.c */
void cast_reset(void);
void cast_pass(void);
void cast_frame(uint8_t part);
extern uint8_t map_age;         /* changes when a front does */

/* panel.c */
void panel_start(void);
void panel_frame(void);

#endif
