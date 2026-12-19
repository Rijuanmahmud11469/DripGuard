/*
 * stm32f103_regs.h  --  Minimal bare-metal register map for STM32F103C8T6
 * DripGuard / CSE331
 *
 * Written from the STM32F103 Reference Manual (RM0008). We define only the
 * peripherals we use, so every register access in this project is explicit.
 * No HAL, no CMSIS dependency.
 */
#ifndef STM32F103_REGS_H
#define STM32F103_REGS_H

#include <stdint.h>

#define __IO volatile

/* ---------------- Peripheral register blocks ---------------- */
typedef struct {
    __IO uint32_t CR, CFGR, CIR, APB2RSTR, APB1RSTR, AHBENR, APB2ENR, APB1ENR, BDCR, CSR;
} RCC_TypeDef;

typedef struct {
    __IO uint32_t ACR, KEYR, OPTKEYR, SR, CR, AR, RESERVED, OBR, WRPR;
} FLASH_TypeDef;

typedef struct {
    __IO uint32_t CRL, CRH, IDR, ODR, BSRR, BRR, LCKR;
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t EVCR, MAPR, EXTICR[4], RESERVED0, MAPR2;
} AFIO_TypeDef;

typedef struct {
    __IO uint32_t IMR, EMR, RTSR, FTSR, SWIER, PR;
} EXTI_TypeDef;

typedef struct {
    __IO uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT, PSC, ARR, RCR,
                  CCR1, CCR2, CCR3, CCR4, BDTR, DCR, DMAR;
} TIM_TypeDef;

typedef struct {
    __IO uint32_t CR1, CR2, OAR1, OAR2, DR, SR1, SR2, CCR, TRISE;
} I2C_TypeDef;

typedef struct {
    __IO uint32_t SR, DR, BRR, CR1, CR2, CR3, GTPR;
} USART_TypeDef;

typedef struct {
    __IO uint32_t CTRL, LOAD, VAL, CALIB;
} SysTick_TypeDef;

typedef struct {
    __IO uint32_t CTRL, CYCCNT;
} DWT_TypeDef;

/* ---------------- Base addresses (RM0008 memory map) ---------------- */
#define TIM2    ((TIM_TypeDef   *) 0x40000000UL)
#define TIM3    ((TIM_TypeDef   *) 0x40000400UL)
#define I2C1    ((I2C_TypeDef   *) 0x40005400UL)
#define AFIO    ((AFIO_TypeDef  *) 0x40010000UL)
#define EXTI    ((EXTI_TypeDef  *) 0x40010400UL)
#define GPIOA   ((GPIO_TypeDef  *) 0x40010800UL)
#define GPIOB   ((GPIO_TypeDef  *) 0x40010C00UL)
#define GPIOC   ((GPIO_TypeDef  *) 0x40011000UL)
#define USART1  ((USART_TypeDef *) 0x40013800UL)
#define RCC     ((RCC_TypeDef   *) 0x40021000UL)
#define FLASH   ((FLASH_TypeDef *) 0x40022000UL)

#define SYSTICK ((SysTick_TypeDef *) 0xE000E010UL)
#define NVIC_ISER ((__IO uint32_t *) 0xE000E100UL)   /* ISER[0..2]           */
#define NVIC_IPR  ((__IO uint8_t  *) 0xE000E400UL)   /* one byte per IRQ      */
#define DWT       ((DWT_TypeDef  *) 0xE0001000UL)
#define DEMCR     (*(__IO uint32_t *) 0xE000EDFCUL)

/* ---------------- Bit definitions we use ---------------- */
/* RCC */
#define RCC_CR_HSION        (1UL << 0)
#define RCC_CR_HSIRDY       (1UL << 1)
#define RCC_CR_HSEON        (1UL << 16)
#define RCC_CR_HSERDY       (1UL << 17)
#define RCC_CR_PLLON        (1UL << 24)
#define RCC_CR_PLLRDY       (1UL << 25)
#define RCC_CFGR_SW_PLL     (2UL << 0)
#define RCC_CFGR_SWS_MASK   (3UL << 2)
#define RCC_CFGR_SWS_PLL    (2UL << 2)
#define RCC_CFGR_PPRE1_DIV2 (4UL << 8)
#define RCC_CFGR_PLLSRC_HSE (1UL << 16)
#define RCC_CFGR_PLLMUL(x)  ((uint32_t)((x) - 2) << 18)   /* x = 2..16 */

