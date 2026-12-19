/*
 * board.c  --  System clock (72 MHz), SysTick 1 ms, DWT microsecond timing,
 *              GPIO helpers, LED (PC13), buzzer (PB13), tiny printf.
 */
#include "board.h"
#include "config.h"

uint32_t g_sysclk_hz = 8000000UL;
uint8_t  g_clock_on_hse = 0;
static volatile uint32_t s_ms;

/* ---------------------------------------------------------------------
 * Clock tree:  HSE 8 MHz -> PLL x9 -> SYSCLK 72 MHz
 *              AHB /1 = 72 MHz, APB1 /2 = 36 MHz (timers x2 = 72 MHz),
 *              APB2 /1 = 72 MHz.  Flash needs 2 wait states above 48 MHz.
 * If the crystal does not start we fall back to HSI/2 x16 = 64 MHz; all
 * timer prescalers are computed from g_sysclk_hz so timing stays correct.
 * ------------------------------------------------------------------- */
static void clock_init(void)
{
    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* Keil's SystemInit() may already run the PLL. PLL settings can only be
     * changed while it is off, so first fall back to HSI and stop the PLL. */
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) { }
    RCC->CFGR &= ~3UL;                                   /* SW = HSI */
    while ((RCC->CFGR & RCC_CFGR_SWS_MASK) != 0) { }
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) { }

    RCC->CR |= RCC_CR_HSEON;
    uint32_t t = 200000;
    while (!(RCC->CR & RCC_CR_HSERDY) && --t) { }

    if (t) {                                    /* HSE is running */
        RCC->CFGR = RCC_CFGR_PLLSRC_HSE | RCC_CFGR_PLLMUL(9) | RCC_CFGR_PPRE1_DIV2;
        g_sysclk_hz = 72000000UL;
        g_clock_on_hse = 1;
    } else {                                    /* HSI/2 = 4 MHz x16 */
        RCC->CR &= ~RCC_CR_HSEON;
        RCC->CFGR = RCC_CFGR_PLLMUL(16) | RCC_CFGR_PPRE1_DIV2;
        g_sysclk_hz = 64000000UL;
        g_clock_on_hse = 0;
    }
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_PLL) { }
}

void SysTick_Handler(void) { s_ms++; }

uint32_t millis(void) { return s_ms; }

void delay_ms(uint32_t ms)
{
    uint32_t start = s_ms;
    while ((s_ms - start) < ms) { }
}

uint32_t micros_cyc(void) { return DWT->CYCCNT; }

uint32_t cyc_to_us(uint32_t cyc) { return cyc / (g_sysclk_hz / 1000000UL); }

void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t cycles = us * (g_sysclk_hz / 1000000UL);
    while ((DWT->CYCCNT - start) < cycles) { }
}

void gpio_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode)
{
    volatile uint32_t *cr = (pin < 8) ? &port->CRL : &port->CRH;
    uint32_t shift = (pin & 7U) * 4U;
    *cr = (*cr & ~(0xFUL << shift)) | ((mode & 0xFUL) << shift);
}

void led_set(int on)   { if (on) gpio_clr(GPIOC, 13); else gpio_set(GPIOC, 13); } /* active-low */
void led_toggle(void)  { GPIOC->ODR ^= (1UL << 13); }

void buzzer_set(int on)
{
#if BUZZER_ACTIVE_LOW
    on = !on;
#endif
    if (on) gpio_set(GPIOB, 13); else gpio_clr(GPIOB, 13);
}

void board_init(void)
{
    clock_init();

    /* SysTick: 1 ms interrupt from the core clock */
    SYSTICK->LOAD = g_sysclk_hz / 1000UL - 1UL;
    SYSTICK->VAL  = 0;
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;

    /* DWT cycle counter for microsecond timing (DHT11, sonar, soft I2C) */
    DEMCR |= DEMCR_TRCENA;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA;

    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN |
                    RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN;

    gpio_mode(GPIOC, 13, GPIO_OUT_PP_2MHZ);   /* on-board LED */
    led_set(0);
    gpio_mode(GPIOB, 13, GPIO_OUT_PP_2MHZ);   /* buzzer       */
    buzzer_set(0);
}

/* ---------------------------------------------------------------------
 * Tiny printf (no libc needed)
 * ------------------------------------------------------------------- */
typedef struct { char *p; int left; int n; } outbuf_t;

static void out_c(outbuf_t *o, char c)
{
    if (o->left > 1) { *o->p++ = c; o->left--; }
    o->n++;
}

static void out_num(outbuf_t *o, uint32_t v, int neg, unsigned base,
                    int width, int zero, int left)
{
    char tmp[12];
    int i = 0;
    do {
        unsigned d = v % base;
        tmp[i++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
        v /= base;
    } while (v && i < 11);
    int len = i + (neg ? 1 : 0);
    if (!left && !zero) while (width-- > len) out_c(o, ' ');
    if (neg) out_c(o, '-');
    if (!left && zero)  while (width-- > len) out_c(o, '0');
    while (i) out_c(o, tmp[--i]);
    if (left) while (width-- > len) out_c(o, ' ');
}

int xvsprintf(char *buf, int size, const char *fmt, va_list ap)
{
    outbuf_t o = { buf, size, 0 };
    for (; *fmt; fmt++) {
        if (*fmt != '%') { out_c(&o, *fmt); continue; }
        fmt++;
        int zero = 0, left = 0, width = 0;
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { zero = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        switch (*fmt) {
        case 'd': { int32_t v = va_arg(ap, int32_t);
                    out_num(&o, v < 0 ? (uint32_t)(-v) : (uint32_t)v, v < 0, 10, width, zero, left); } break;
        case 'u': out_num(&o, va_arg(ap, uint32_t), 0, 10, width, zero, left); break;
        case 'x': out_num(&o, va_arg(ap, uint32_t), 0, 16, width, zero, left); break;
        case 'c': out_c(&o, (char)va_arg(ap, int)); break;
        case 's': { const char *s = va_arg(ap, const char *); int l = 0;
                    while (s[l]) l++;
                    if (!left) while (width-- > l) out_c(&o, ' ');
                    while (*s) out_c(&o, *s++);
                    if (left) while (width-- > l) out_c(&o, ' '); } break;
        case '%': out_c(&o, '%'); break;
        case 0:   fmt--; break;
        default:  out_c(&o, *fmt); break;
        }
    }
    if (size > 0) *o.p = 0;
    return o.n;
}

int xsprintf(char *buf, int size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = xvsprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
