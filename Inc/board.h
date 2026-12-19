/*
 * board.h  --  Clock, timing, GPIO helpers, LED, buzzer, tiny printf.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include <stdarg.h>
#include "stm32f103_regs.h"

extern uint32_t g_sysclk_hz;      /* 72 MHz with HSE, 64 MHz fallback on HSI */
extern uint8_t  g_clock_on_hse;   /* 1 if the 8 MHz crystal started          */

void     board_init(void);        /* clocks, SysTick, DWT, GPIO ports, LED, buzzer */
uint32_t millis(void);            /* ms since boot (SysTick)                       */
void     delay_ms(uint32_t ms);
void     delay_us(uint32_t us);   /* busy-wait using the DWT cycle counter        */
uint32_t micros_cyc(void);        /* raw DWT cycle count                          */
uint32_t cyc_to_us(uint32_t cyc);

/* Configure one pin: mode is a GPIO_xxx nibble from stm32f103_regs.h */
void gpio_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode);
static inline void gpio_set(GPIO_TypeDef *p, uint32_t pin) { p->BSRR = 1UL << pin; }
static inline void gpio_clr(GPIO_TypeDef *p, uint32_t pin) { p->BRR  = 1UL << pin; }
static inline uint32_t gpio_read(GPIO_TypeDef *p, uint32_t pin) { return (p->IDR >> pin) & 1UL; }

void led_set(int on);
void led_toggle(void);
void buzzer_set(int on);

/* Small vsnprintf: %d %u %x %s %c, flags '0' and '-', width.  */
int xsprintf(char *buf, int size, const char *fmt, ...);
int xvsprintf(char *buf, int size, const char *fmt, va_list ap);

#endif
