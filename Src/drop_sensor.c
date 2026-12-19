/*
 * drop_sensor.c  --  EXTI0 drop detection with TIM2 hardware time stamps.
 *
 *  PA0  <- comparator output of the IR sensor (LM393 module)
 *  EXTI0 fires on BOTH edges. At boot we learn the "idle" level (no drop).
 *  The edge that LEAVES the idle level is the drop's leading edge: we time
 *  stamp it, compute the interval to the previous drop and push it into a
 *  small queue for the main loop. Edges closer than DROP_BLANK_MS to the
 *  last drop are ignored (comparator chatter / splashes).
 */
#include "drop_sensor.h"
#include "board.h"
#include "config.h"

#define QLEN 16U

static volatile uint32_t s_ovf;            /* TIM2 overflow counter (upper 16 bits) */
static volatile uint32_t s_q[QLEN];
static volatile uint32_t s_qhead, s_qtail;
static volatile uint32_t s_last_drop_t;
static volatile uint8_t  s_have_last;
static volatile uint32_t s_count;
static volatile uint8_t  s_in_pulse;
static volatile uint32_t s_pulse_start;
static volatile uint32_t s_pulse_width;
static uint8_t s_idle;

/* TIM2 overflow every 65536 ticks = 6.55 s */
void TIM2_IRQHandler(void)
{
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR = (uint32_t)~TIM_SR_UIF;   /* rc_w0: write 0 to clear */
        s_ovf++;
    }
}

uint32_t drop_now_ticks(void)
{
    uint32_t pm = irq_save();
    uint32_t hi = s_ovf;
    uint32_t lo = TIM2->CNT;
    /* Overflow happened but its ISR has not run yet: count it here. */
    if ((TIM2->SR & TIM_SR_UIF) && lo < 0x8000U) hi++;
    irq_restore(pm);
    return (hi << 16) | (lo & 0xFFFFU);
}

void EXTI0_IRQHandler(void)
{
    EXTI->PR = 1UL << 0;                       /* clear pending (write 1) */
    uint32_t t = drop_now_ticks();
    uint8_t level = (uint8_t)gpio_read(GPIOA, 0);

    if (level != s_idle) {                     /* leading edge: drop enters beam */
        s_in_pulse = 1;
        s_pulse_start = t;
        uint32_t dt = t - s_last_drop_t;
        if (!s_have_last || dt >= DROP_BLANK_MS * TICKS_PER_MS) {
            if (s_have_last) {
                uint32_t next = (s_qhead + 1U) % QLEN;
                if (next != s_qtail) { s_q[s_qhead] = dt; s_qhead = next; }
            }
            s_last_drop_t = t;
            s_have_last = 1;
            s_count++;
            led_toggle();
        }
    } else {                                   /* trailing edge */
        if (s_in_pulse) s_pulse_width = t - s_pulse_start;
        s_in_pulse = 0;
    }
}

void drop_init(void)
{
    /* PA0 input with pull-up (module output is push-pull, pull-up is harmless) */
    gpio_mode(GPIOA, 0, GPIO_IN_PULL);
    GPIOA->ODR |= 1UL << 0;

    /* TIM2: 10 kHz tick, free running, overflow interrupt */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->CR1 = 0;
    TIM2->PSC = (uint16_t)(g_sysclk_hz / 10000UL - 1UL);   /* 72 MHz / 7200 = 10 kHz */
    TIM2->ARR = 0xFFFF;
    TIM2->EGR = TIM_EGR_UG;        /* load PSC now */
    TIM2->SR  = 0;
    TIM2->DIER = TIM_DIER_UIE;
    TIM2->CR1 = TIM_CR1_CEN;
    nvic_enable(TIM2_IRQn, 1);

    /* Learn idle level: majority vote over 100 ms */
    uint32_t ones = 0;
    for (int i = 0; i < 100; i++) { ones += gpio_read(GPIOA, 0); delay_ms(1); }
    s_idle = (ones > 50) ? 1 : 0;

    /* EXTI0 <- PA0 (AFIO_EXTICR1 bits 3:0 = 0000 for port A) */
    AFIO->EXTICR[0] &= ~0xFUL;
    EXTI->RTSR |= 1UL << 0;
    EXTI->FTSR |= 1UL << 0;
    EXTI->PR    = 1UL << 0;
    EXTI->IMR  |= 1UL << 0;
    nvic_enable(EXTI0_IRQn, 0);    /* highest priority: time stamps must be exact */
}

int drop_pop_interval(uint32_t *ticks)
{
    if (s_qtail == s_qhead) return 0;
    *ticks = s_q[s_qtail];
    s_qtail = (s_qtail + 1U) % QLEN;
    return 1;
}

uint32_t drop_count(void)       { return s_count; }
void     drop_reset_count(void) { uint32_t pm = irq_save(); s_count = 0; irq_restore(pm); }
uint8_t  drop_idle_level(void)  { return s_idle; }
uint8_t  drop_has_last(void)    { return s_have_last; }
uint32_t drop_last_pulse_ms10(void) { return s_pulse_width; }

uint32_t drop_ms_since_last(void)
{
    if (!s_have_last) return 0xFFFFFFFFUL;
    return (drop_now_ticks() - s_last_drop_t) / TICKS_PER_MS;
}

uint32_t drop_beam_blocked_ms(void)
{
    if (!s_in_pulse) return 0;
    /* re-check the pin: if we missed a trailing edge, trust the pin */
    if (gpio_read(GPIOA, 0) == s_idle) { s_in_pulse = 0; return 0; }
    return (drop_now_ticks() - s_pulse_start) / TICKS_PER_MS;
}
