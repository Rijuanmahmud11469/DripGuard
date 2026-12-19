/*
 * servo.h  --  SG90 on PA6 driven by TIM3 channel 1 PWM (50 Hz).
 */
#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>

void    servo_init(void);
void    servo_set_angle_x10(int32_t angle_x10);   /* 0..1800 = 0.0..180.0 deg  */
int32_t servo_get_angle_x10(void);

/* Valve abstraction used by the controller:
 * opening 0 = fully pinched (closed), 1000 = cam off the tube (open).
 * Maps linearly between the calibrated CLOSED and OPEN angles. */
void    valve_set_points(int32_t open_x10, int32_t closed_x10);
void    valve_get_points(int32_t *open_x10, int32_t *closed_x10);
void    valve_set_opening(int32_t permille);
int32_t valve_get_opening(void);

#endif
