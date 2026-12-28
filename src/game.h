/* What the program is made of: the memory plan, the clock, the sound and the
 * view. rules/rules.h has the rules. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "spooge.h"
#include "rules/rules.h"

/* --- Memory: 8K pages. SPO/OGE's own are in spooge.h ----------------------
 *
 * 10          the map of the panel's tiles, at the start of the page
 * 11          the tiles
 * 18 to 23    Layer 2
 * 32, 33      the bank `view`
 * 34, 35      the bank `load`
 * 44, 45      the bank `folk`
 * 46, 47      the bank `sam`
 * 48 to 53    the original, 0x4000 to 0xFFFF
 * 54 to 60    the tape, and then the masks of the cast in 54 to 61, during the start
 * 61, 62      for each cell of the town, a number of its front (PAGE_MAP)
 * 63          the fronts, 32 bytes each: which pixels show somebody indoors
 * 64, 65      the tiles of windows, 64 bytes each
 * 66          the colours of rooms, then the patterns of the panel's tiles at the start
 * 67, 68      a buffer of 768 bytes for each person: his patterns, cut by the front
 * 69          the copper's list
 * 70 to 79    each door in the state that is not in the town now, 64 x 80 pixels
 * 80          the same for the rope, 128 x 48
 * 81 to 95    the cast, 768 bytes a picture, 10 in a page after 256 empty bytes
 * 96 to 175   the town, one byte a pixel: 8 parts of 256 x 320, 10 pages each,
 *             with the rows as Layer 2 has them
 */
#define PAGE_TILEMAP 10
#define PAGE_TILES  11
#define PAGE_L2     SPO_PAGE_L2
#define BANK_VIEW   16
#define BANK_LOAD   17
#define BANK_FOLK   22
#define BANK_SAM    23
#define PAGE_ORIG   48
#define PAGE_6000   49
#define PAGE_A000   51
#define PAGE_TAPE   54
#define PAGE_MAP    61
#define PAGE_FRONTS 63
#define PAGE_PANES  64
#define PAGE_ROOMS  66
#define PAGE_CUT    67
#define PAGE_LIST   69
#define PAGE_DOORS  70
#define PAGE_ROPE   80
#define PAGE_CAST   81
#define PAGE_TOWN   96

/* The data of the game's own in the NEX, in this order (tools/scene.py). */
#define SIZE_TOWN   655360UL
#define SIZE_DOOR   5120U
#define SIZE_ROPE   6144U
#define SIZE_PANES  16384U
#define SIZE_ROOMS  1024U
#define SIZE_CAST   61440U
#define SIZE_PANEL  2304U
#define SIZE_OWN    (SIZE_TOWN + 10UL * SIZE_DOOR + SIZE_ROPE + SIZE_PANES + SIZE_ROOMS + SIZE_CAST + SIZE_PANEL)

#define AREA_ROWS   160         /* the town in the view; the panel is below it */

/* The pictures of the cast, in the order of tools/scene.py, then those that the
 * program makes by turning others. */
#define PICTURES_DRAWN  128
#define PICTURE_POLICE  64
#define PICTURE_GANG    73
#define PICTURE_WALKS   82      /* 48, 56, 72, 80 to 112: five each */
#define PICTURE_SMALL   122     /* 62, 70, 117, 118, 121, 54 */
#define PICTURE_LIES    128     /* 16, 32, 48, 56, 72, 80 to 112 */
#define PICTURE_SAM     138     /* he lies; 15, 9 and 31 of a roll */
#define NO_PICTURE      255
#define CAST_FIRST      256     /* the first picture in a page */

/* --- The clock: main.c ----------------------------------------------------
 *
 * A pass of the rules takes the time that it took the original. The unit is
 * 1/256 of a frame of the 48K Spectrum, 69888 T-states. */
#define FRAME_T 69888UL

extern uint16_t frame_time;     /* units in a video frame: 256 at 50 Hz */

/* --- Sound: sound.c ------------------------------------------------------ */

extern uint32_t sound_time;     /* T-states that the sounds since the last pass take */
void sound_start(void);         /* and the copper; it sets frame_time */
void sound_frame(void);
void sound_stop(void);
void sound_low(uint8_t half, uint8_t count);    /* a tone: for the shake and the way back */

/* --- Keys: keys.c -------------------------------------------------------- */

void keys_scan(void);
void keys_forget(void);

/* --- What goes to the hardware in the interrupt: send.c ------------------- */

#define PEOPLE      16
#define SPRITES     98          /* 6 for each person, then the bullets */
#define UPLOADS     12

extern uint8_t sprites[SPRITES * 5];
extern uint8_t uploads, upload_slot[UPLOADS], upload_page[UPLOADS], upload_wide[UPLOADS];
extern uint16_t upload_from[UPLOADS];
extern uint16_t scroll_x, scroll_y;             /* the first pixel of the view, in the town */
extern uint16_t column_x, row_y;                /* what comes into it */
extern uint8_t column_count, row_count;
extern volatile uint8_t ready;                  /* 1: a picture waits for the interrupt */
void send_frame(void);
void block_out(uint8_t rows, uint8_t columns, uint16_t at);

/* --- The view: the banks `view` and `load` --------------------------------- */

extern uint8_t arg[4];          /* of the far calls below */

void *load_unpack(void);        /* the tape to PAGE_ORIG */
void *load_all(void);           /* the town, the cast and the panel */

void *load_guise(void);         /* arg[0]: Sam's pictures that are turned. MMU0 as for the rules */

void *view_start(void);
void *view_town(void);          /* all of it at the place of the view */
void *view_pass(void);
void *view_frame(uint8_t part); /* 0 to 15: how far the pass is */
void *view_scroll(void);        /* arg[0] way, arg[1] pixels */
void *view_window(void);        /* arg[0] page, arg[1] column */
void *view_door(uint8_t door);
void *view_rope(void);
void *view_clip(void);          /* arg: x1, x2, y1, y2. x1 > x2: dark */
void *view_message(void);
void *view_number(uint8_t which);
void *view_guise(void);

#endif
