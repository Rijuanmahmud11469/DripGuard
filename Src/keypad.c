/*
 * keypad.c  --  4x4 matrix keypad, scanned every 10 ms from the main loop.
 *
 *  Rows R1..R4 = PA1..PA4  (push-pull outputs, idle HIGH, active row LOW)
 *  Cols C1..C4 = PA5, PA7, PB0, PB1 (inputs with internal pull-up)
 *  A pressed key connects its row to its column, so that column reads LOW
 *  while its row is driven LOW. A key must read the same for 3 scans (30 ms)
 *  before it is reported (debounce).
 */
#include "keypad.h"
#include "board.h"

static const char KEYMAP[4][4] = {
    { '1', '2', '3', 'A' },
    { '4', '5', '6', 'B' },
    { '7', '8', '9', 'C' },
    { '*', '0', '#', 'D' },
};
static const uint8_t ROW_PIN[4] = { 1, 2, 3, 4 };            /* all on GPIOA */
static GPIO_TypeDef *const COL_PORT[4] = { GPIOA, GPIOA, GPIOB, GPIOB };
static const uint8_t COL_PIN[4] = { 5, 7, 0, 1 };

static char s_last_raw, s_stable;
static uint8_t s_same;
static char s_event;

void keypad_init(void)
{
    for (int r = 0; r < 4; r++) {
        gpio_mode(GPIOA, ROW_PIN[r], GPIO_OUT_PP_2MHZ);
        gpio_set(GPIOA, ROW_PIN[r]);
    }
    for (int c = 0; c < 4; c++) {
        gpio_mode(COL_PORT[c], COL_PIN[c], GPIO_IN_PULL);
        gpio_set(COL_PORT[c], COL_PIN[c]);          /* ODR=1 selects pull-UP */
    }
}

static char scan_raw(void)
{
    char key = 0;
    for (int r = 0; r < 4 && !key; r++) {
        gpio_clr(GPIOA, ROW_PIN[r]);
        delay_us(5);                                 /* let the line settle */
        for (int c = 0; c < 4; c++) {
            if (!gpio_read(COL_PORT[c], COL_PIN[c])) { key = KEYMAP[r][c]; break; }
        }
        gpio_set(GPIOA, ROW_PIN[r]);
    }
    return key;
}

void keypad_scan(void)
{
    char k = scan_raw();
    if (k == s_last_raw) {
        if (s_same < 255) s_same++;
    } else {
        s_same = 0;
        s_last_raw = k;
    }
    if (s_same == 2 && k != s_stable) {          /* stable for 3 scans */
        s_stable = k;
        if (k) s_event = k;                       /* report key-down only */
    }
}

char keypad_get(void)
{
    char k = s_event;
    s_event = 0;
    return k;
}
