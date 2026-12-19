#ifndef I2C_H
#define I2C_H
#include <stdint.h>

void i2c_init(void);
/* START, address+W, control byte, data[0..len-1], STOP. Returns 0 or -1. */
int  i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint32_t len);

#endif
