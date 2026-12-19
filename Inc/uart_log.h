#ifndef UART_LOG_H
#define UART_LOG_H
void uart_init(void);
void uart_putc(char c);
void uart_printf(const char *fmt, ...);
#endif
