/* The start, the clock, and what the rules call in main memory. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "file/file.h"
#include "game.h"

uint16_t frame_time = 256;
uint8_t arg[4];

static volatile uint16_t frames;        /* of the picture */
static uint16_t frames_seen;
static uint16_t clock50;                /* the original's frame counter */
static uint8_t vectors[32 + 31];

#define FOLK SP_BANK16(BANK_FOLK)
#define SAMS SP_BANK16(BANK_SAM)
#define VIEW SP_BANK16(BANK_VIEW)
#define LOAD SP_BANK16(BANK_LOAD)

static void frame_interrupt(void)
{
    ++frames;
    send_frame();
    keys_scan();
    sound_frame();
}

/* Shows what the view has made. Returns the units since the last picture. */
static uint16_t frame_next(void)
{
    uint8_t n;

    ready = 1;
    while (ready || (uint8_t)frames == (uint8_t)frames_seen)
        intrinsic_halt();
    n = (uint8_t)frames - (uint8_t)frames_seen;
    frames_seen += n;
    if (n > 4)
        n = 4;
    return frame_time * n;
}

/* --- the time of a pass -------------------------------------------------- *
 *
 * The original waits for the interrupt after a pass that is shorter than a
 * frame. After a longer one it goes on at once. */
#define PASS_BASE 15850U        /* T-states: test/rules/time.py */
static const uint16_t cell_cost[4] = { 7033, 4558, 7647, 7224 };

static uint32_t phase;          /* T-states since the original's last interrupt */
static uint16_t over;           /* units that the last picture was too long */

/* The original's frames in t T-states more. */
static uint8_t frames_of(uint32_t t)
{
    uint8_t n = 0;

    phase += t;
    if (phase < FRAME_T) {
        phase = 0;
        return 1;
    }
    while (phase >= FRAME_T && n != 255) {
        phase -= FRAME_T;
        ++n;
    }
    return n;
}

/* Pictures for n of the original's frames, which are one pass. */
static void pictures(uint8_t n)
{
    uint32_t total = (uint32_t)n << 8, at = over;

    while (at < total) {
        sp_far16_u8(view_frame, (uint8_t)((at << 4) / total), VIEW);
        at += frame_next();
    }
    over = (uint16_t)(at - total);
    clock50 += n;
}

/* A still picture. */
static void wait_time(uint32_t t)
{
    uint16_t n = (uint16_t)(t / (FRAME_T / 256) >> 8) + 1;

    while (n--)
        pictures(1);
}

static uint32_t work(void)
{
    uint32_t t = PASS_BASE;
    uint8_t i;

    for (i = 0; i != 4; ++i) {
        t += (uint32_t)cells[i] * cell_cost[i];
        cells[i] = 0;
    }
    return t;
}

/* --- what the rules ask for ---------------------------------------------- */

uint8_t chance(void)
{
    static uint16_t seed = 0xACE1;
    uint8_t bit = (uint8_t)seed & 1;

    seed >>= 1;
    if (bit)
        seed ^= 0xB400;
    return (uint8_t)seed ^ (uint8_t)frames ^ ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
}

uint16_t frames_now(void)
{
    return clock50;
}

void show_pass(uint8_t n)
{
    uint8_t made = frames_of(work() + sound_time);

    sound_time = 0;
    sp_far16(view_pass, VIEW);
    pictures(made > n ? made : n);
}

#define ACROSS 7936             /* units for 8 columns: 31 frames */
#define DOWN   7424             /* for 6 rows */

void show_scroll(uint8_t way) FASTCALL
{
    uint16_t at = 0, all = way < SCROLL_UP ? ACROSS : DOWN;
    uint8_t to, done = 0, size = way < SCROLL_UP ? 64 : 48;

    sp_far16(view_pass, VIEW);
    while (done != size) {
        at += frame_time;
        to = at >= all ? size : (uint8_t)((uint32_t)at * size / all);
        if (to == done)
            continue;
        arg[0] = way;
        arg[1] = to - done;
        done = to;
        sp_far16(view_scroll, VIEW);
        frame_next();
    }
    clock50 += (uint8_t)(all >> 8);
}

void show_window(uint8_t page, uint8_t column)
{
    arg[0] = page;
    arg[1] = column;
    sp_far16(view_window, VIEW);
}

void show_door(uint8_t door) FASTCALL
{
    sp_far16_u8(view_door, door, VIEW);
}

void show_rope(void)
{
    sp_far16(view_rope, VIEW);
}

void show_message(void)
{
    sp_far16(view_message, VIEW);
}

void show_number(uint8_t which) FASTCALL
{
    sp_far16_u8(view_number, which, VIEW);
}

void show_guise(void)
{
    arg[0] = GUISE;
    sp_far16(load_guise, LOAD);
    sp_far16(view_guise, VIEW);
}

static void clip(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2)
{
    arg[0] = x1;
    arg[1] = x2;
    arg[2] = y1;
    arg[3] = y2;
    sp_far16(view_clip, VIEW);
}

void show_black(void)
{
    clip(1, 0, 0, 0);
}

