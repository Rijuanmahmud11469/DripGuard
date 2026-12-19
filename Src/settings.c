/*
 * settings.c  --  Store calibration in internal flash (last 1 KB page).
 * Flash programming on the F103: unlock with two keys, erase the page,
 * then write 16-bit half-words with PG set, waiting for BSY to clear.
 */
#include "settings.h"
#include "board.h"
#include "config.h"

#define SETTINGS_ADDR  0x0800FC00UL      /* page 63 of a 64 KB part */
#define SETTINGS_MAGIC 0xD5161A01UL

settings_t g_set;

static uint32_t checksum(const settings_t *s)
{
    const uint32_t *w = (const uint32_t *)s;
    uint32_t sum = 0x5A5A5A5AUL;
    for (uint32_t i = 0; i < (sizeof(settings_t) / 4U) - 1U; i++) sum = (sum << 1 | sum >> 31) ^ w[i];
    return sum;
}

static void defaults(void)
{
    g_set.magic      = SETTINGS_MAGIC;
    g_set.drop_nl    = DROP_NL_20;
    g_set.open_x10   = SERVO_OPEN_X10;
    g_set.closed_x10 = SERVO_CLOSED_X10;
    g_set.kp_q10     = PI_KP_Q10;
    g_set.ki_q10     = PI_KI_Q10;
}

void settings_load(void)
{
    const settings_t *f = (const settings_t *)SETTINGS_ADDR;
    if (f->magic == SETTINGS_MAGIC && f->checksum == checksum(f) &&
        f->drop_nl >= 5000U && f->drop_nl <= 150000U) {
        g_set = *f;
    } else {
        defaults();
    }
}

static int flash_wait(void)
{
    uint32_t t = 1000000;
    while ((FLASH->SR & FLASH_SR_BSY) && --t) { }
    int err = (FLASH->SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) ? -1 : 0;
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
    return (t && !err) ? 0 : -1;
}

int settings_save(void)
{
    g_set.magic = SETTINGS_MAGIC;
    g_set.checksum = checksum(&g_set);

    uint32_t pm = irq_save();
    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;

    FLASH->CR = FLASH_CR_PER;                 /* page erase */
    FLASH->AR = SETTINGS_ADDR;
    FLASH->CR = FLASH_CR_PER | FLASH_CR_STRT;
    int r = flash_wait();
    FLASH->CR = 0;

    const uint16_t *src = (const uint16_t *)&g_set;
    volatile uint16_t *dst = (volatile uint16_t *)SETTINGS_ADDR;
    for (uint32_t i = 0; r == 0 && i < sizeof(settings_t) / 2U; i++) {
        FLASH->CR = FLASH_CR_PG;
        dst[i] = src[i];
        r = flash_wait();
    }
    FLASH->CR = FLASH_CR_LOCK;
    irq_restore(pm);
    return r;
}
