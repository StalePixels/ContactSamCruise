/* The numbers that the original's command lists have for their commands, and
 * the program puts in `command`, `sub` and `busy`. They are addresses of the
 * original, which nothing runs. */
#ifndef ROUTINES_H
#define ROUTINES_H

/* commands of a list */
#define GO_TO          62976
#define CARRY_TO       62981
#define PACE_AT_DOOR   63304    /* a door, and 0 for ever or 255 for a while */
#define PACE           63520
#define OPEN_DOOR      63423
#define RESTART        63198
#define DROP_SAM       63281
#define WATCH          31338    /* a door, and 0 */
#define CHASE          25385
#define FREE_SAM       31594
#define PATROL         29354
#define CAT            63530
#define NOTE_ALWAYS    25434
#define NOTE           25420
#define SNIPE          25307
#define WAIT           59147
#define BACK_TO_POLICE 24932
#define LIE_IN_WAIT    25081
#define BACK_TO_15     24925

/* what they become after their start */
#define GOES           63000
#define CARRIES        62986
#define PACES          63328
#define WATCHES        31356
#define CAT_RUNS       63556
#define NOTE_RESTS     25433
#define PATROLS        29361
#define LOOKS          29374    /* they want Sam */
#define HUNTS          29429

/* sub */
#define TO_STREET      62971    /* across the street, a floor, the stairs */
#define TO_COLUMN      62926
#define TO_FLOOR       62892
#define TO_PACE        63209
#define TO_WATCH       31319
#define TO_CAT         63558
#define TO_SNIPE       25118
#define KNOCKS_1       62278
#define KNOCKS_2       62297
#define KNOCKS_3       62339

/* busy */
#define FALLS          64331
#define HIT            64005
#define HIT_HARD       64009
#define LIES           64031
#define STAGGERS       64051
#define RECOVERS       64134
#define FLIES          31670

/* special places */
#define AT_CELL_DOOR   31580
#define AT_EDGE        64338

#endif
