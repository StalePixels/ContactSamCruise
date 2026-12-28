/* The rules on the computer, beside a log of the original. host MEMORY LOG [CELLS] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rules/rules.h"

uint8_t orig_memory[65536] __attribute__((aligned(256)));
static FILE *log_file, *costs;
static char line[256];
static uint8_t theirs[256 + 7 * 125 + 9 * 32], end_of_line;
static int ahead, pass, others, steps, scene;

static void next_line(void)
{
    do
        if (!fgets(line, sizeof line, log_file)) {
            printf("the log ends at pass %d\n", pass);
            exit(0);
        }
    while (*line == 'T');
    if (*line == 'P')
        fread(theirs, 1, sizeof theirs, log_file), end_of_line = fgetc(log_file);
    if (*line == 'D') {
        printf("equal in %d passes\n", pass - 1);
        exit(0);
    }
    ahead = 1;
}

static void pokes(void)
{
    int a, v;

    for (;;) {
        if (!ahead)
            next_line();
        if (*line != 'W')
            return;
        sscanf(line + 2, "%d %d", &a, &v);
        orig_memory[a] = v;
        ahead = 0;
    }
}

static int input(char kind)
{
    int v;

    if (!ahead)
        next_line();
    if (*line != kind)
        return -1;
    v = atoi(line + 2);
    ahead = 0;
    return v;
}

static int need(char kind)
{
    int v = input(kind);

    if (v < 0) {
        printf("pass %d: the rules want %c, the original has %.12s\n", pass, kind, line);
        exit(1);
    }
    return v;
}

uint8_t chance(void) { return need('R'); }
uint16_t frames_now(void) { return need('F'); }
uint8_t key_get(void)
{
    int v = input('K');

    return v < 0 ? 0 : v;
}
uint8_t stick_get(void) { return 0; }
void show_scroll(uint8_t way) { others += 100; }
void show_window(uint8_t page, uint8_t column) {}
void show_door(uint8_t door) {}
void show_rope(void) {}
void show_message(void) { ++others; }
void show_number(uint8_t which) { ++others; }
void show_guise(void) {}
void show_black(void) { others += 100; }
void show_scene(uint8_t column, uint8_t row) {}
void show_town(void) {}
void show_shake(void) { others += 100; }
void show_wake(void) { others += 100; }
void sound(uint8_t which) { if (which == SOUND_STEP) ++steps; else ++others; }

static int bad;

/* What the original has at the end of a pass: its variables, then everybody. */
static void compare(void)
{
    static const struct { int from, to; } skip[] = {
        { 32512, 32608 },               /* cells to draw, and room for other things */
        { 32608, 32641 },               /* the line, when it is not new */
        { 32680, 32681 }, { 32712, 32713 }, { 32714, 32719 }, { 32734, 32736 },
    };
    const uint8_t *p = theirs;
    int a, v, n, i, ok;

    for (n = 0; n != 17; ++n) {
        int from = n ? (214 + n) * 256 : 32512, size = !n ? 256 : n < 8 ? 125 : 32;

        for (i = 0; i != size; ++i, ++p) {
            a = from + i;
            v = *p;
            ok = orig_memory[a] == v;
            for (unsigned k = 0; k != sizeof skip / sizeof *skip; ++k)
                ok |= a >= skip[k].from && a < skip[k].to;
            /* nothing looks at the low byte of a routine when the high one is 0 */
            if (n && !ok && n != 16) {
                int b = i % 25;
                if (n >= 8)
                    b = i;
                if ((b == 8 || b == 14 || b == 18) && !orig_memory[a + 1])
                    ok = 1;
            }
            if (!ok && bad++ < 12)
                printf("pass %d: %d (person %d, byte %d) is %d, the original has %d\n", pass, a, a >> 8, a & 255, orig_memory[a], v);
        }
    }
}

static void pass_ends(void)
{
    if (costs)
        fprintf(costs, "%d %d %d %d %d %d %d\n", pass, cells[0], cells[1], cells[2], cells[3], steps, others + 1000 * scene);
    memset(cells, 0, sizeof cells);
    steps = others = 0;
    if (!ahead)
        next_line();
    if (*line != 'P') {
        printf("pass %d: the original has %.12s more\n", pass, line);
        exit(1);
    }
    compare();
    if (bad)
        exit(1);
    ahead = 0;
    ++pass;
    pokes();
}

void show_pass(uint8_t frames) { pass_ends(); }

int main(int argc, char **argv)
{
    FILE *f = fopen(argv[1], "rb");
    int r, late;

    fread(orig_memory, 1, 65536, f);
    fclose(f);
    log_file = fopen(argv[2], "r");
    costs = argc > 3 ? fopen(argv[3], "w") : 0;
    pass = 1;
    if (!ahead)
        next_line();
    if (*line == 'M') {
        NEXT_MODE = atoi(line + 2);
        ahead = 0;
    }
    rules_new();
    for (;;) {
        scene = 1;
        if (!rules_scene()) {
            NEXT_MODE = 0;
            rules_new();
            continue;
        }
        scene = 0;
        late = 1;
        do {
            r = rules_pass(late);
            if (r == PASS_ON)
                pass_ends();
            late = 0;
        } while (r == PASS_ON);
        if (r == PASS_START) {
            NEXT_MODE = 1;
            rules_new();
        }
    }
}
