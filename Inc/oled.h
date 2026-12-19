/*
 * oled.h  --  128x64 SSD1306 / SH1106 over I2C, 1 KB frame buffer.
 * Text grid with the 5x7 font: 21 columns x 8 rows (row = 8-pixel page).
 */
#ifndef OLED_H
#define OLED_H
#include <stdint.h>

int  oled_init(void);                 /* 0 = OK, -1 = no ACK from display     */
void oled_clear(void);
void oled_text(uint8_t col, uint8_t row, const char *s);         /* 6 px per col */
void oled_text_big(uint8_t x, uint8_t row, const char *s);       /* 2x size, 2 rows */
void oled_printf(uint8_t col, uint8_t row, const char *fmt, ...);
void oled_invert_row(uint8_t row);    /* highlight one text row (alarm banner) */
int  oled_flush(void);                /* send frame buffer, 0 = OK              */

#endif
