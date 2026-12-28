/* The beeper of the original, on the DAC.
 *
 * The original stops for each sound. Here the sound goes in a queue, and its
 * length goes to the length of the pass (sound_time). The interrupt works out
 * when the speaker changes and makes a level of that for each video line. The
 * copper writes one level to the DAC on each line, so the DMA and the CPU stay
 * free.
 */
#include <stdint.h>
#include <arch/zxn.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "game.h"

#define DAC_REG    0x2D         /* DACs A and D */
#define LINE_T     224          /* T-states of a 48K Spectrum in a line */
#define SLOW_T     147          /* what is left of them for a program in slow memory */
#define LINES_MAX  320
#define AHEAD      8            /* lines from the beam to the first new level */

/* `count` changes of the speaker. The time between two is `period`, or for a
 * sweep 13 x pitch + base, and `step` changes the pitch each time.
 *
 * Some loops are below 0x8000, in the slow memory of the Spectrum. While the beam
 * draws the 192 lines of the screen, such a loop gets only 2 of 3 T-states. That
 * makes the tone rough, and the sound a quarter longer. */
typedef struct {
    uint16_t count;
    uint16_t period;            /* 0: a sweep */
    uint8_t pitch;
    int8_t step;
    uint8_t base;
    uint8_t slow;               /* 1: the loop is in slow memory */
} wave_t;

#define WAVES 64                /* a power of 2 */

static wave_t queue[WAVES];
static volatile uint8_t queue_in, queue_out;
uint32_t sound_time;

static wave_t now;
static uint8_t level;
static uint16_t edge;           /* T-states to the next change */
static uint8_t idle = 1;        /* nothing plays */
static uint8_t silent = 2;      /* frames of silence that the copper has: 2 is enough */

/* The copper's list: for each line a wait, and a move to the DAC with the
 * level in the last of its 4 bytes. It is in PAGE_LIST, in MMU1. */
#define LIST ((uint8_t *)0x2000)
static uint8_t made[LINES_MAX];
static uint16_t lines, screen_lines;
static uint8_t whole = 0x80;    /* the level of a line in which nothing changes */

static uint16_t line_now(void)
{
    uint8_t high, low;

    /* the two bytes can change between two reads */
    do {
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H);
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H));
    return (uint16_t)(high & 1) << 8 | low;
}

/* --- the interrupt ------------------------------------------------------- */

static void next_edge(void)
{
    if (now.count) {
        level ^= 1;
        --now.count;
        if (now.period)
            edge = now.period;
        else {
            edge = 13 * (uint16_t)now.pitch + now.base + (now.pitch ? 0 : 3328);
            now.pitch += now.step;
        }
        return;
    }
    if (queue_out != queue_in) {
        now = queue[queue_out & (WAVES - 1)];
        ++queue_out;
        edge = 1;
        return;
    }
    level = 0;
    idle = 1;
    edge = 0x7FFF;              /* 32767 T-states: half a frame. It comes back here */
}

static uint8_t *make_to;
static uint16_t make_count;
static uint8_t make_room;       /* T-states in a line: LINE_T or SLOW_T */

/* A line in which the speaker changes. */
static uint8_t line_split(void)
{
    uint8_t room = make_room, on = 0;

    while (edge <= room) {
        if (level)
            on += (uint8_t)edge;
        room -= (uint8_t)edge;
        next_edge();
    }
    edge -= room;
    if (level)
        on += room;
    whole = level ? 0x80 + LINE_T / 2 : 0x80;
    on >>= 1;
    if (make_room != LINE_T)
        on += on >> 1;
    return 0x80 + on;           /* 0x80 is silence */
}

/* The levels of make_count lines, to make_to. */
static void levels_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,(_make_count)
    ld de,(_make_to)
    ld hl,(_edge)
levels_line:
    ld a,(_make_room)
    inc h
    dec h
    jr nz,levels_whole
    cp l
    jr nc,levels_split
