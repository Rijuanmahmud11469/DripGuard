/*
 * sensors.h  --  HC-SR04 sonar (PB10 TRIG, PB11 ECHO) and DHT11 (PB12).
 */
#ifndef SENSORS_H
#define SENSORS_H
#include <stdint.h>

void    sonar_init(void);
int32_t sonar_read_mm(void);          /* median of 3 pings; -1 on timeout     */

void    dht11_init(void);
int     dht11_read(int8_t *temp_c, uint8_t *hum_pct);  /* 0 = OK, -1 = error */

#endif
