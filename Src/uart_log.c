/*
 * uart_log.c  --  USART1 TX on PA9, 115200 8N1, blocking. Used for CSV logs
 * that you can capture with any serial terminal and plot in Excel.
 */
#include "uart_log.h"
#include "board.h"
#include "config.h"

void uart_init(void)
{
#if UART_LOG
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    gpio_mode(GPIOA, 9, GPIO_AF_PP_50MHZ);              /* TX */
    USART1->BRR = (g_sysclk_hz + 57600UL) / 115200UL;   /* 72 MHz -> 625 (0x271) */
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE;
#endif
}

void uart_putc(char c)
{
#if UART_LOG
    uint32_t t = 100000;
    while (!(USART1->SR & USART_SR_TXE) && --t) { }
    USART1->DR = (uint8_t)c;
#else
    (void)c;
#endif
}

void uart_printf(const char *fmt, ...)
{
#if UART_LOG
    char buf[96];
    va_list ap;
    va_start(ap, fmt);
    xvsprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (char *p = buf; *p; p++) uart_putc(*p);
#else
    (void)fmt;
#endif
}
