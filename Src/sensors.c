/*
 * sensors.c  --  HC-SR04 ultrasonic distance and DHT11 temperature/humidity.
 * Both use the DWT cycle counter for microsecond timing.
 */
#include "sensors.h"
#include "board.h"

/* ============================ HC-SR04 ============================== */
#define TRIG 10
#define ECHO 11

void sonar_init(void)
{
    gpio_mode(GPIOB, TRIG, GPIO_OUT_PP_2MHZ);
    gpio_clr(GPIOB, TRIG);
    gpio_mode(GPIOB, ECHO, GPIO_IN_FLOAT);     /* PB11 is 5 V tolerant */
}

static int32_t ping_mm(void)
{
    const uint32_t cyc_per_us = g_sysclk_hz / 1000000UL;
    uint32_t t0;

    /* wait until any previous echo has ended */
    t0 = DWT->CYCCNT;
    while (gpio_read(GPIOB, ECHO)) if (DWT->CYCCNT - t0 > 30000U * cyc_per_us) return -1;

    gpio_set(GPIOB, TRIG); delay_us(10); gpio_clr(GPIOB, TRIG);

    t0 = DWT->CYCCNT;                                    /* wait for echo rise */
    while (!gpio_read(GPIOB, ECHO)) if (DWT->CYCCNT - t0 > 5000U * cyc_per_us) return -1;
    uint32_t rise = DWT->CYCCNT;
    while (gpio_read(GPIOB, ECHO)) if (DWT->CYCCNT - rise > 30000U * cyc_per_us) return -1;
    uint32_t us = (DWT->CYCCNT - rise) / cyc_per_us;

    /* speed of sound 343 m/s -> 0.343 mm/us, round trip /2 */
    return (int32_t)((us * 343U) / 2000U);
}

int32_t sonar_read_mm(void)
{
    int32_t a = ping_mm(); delay_ms(15);
    int32_t b = ping_mm(); delay_ms(15);
    int32_t c = ping_mm();
    if (a < 0 || b < 0 || c < 0) {
        /* return any valid reading, else error */
        if (a >= 0) return a;
        if (b >= 0) return b;
        return c;
    }
    /* median of three */
    if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
    if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
    return c;
}

/* ============================= DHT11 =============================== */
#define DHT 12

void dht11_init(void)
{
    gpio_mode(GPIOB, DHT, GPIO_OUT_OD_2MHZ);   /* open-drain: we can drive low or release */
    gpio_set(GPIOB, DHT);                      /* release (pull-up makes it high)         */
}

/* wait while the line equals 'level'; return elapsed us or -1 on timeout */
static int32_t wait_while(uint32_t level, uint32_t max_us)
{
    const uint32_t cpu = g_sysclk_hz / 1000000UL;
    uint32_t t0 = DWT->CYCCNT;
    while (gpio_read(GPIOB, DHT) == level) {
        if (DWT->CYCCNT - t0 > max_us * cpu) return -1;
    }
    return (int32_t)((DWT->CYCCNT - t0) / cpu);
}

int dht11_read(int8_t *temp_c, uint8_t *hum_pct)
{
    uint8_t d[5] = { 0, 0, 0, 0, 0 };

    gpio_clr(GPIOB, DHT); delay_ms(20);        /* start signal: >= 18 ms low */
    gpio_set(GPIOB, DHT); delay_us(30);

    if (wait_while(1, 100) < 0) return -1;     /* sensor pulls low  ~80 us   */
    if (wait_while(0, 100) < 0) return -1;     /* sensor pulls high ~80 us   */
    if (wait_while(1, 100) < 0) return -1;

    for (int i = 0; i < 40; i++) {
        if (wait_while(0, 80) < 0) return -1;  /* 50 us low before each bit  */
        int32_t high = wait_while(1, 100);     /* 26-28 us = 0, 70 us = 1    */
        if (high < 0) return -1;
        d[i / 8] = (uint8_t)(d[i / 8] << 1);
        if (high > 45) d[i / 8] |= 1;
    }
    if ((uint8_t)(d[0] + d[1] + d[2] + d[3]) != d[4]) return -1;
    *hum_pct = d[0];
    *temp_c  = (int8_t)d[2];
    return 0;
}
