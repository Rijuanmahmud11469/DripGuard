/*
 * oled.c  --  SSD1306 / SH1106 text driver with a RAM frame buffer.
 * The buffer is sent page by page (8 pages x 128 bytes) using page
 * addressing, which works on both controller types.
 */
#include "oled.h"
#include "i2c.h"
#include "board.h"
#include "config.h"

extern const uint8_t g_font5x7[95][5];

static uint8_t s_fb[8][128];

static int cmd(const uint8_t *c, uint32_t n) { return i2c_write(OLED_I2C_ADDR, 0x00, c, n); }

int oled_init(void)
{
    static const uint8_t init_seq[] = {
        0xAE,             /* display off                      */
        0xD5, 0x80,       /* clock divide                     */
        0xA8, 0x3F,       /* multiplex 64                     */
        0xD3, 0x00,       /* display offset 0                 */
        0x40,             /* start line 0                     */
        0x8D, 0x14,       /* charge pump on (SSD1306)         */
#if !OLED_SH1106
        0x20, 0x02,       /* page addressing mode (SSD1306)   */
#endif
        0xA1,             /* segment remap (mirror X)         */
        0xC8,             /* COM scan reversed (mirror Y)     */
        0xDA, 0x12,       /* COM pins                         */
        0x81, 0xCF,       /* contrast                         */
        0xD9, 0xF1,       /* pre-charge                       */
        0xDB, 0x40,       /* VCOMH                            */
        0xA4,             /* resume from RAM                  */
        0xA6,             /* normal (not inverted)            */
        0xAF              /* display on                       */
    };
    delay_ms(50);                 /* OLED power-up time */
    i2c_init();
    int r = cmd(init_seq, sizeof init_seq);
    oled_clear();
    oled_flush();
    return r;
}

void oled_clear(void)
{
    for (int p = 0; p < 8; p++)
        for (int x = 0; x < 128; x++) s_fb[p][x] = 0;
}

static void put_char(int x, int row, char c)
{
    if (row < 0 || row > 7) return;
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *g = g_font5x7[c - 0x20];
    for (int i = 0; i < 5; i++) if (x + i < 128) s_fb[row][x + i] = g[i];
    if (x + 5 < 128) s_fb[row][x + 5] = 0;
}

void oled_text(uint8_t col, uint8_t row, const char *s)
{
    int x = col * 6;
    while (*s && x < 128) { put_char(x, row, *s++); x += 6; }
}

/* 2x scaled glyph: each font column becomes 2 columns, each pixel 2 pixels tall */
void oled_text_big(uint8_t x, uint8_t row, const char *s)
{
    while (*s && x < 116 && row < 7) {
        char c = *s++;
        if (c < 0x20 || c > 0x7E) c = '?';
        const uint8_t *g = g_font5x7[c - 0x20];
        for (int i = 0; i < 6; i++) {
            uint8_t col = (i < 5) ? g[i] : 0;
            uint16_t tall = 0;
            for (int b = 0; b < 8; b++) if (col & (1U << b)) tall |= (uint16_t)(3U << (2 * b));
            for (int k = 0; k < 2; k++) {
                s_fb[row][x]     = (uint8_t)(tall & 0xFF);
                s_fb[row + 1][x] = (uint8_t)(tall >> 8);
                x++;
            }
        }
    }
}

void oled_printf(uint8_t col, uint8_t row, const char *fmt, ...)
{
    char buf[24];
    va_list ap;
    va_start(ap, fmt);
    xvsprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    oled_text(col, row, buf);
}

void oled_invert_row(uint8_t row)
{
    if (row > 7) return;
    for (int x = 0; x < 128; x++) s_fb[row][x] ^= 0xFF;
}

int oled_flush(void)
{
    const uint8_t col_off = OLED_SH1106 ? 2 : 0;
    for (uint8_t p = 0; p < 8; p++) {
        uint8_t c[3] = { (uint8_t)(0xB0 | p), (uint8_t)(0x00 | (col_off & 0x0F)),
                         (uint8_t)(0x10 | (col_off >> 4)) };
        if (cmd(c, 3)) return -1;
        if (i2c_write(OLED_I2C_ADDR, 0x40, s_fb[p], 128)) return -1;
    }
    return 0;
}
