/*
 * i2c.c  --  I2C1 master, write-only (enough for the OLED).  PB6 = SCL, PB7 = SDA
 *
 * Two implementations, chosen with I2C_USE_SOFTWARE in config.h:
 *   0: the I2C1 hardware peripheral (register level, with timeouts and the
 *      bus-recovery sequence that fixes the F103 "BUSY stuck" errata)
 *   1: bit-banged I2C on the same pins (slower, but can never lock up)
 */
#include "i2c.h"
#include "board.h"
#include "config.h"

#define SCL 6
#define SDA 7

/* Release a slave that is holding SDA low: clock SCL 9 times, then STOP. */
static void i2c_bus_recover(void)
{
    gpio_set(GPIOB, SCL); gpio_set(GPIOB, SDA);
    gpio_mode(GPIOB, SCL, GPIO_OUT_OD_50MHZ);
    gpio_mode(GPIOB, SDA, GPIO_OUT_OD_50MHZ);
    for (int i = 0; i < 9; i++) {
        gpio_clr(GPIOB, SCL); delay_us(5);
        gpio_set(GPIOB, SCL); delay_us(5);
    }
    gpio_clr(GPIOB, SDA); delay_us(5);      /* STOP: SDA low->high while SCL high */
    gpio_set(GPIOB, SDA); delay_us(5);
}

#if I2C_USE_SOFTWARE
/* ------------------------- software I2C ------------------------------ */
#define T_HALF 3   /* us -> about 150 kHz */
static void sda(int v) { if (v) gpio_set(GPIOB, SDA); else gpio_clr(GPIOB, SDA); }
static void scl(int v) { if (v) gpio_set(GPIOB, SCL); else gpio_clr(GPIOB, SCL); }

static void s_start(void) { sda(1); scl(1); delay_us(T_HALF); sda(0); delay_us(T_HALF); scl(0); }
static void s_stop(void)  { sda(0); delay_us(T_HALF); scl(1); delay_us(T_HALF); sda(1); delay_us(T_HALF); }

static int s_byte(uint8_t b)
{
    for (int i = 0; i < 8; i++) {
        sda(b & 0x80); b <<= 1;
        delay_us(T_HALF); scl(1); delay_us(T_HALF); scl(0);
    }
    sda(1); delay_us(T_HALF); scl(1); delay_us(T_HALF);
    int nack = gpio_read(GPIOB, SDA);
    scl(0);
    return nack ? -1 : 0;
}

void i2c_init(void) { i2c_bus_recover(); }

int i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint32_t len)
{
    s_start();
    if (s_byte((uint8_t)(addr7 << 1))) { s_stop(); return -1; }
    s_byte(ctrl);
    for (uint32_t i = 0; i < len; i++) s_byte(data[i]);
    s_stop();
    return 0;
}

#else
/* ------------------------- hardware I2C1 ----------------------------- */
#define I2C_TIMEOUT 20000U

static int wait_sr1(uint32_t flag)
{
    uint32_t t = I2C_TIMEOUT;
    while (!(I2C1->SR1 & flag)) {
        if (I2C1->SR1 & (I2C_SR1_AF | I2C_SR1_ARLO | I2C_SR1_BERR)) return -1;
        if (--t == 0) return -1;
    }
    return 0;
}

void i2c_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    I2C1->CR1 = 0;

    i2c_bus_recover();
    gpio_mode(GPIOB, SCL, GPIO_AF_OD_50MHZ);
    gpio_mode(GPIOB, SDA, GPIO_AF_OD_50MHZ);

    /* software reset clears a stuck BUSY flag */
    I2C1->CR1 = I2C_CR1_SWRST;
    I2C1->CR1 = 0;

    uint32_t pclk1 = g_sysclk_hz / 2U;           /* APB1 = 36 MHz */
    uint32_t mhz = pclk1 / 1000000U;
    I2C1->CR2 = mhz;                             /* FREQ field */
#if I2C_FAST_MODE
    I2C1->CCR   = I2C_CCR_FS | (pclk1 / (3U * 400000U));   /* Tlow:Thigh = 2:1 */
    I2C1->TRISE = (mhz * 300U) / 1000U + 1U;               /* 300 ns max rise   */
#else
    I2C1->CCR   = pclk1 / (2U * 100000U);
    I2C1->TRISE = mhz + 1U;                                 /* 1000 ns max rise  */
#endif
    I2C1->CR1 = I2C_CR1_PE;
}

int i2c_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint32_t len)
{
    uint32_t t = I2C_TIMEOUT;
    while (I2C1->SR2 & I2C_SR2_BUSY) { if (--t == 0) { i2c_init(); return -1; } }

    I2C1->CR1 |= I2C_CR1_START;
    if (wait_sr1(I2C_SR1_SB)) goto fail;
    I2C1->DR = (uint32_t)(addr7 << 1);           /* write direction */
    if (wait_sr1(I2C_SR1_ADDR)) goto fail;
    (void)I2C1->SR1; (void)I2C1->SR2;            /* clear ADDR */

    if (wait_sr1(I2C_SR1_TXE)) goto fail;
    I2C1->DR = ctrl;
    for (uint32_t i = 0; i < len; i++) {
        if (wait_sr1(I2C_SR1_TXE)) goto fail;
        I2C1->DR = data[i];
    }
    if (wait_sr1(I2C_SR1_BTF)) goto fail;
    I2C1->CR1 |= I2C_CR1_STOP;
    return 0;

fail:
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 = 0;                               /* clear AF/ARLO/BERR */
    return -1;
}
#endif
