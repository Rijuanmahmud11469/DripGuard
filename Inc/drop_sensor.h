/*
 * drop_sensor.h  --  IR drop detector on PA0 (EXTI0) + TIM2 time base.
 *
 * TIM2 is a free-running 16-bit counter at 10 kHz (0.1 ms per tick).
 * Its update (overflow) interrupt extends it to 32 bits in software, so a
 * time stamp is  (overflows << 16) | CNT  in units of 0.1 ms.
 */
#ifndef DROP_SENSOR_H
#define DROP_SENSOR_H

#include <stdint.h>

#define TICKS_PER_MS 10U          /* TIM2 runs at 10 kHz */

void     drop_init(void);
uint32_t drop_now_ticks(void);            /* 32-bit time stamp, 0.1 ms units          */
int      drop_pop_interval(uint32_t *ticks); /* 1 if a new inter-drop interval queued  */
uint32_t drop_count(void);                /* total drops since drop_reset_count()     */
void     drop_reset_count(void);
uint32_t drop_ms_since_last(void);        /* ms since the last counted drop           */
uint32_t drop_beam_blocked_ms(void);      /* >0 while the beam is continuously blocked */
uint32_t drop_last_pulse_ms10(void);      /* width of the last drop pulse, 0.1 ms     */
uint8_t  drop_idle_level(void);           /* sensor output level with no drop          */
uint8_t  drop_has_last(void);             /* 1 once at least one drop has been seen    */

#endif