#define RCC_APB2ENR_AFIOEN   (1UL << 0)
#define RCC_APB2ENR_IOPAEN   (1UL << 2)
#define RCC_APB2ENR_IOPBEN   (1UL << 3)
#define RCC_APB2ENR_IOPCEN   (1UL << 4)
#define RCC_APB2ENR_USART1EN (1UL << 14)
#define RCC_APB1ENR_TIM2EN   (1UL << 0)
#define RCC_APB1ENR_TIM3EN   (1UL << 1)
#define RCC_APB1ENR_I2C1EN   (1UL << 21)
#define RCC_APB1RSTR_I2C1RST (1UL << 21)

/* FLASH */
#define FLASH_ACR_LATENCY_2  (2UL << 0)
#define FLASH_ACR_PRFTBE     (1UL << 4)
#define FLASH_SR_BSY         (1UL << 0)
#define FLASH_SR_PGERR       (1UL << 2)
#define FLASH_SR_WRPRTERR    (1UL << 4)
#define FLASH_SR_EOP         (1UL << 5)
#define FLASH_CR_PG          (1UL << 0)
#define FLASH_CR_PER         (1UL << 1)
#define FLASH_CR_STRT        (1UL << 6)
#define FLASH_CR_LOCK        (1UL << 7)
#define FLASH_KEY1           0x45670123UL
#define FLASH_KEY2           0xCDEF89ABUL

/* TIM */
#define TIM_CR1_CEN    (1UL << 0)
#define TIM_CR1_ARPE   (1UL << 7)
#define TIM_DIER_UIE   (1UL << 0)
#define TIM_SR_UIF     (1UL << 0)
#define TIM_EGR_UG     (1UL << 0)
#define TIM_CCMR1_OC1PE      (1UL << 3)
#define TIM_CCMR1_OC1M_PWM1  (6UL << 4)
#define TIM_CCER_CC1E  (1UL << 0)

/* I2C */
#define I2C_CR1_PE     (1UL << 0)
#define I2C_CR1_START  (1UL << 8)
#define I2C_CR1_STOP   (1UL << 9)
#define I2C_CR1_ACK    (1UL << 10)
#define I2C_CR1_SWRST  (1UL << 15)
#define I2C_SR1_SB     (1UL << 0)
#define I2C_SR1_ADDR   (1UL << 1)
#define I2C_SR1_BTF    (1UL << 2)
#define I2C_SR1_TXE    (1UL << 7)
#define I2C_SR1_BERR   (1UL << 8)
#define I2C_SR1_ARLO   (1UL << 9)
#define I2C_SR1_AF     (1UL << 10)
#define I2C_SR2_BUSY   (1UL << 1)
#define I2C_CCR_FS     (1UL << 15)

/* USART */
#define USART_SR_TXE   (1UL << 7)
#define USART_SR_TC    (1UL << 6)
#define USART_CR1_TE   (1UL << 3)
#define USART_CR1_UE   (1UL << 13)

/* SysTick / DWT */
#define SYSTICK_CTRL_ENABLE    (1UL << 0)
#define SYSTICK_CTRL_TICKINT   (1UL << 1)
#define SYSTICK_CTRL_CLKSOURCE (1UL << 2)
#define DWT_CTRL_CYCCNTENA     (1UL << 0)
#define DEMCR_TRCENA           (1UL << 24)

/* IRQ numbers (RM0008 Table 63) */
#define EXTI0_IRQn   6
#define TIM2_IRQn    28

/* ---------------- GPIO pin modes (CNF:MODE nibble) ---------------- */
#define GPIO_IN_ANALOG      0x0
#define GPIO_IN_FLOAT       0x4
#define GPIO_IN_PULL        0x8   /* pull-up if ODR bit = 1, pull-down if 0 */
#define GPIO_OUT_PP_2MHZ    0x2
#define GPIO_OUT_PP_50MHZ   0x3
#define GPIO_OUT_OD_2MHZ    0x6
#define GPIO_OUT_OD_50MHZ   0x7
#define GPIO_AF_PP_50MHZ    0xB
#define GPIO_AF_OD_50MHZ    0xF

/* ---------------- Small core helpers ---------------- */
static inline void nvic_enable(uint32_t irq, uint8_t prio)
{
    NVIC_IPR[irq] = (uint8_t)(prio << 4);           /* F1 uses 4 priority bits */
    NVIC_ISER[irq >> 5] = 1UL << (irq & 31);
}

static inline uint32_t irq_save(void)
{
    uint32_t pm;
    __asm volatile ("mrs %0, primask\n\tcpsid i" : "=r"(pm) :: "memory");
    return pm;
}

static inline void irq_restore(uint32_t pm)
{
    __asm volatile ("msr primask, %0" :: "r"(pm) : "memory");
}

#endif /* STM32F103_REGS_H */
