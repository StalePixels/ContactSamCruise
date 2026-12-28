/* The keyboard as the Spectrum's ROM reads it: a new key counts once, then
 * again after 35 frames, and then every 5 frames. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "game.h"

#define DELAY  35
#define PERIOD 5

static const uint8_t letters[40] = {
    0, 'z', 'x', 'c', 'v',       'a', 's', 'd', 'f', 'g',
    'q', 'w', 'e', 'r', 't',     '1', '2', '3', '4', '5',
    '0', '9', '8', '7', '6',     'p', 'o', 'i', 'u', 'y',
    13, 'l', 'k', 'j', 'h',      ' ', 0, 'm', 'n', 'b'
};

static volatile uint8_t last;   /* a key that nobody has taken */
static uint8_t held, wait;

void keys_scan(void)
{
    uint8_t row, i, k = 0, high = 0xFE, bits, caps = 0, c;

    for (row = 0; row != 40; row += 5) {
        bits = ~z80_inp((uint16_t)high << 8 | 0xFE) & 31;
        high = high << 1 | 1;
        if (!row && bits & 1) {
            caps = 1;
            bits &= 30;
        }
        if (row == 35)
            bits &= 29;                 /* SYMBOL SHIFT */
        for (i = 0; bits; ++i, bits >>= 1)
            if (bits & 1)
                k = row + i + 1;
    }
    if (!k) {
        held = 0;
        return;
    }
    if (k == held) {
        if (--wait)
            return;
        wait = PERIOD;
    } else {
        held = k;
        wait = DELAY;
    }
    c = letters[k - 1];
    if (caps && c >= 'a')
        c -= 32;
    if (c)
        last = c;
}

void keys_forget(void)
{
    last = 0;
}

uint8_t key_get(void)
{
    uint8_t c = last;

    last = 0;
    return c;
}

uint8_t stick_get(void)
{
    return z80_inp(0x001F) & 31;
}