levels_whole:
    neg
    add a,l
    ld l,a
    jr c,levels_store
    dec h
levels_store:
    ld a,(_whole)
levels_next:
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_line
    ld (_edge),hl
    ld (_make_to),de
    ret
levels_split:
    ld (_edge),hl
    push bc
    push de
    call _line_split
    ld a,l
    pop de
    pop bc
    ld hl,(_edge)
    jr levels_next
__endasm;
}
/* The same in C:
static void levels_make(void)
{
    for (; make_count; --make_count, ++make_to)
        if (edge > make_room) {
            edge -= make_room;
            *make_to = whole;
        } else
            *make_to = line_split();
}
 */

static uint8_t *send_to;
static uint16_t send_count;

/* Puts send_count levels from `from` in the list at send_to, and sends these
 * lines of it to the copper, from the place that is set. */
static void levels_send(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld bc,0x243B
    ld a,0x60                 ; the copper data, with a step after each byte
    out (c),a
    inc b
    ld de,(_send_count)
    ld a,d
    or e
    ret z
    push de
    ld de,(_send_to)
    ex (sp),hl                ; hl: the count, then the source on the stack
    ex de,hl                  ; de: the count, hl: the list
levels_out:
    ex (sp),hl
    ld a,(hl)
    inc hl
    ex (sp),hl
    outinb
    outinb
    outinb
    ld (hl),a
    outinb
    dec de
    ld a,d
    or e
    jr nz,levels_out
    pop hl
    ret
__endasm;
}
/* The same in C:
static void levels_send(const uint8_t *from)
{
    uint16_t n;
    uint8_t i;

    for (n = send_count; n; --n) {
        send_to[3] = *from++;
        for (i = 4; i; --i)
            ZXN_NEXTREGA(REG_COPPER_DATA, *send_to++);
    }
}
 */

static const uint8_t *same_want, *same_has;
static uint16_t same_count;

/* Goes on while the level that a line should have is the one that it has, and
 * leaves the three at the first other one. same_count 0: there is none. */
static void same_up(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld de,(_same_want)
    ld hl,(_same_has)
    ld bc,(_same_count)
same_up_line:
    ld a,b
    or c
    jr z,same_up_end
    ld a,(de)
    cp (hl)
    jr nz,same_up_end
    inc de
    ld a,4
    add hl,a
    dec bc
    jr same_up_line
same_up_end:
    ld (_same_want),de
    ld (_same_has),hl
    ld (_same_count),bc
    ret
__endasm;
}

/* The same from the last line back. There is another one. */
static void same_down(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld de,(_same_want)
    ld hl,(_same_has)
    ld bc,(_same_count)
same_down_line:
    ld a,(de)
    cp (hl)
    jr nz,same_down_end
    dec de
    dec hl
    dec hl
    dec hl
    dec hl
    dec bc
    jr same_down_line
same_down_end:
    ld (_same_count),bc
    ret
__endasm;
}
/* The same in C:
static void same_up(void)
{
    for (; same_count && *same_want == *same_has; --same_count, ++same_want)
        same_has += 4;
}

static void same_down(void)
{
    for (; *same_want == *same_has; --same_count, --same_want)
        same_has -= 4;
}
 */

/* Sends the lines from the first to the last one that change. */
static void send_from(uint16_t line, uint16_t n, const uint8_t *from)
{
    uint16_t at;

    same_want = from;
    same_has = LIST + (line << 2) + 3;
    same_count = n;
    same_up();
    if (!same_count)
        return;
    at = n - same_count;
    line += at;
    from += at;
    n = same_count - 1;
    same_want += n;
    same_has += n << 2;
    same_down();
    n = same_count;
    at = line << 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(at >> 8));
    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)at);
    send_to = LIST + at;
    send_count = n;
    levels_send(from);
}

