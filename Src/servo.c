/*
 * servo.c  --  TIM3 CH1 PWM on PA6.
 *
 *  Timer clock 72 MHz, PSC = 71 -> 1 MHz (1 us per count)
 *  ARR = 19999           -> period 20 ms (50 Hz, what hobby servos expect)
 *  CCR1 = pulse width in us (500 .. 2400 us = 0 .. 180 deg on an SG90)
 */
#include "servo.h"
#include "board.h"
#include "config.h"

static int32_t s_angle_x10;
static int32_t s_open_x10   = SERVO_OPEN_X10;
static int32_t s_closed_x10 = SERVO_CLOSED_X10;
static int32_t s_opening;

void servo_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    gpio_mode(GPIOA, 6, GPIO_AF_PP_50MHZ);          /* TIM3_CH1 alternate function */

    TIM3->CR1   = 0;
    TIM3->PSC   = (uint16_t)(g_sysclk_hz / 1000000UL - 1UL);
    TIM3->ARR   = 19999;
    TIM3->CCMR1 = TIM_CCMR1_OC1M_PWM1 | TIM_CCMR1_OC1PE;   /* PWM mode 1, preload */
    TIM3->CCER  = TIM_CCER_CC1E;
    TIM3->CCR1  = 1500;
    TIM3->EGR   = TIM_EGR_UG;
    TIM3->CR1   = TIM_CR1_ARPE | TIM_CR1_CEN;

    valve_set_opening(0);                             /* fail-safe: start closed */
}

void servo_set_angle_x10(int32_t a)
{
    if (a < 0) a = 0;
    if (a > 1800) a = 1800;
    s_angle_x10 = a;
    TIM3->CCR1 = (uint32_t)(SERVO_MIN_US + (a * (SERVO_MAX_US - SERVO_MIN_US)) / 1800);
}

int32_t servo_get_angle_x10(void) { return s_angle_x10; }

void valve_set_points(int32_t open_x10, int32_t closed_x10)
{
    s_open_x10 = open_x10;
    s_closed_x10 = closed_x10;
    valve_set_opening(s_opening);
}

void valve_get_points(int32_t *open_x10, int32_t *closed_x10)
{
    *open_x10 = s_open_x10;
    *closed_x10 = s_closed_x10;
}

void valve_set_opening(int32_t p)
{
    if (p < 0) p = 0;
    if (p > 1000) p = 1000;
    s_opening = p;
    /* works whichever way the cam is mounted (open angle may be > or < closed) */
    servo_set_angle_x10(s_closed_x10 + ((s_open_x10 - s_closed_x10) * p) / 1000);
}

int32_t valve_get_opening(void) { return s_opening; }