void show_scene(uint8_t column, uint8_t row)
{
    scroll_x = (uint16_t)VIEW_X << 3;
    scroll_y = (uint16_t)VIEW_Y << 3;
    sp_far16(view_pass, VIEW);
    sp_far16(view_town, VIEW);
    column <<= 3;
    row <<= 3;
    clip(column, column + 63, row, row + 47);
}

void show_town(void)
{
    clip(0, 255, 0, (uint8_t)(AREA_ROWS - 1));
}

/* He hits the ground: the town goes a row up and down, seven times. */
void show_shake(void)
{
    uint8_t i;

    sound_stop();
    sp_far16(view_pass, VIEW);
    pictures(1);
    row_y = scroll_y + AREA_ROWS;
    row_count = 8;
    for (i = 7; i; --i) {
        scroll_y += 8;
        sound_low(192, 128);
        wait_time(128 * 2529UL + 141511UL);
        scroll_y -= 8;
        sound_low(96, 0);
        wait_time(256 * 1281UL + 141511UL);
    }
    sound_time = 0;
}

/* The town comes back, a row at a time from below. */
void show_wake(void)
{
    uint8_t row, half = 8;

    sp_far16(view_pass, VIEW);
    for (row = 20; row; --row, half += 4) {
        clip(0, 255, (uint8_t)(row - 1) << 3, (uint8_t)(AREA_ROWS - 1));
        sound_low(half, row << 3);
        wait_time((uint16_t)(row << 3) * (13UL * half + 33) + 190000UL);
    }
    sound_time = 0;
    for (row = 0; row != 4; ++row)
        cells[row] = 0;
}

/* --- from one bank of the rules to the other ------------------------------ */

static int16_t far_int;

void people_move(void)
{
    sp_far16((sp_far16_fn_t)folk_turns, FOLK);
}

uint8_t sam_way(void)
{
    return (uint8_t)(uint16_t)sp_far16((sp_far16_fn_t)folk_sam_way, FOLK);
}

void message_add(uint8_t n) FASTCALL
{
    sp_far16_u8((sp_far16_u8_fn_t)talk_add, n, SAMS);
}

void money_add(int16_t n) FASTCALL
{
    far_int = n;
    sp_far16((sp_far16_fn_t)talk_money, SAMS);
}

int16_t money_wanted(void)
{
    return far_int;
}

/* --- a game -------------------------------------------------------------- */

static void game(void)
{
    uint8_t r, late;

    keys_forget();
    sound_stop();
    NEXT_MODE = 0;
    sp_far16((sp_far16_fn_t)rules_new, SAMS);
    for (;;) {
        phase = 0;
        if (!(uint8_t)(uint16_t)sp_far16((sp_far16_fn_t)rules_scene, SAMS))
            return;
        late = 1;
        do {
            sound_time = 0;
            r = (uint8_t)(uint16_t)sp_far16_u8((sp_far16_u8_fn_t)rules_pass, late, SAMS);
            late = 0;
            if (r == PASS_ON)
                show_pass(0);
        } while (r == PASS_ON);
        if (r == PASS_START) {
            keys_forget();
            NEXT_MODE = 1;
            sp_far16((sp_far16_fn_t)rules_new, SAMS);
        }
    }
}

/* The game's own data from the NEX, by pages. */
static void own_read(uint8_t page, uint32_t size)
{
    uint16_t n;

    for (; size; size -= n, ++page) {
        n = size > 8192 ? 8192 : (uint16_t)size;
        sp_mmu_slot_map(3, page);
        sp_nex_data_read((void *)0x6000, n);
    }
}

static void load(void)
{
    uint8_t i, old = sp_mmu_slot_get(3);

    load_group(GROUP_TAPE);
    sp_far16(load_unpack, LOAD);
    load_palette(SET_SPRITES, RPC_SELECT_SPRITES_PALETTE_0);
    load_palette(SET_PANEL, RPC_SELECT_TILEMAP_PALETTE_0);
    load_palette(SET_TOWN, RPC_SELECT_LAYER_2_PALETTE_1);
    sp_nex_data_seek(0UL - SIZE_OWN);
    own_read(PAGE_TOWN, SIZE_TOWN);
    for (i = 0; i != 10; ++i)
        own_read(PAGE_DOORS + i, SIZE_DOOR);
    own_read(PAGE_ROPE, SIZE_ROPE);
    own_read(PAGE_PANES, SIZE_PANES);
    own_read(PAGE_ROOMS, SIZE_ROOMS);
    own_read(PAGE_TAPE, SIZE_CAST);
    own_read(PAGE_CUT, SIZE_PANEL);
    sp_mmu_slot_map(3, old);
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load();

    /* From here on no file is read. The rules have the original in MMU0 to MMU3. */
    sp_far16(load_all, LOAD);
    ZXN_NEXTREGA(REG_MMU0, PAGE_6000);
    ZXN_NEXTREGA(REG_MMU1, PAGE_A000);
    ZXN_NEXTREGA(REG_MMU2, PAGE_A000 + 1);
    ZXN_NEXTREGA(REG_MMU3, PAGE_A000 + 2);
    sp_far16(view_start, VIEW);
    sound_start();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & ~31), frame_interrupt);
    for (;;)
        game();
}