void sound_frame(void)
{
    uint16_t line;
    uint8_t slot1;

    if (idle && queue_in != queue_out) {
        idle = 0;
        edge = 1;
        now.slow = queue[queue_out & (WAVES - 1)].slow;
    }
    if (idle) {
        if (silent == 2)
            return;
        ++silent;
        edge = 0x7FFF;
    } else
        silent = 0;
    make_to = made;
    make_count = lines;
    make_room = LINE_T;
    if (now.slow) {
        make_count = screen_lines;
        make_room = SLOW_T;
        levels_make();
        make_count = lines - screen_lines;
        make_room = LINE_T;
    }
    levels_make();
    line = line_now() + AHEAD;
    if (line >= lines)
        line = 0;
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREGA(REG_MMU1, PAGE_LIST);
    send_from(line, lines - line, made);
    if (line)
        send_from(0, line, made + (lines - line));
    ZXN_NEXTREGA(REG_MMU1, slot1);
}

void sound_start(void)
{
    uint16_t *pair = (uint16_t *)LIST;
    uint16_t n, last = 0;

    sp_scanline_wait(1);
    for (;;) {
        n = line_now();
        if (n < last)
            break;
        last = n;
    }
    lines = last + 1;
    if (lines > LINES_MAX)
        lines = LINES_MAX;
    screen_lines = lines < 290 ? 161 : 192;     /* 192 of 312 */
    frame_time = lines < 290 ? 213 : 256;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);
    sp_copper_mode(SP_COPPER_STOP);
    ZXN_NEXTREGA(REG_MMU1, PAGE_LIST);
    for (n = 0; n != lines; ++n, pair += 2) {
        pair[0] = SP_COPPER_WAIT(n, 0);
        pair[1] = SP_COPPER_MOVE(DAC_REG, 0x80);
    }
    sp_copper_load(0, (uint16_t *)LIST, lines << 1);
    n = SP_COPPER_HALT;
    sp_copper_load(lines << 1, &n, 1);
    ZXN_NEXTREGA(REG_MMU1, PAGE_A000);
    edge = 0x7FFF;
    sp_copper_mode(SP_COPPER_FRAME);
}

/* --- the sounds ---------------------------------------------------------- */

void sound_stop(void)
{
    queue_out = queue_in;
    now.count = 0;
}

/* With period 0, a sweep. */
static void play(uint16_t count, uint16_t period, uint8_t pitch, int8_t step, uint8_t base, uint8_t slow)
{
    wave_t *w = &queue[queue_in & (WAVES - 1)];
    uint32_t t = 0;

    if ((uint8_t)(queue_in - queue_out) != WAVES) {
        w->count = count;
        w->period = period;
        w->pitch = pitch;
        w->step = step;
        w->base = base;
        w->slow = slow;
        ++queue_in;
    }
    if (period)
        t = (uint32_t)count * period;
    else
        for (; count; --count, pitch += step)
            t += 13 * (uint16_t)pitch + base + (pitch ? 0 : 3328);
    if (slow)
        t += (t >> 2) + (t >> 6);
    sound_time += t;
}

void sound_low(uint8_t half, uint8_t count)
{
    play(count ? count : 256, 13 * (uint16_t)half + 33, 0, 0, 0, 0);
}

void sound(uint8_t which) FASTCALL
{
    uint8_t i;

    switch (which) {
    case SOUND_STEP:
        play(7, 2532, 0, 0, 0, 0);
        break;
    case SOUND_SNIPER:
        play(94, 0, 162, 1, 56, 1);
        break;
    case SOUND_HIT:
        play(255, 0, 253, -3, 56, 1);
        break;
    case SOUND_NOTE:
        play(249 + 4 * 256, 0, 249, -1, 44, 1);
        break;
    default:
        sound_low(144, 253);
        for (i = 19; i; --i)
            sound_low(i & 1 ? 111 : 16, 253);
    }
}
