/*
 * startup_stm32f103c8.s -- minimal startup for the standalone (Makefile) build.
 * NOT needed in STM32CubeIDE: the IDE generates its own startup file.
 *
 * Reset_Handler: copy .data from flash to RAM, zero .bss, call main().
 */
        .syntax unified
        .cpu    cortex-m3
        .thumb

        .section .isr_vector, "a", %progbits
        .type   g_vectors, %object
g_vectors:
        .word   _estack
        .word   Reset_Handler
        .word   NMI_Handler
        .word   HardFault_Handler
        .word   MemManage_Handler
        .word   BusFault_Handler
        .word   UsageFault_Handler
        .word   0, 0, 0, 0
        .word   SVC_Handler
        .word   DebugMon_Handler
        .word   0
        .word   PendSV_Handler
        .word   SysTick_Handler
        /* external interrupts 0..42 (medium-density F103) */
        .word   Default_Handler      /*  0 WWDG      */
        .word   Default_Handler      /*  1 PVD       */
        .word   Default_Handler      /*  2 TAMPER    */
        .word   Default_Handler      /*  3 RTC       */
        .word   Default_Handler      /*  4 FLASH     */
        .word   Default_Handler      /*  5 RCC       */
        .word   EXTI0_IRQHandler     /*  6 EXTI0     */
        .rept   21
        .word   Default_Handler      /*  7..27       */
        .endr
        .word   TIM2_IRQHandler      /* 28 TIM2      */
        .rept   14
        .word   Default_Handler      /* 29..42       */
        .endr
        .size   g_vectors, . - g_vectors

        .text
        .global Reset_Handler
        .type   Reset_Handler, %function
        .thumb_func
Reset_Handler:
        ldr     r0, =_estack
        mov     sp, r0
        /* copy .data */
        ldr     r0, =_sidata
        ldr     r1, =_sdata
        ldr     r2, =_edata
copy_loop:
        cmp     r1, r2
        bcs     copy_done
        ldr     r3, [r0], #4
        str     r3, [r1], #4
        b       copy_loop
copy_done:
        /* zero .bss */
        ldr     r1, =_sbss
        ldr     r2, =_ebss
        movs    r3, #0
zero_loop:
        cmp     r1, r2
        bcs     zero_done
        str     r3, [r1], #4
        b       zero_loop
zero_done:
        bl      SystemInit
        bl      main
hang:   b       hang
        .size   Reset_Handler, . - Reset_Handler

        .type   Default_Handler, %function
        .thumb_func
Default_Handler:
        b       Default_Handler
        .size   Default_Handler, . - Default_Handler

        .macro  weak_alias name
        .weak   \name
        .thumb_set \name, Default_Handler
        .endm
        weak_alias NMI_Handler
        weak_alias HardFault_Handler
        weak_alias MemManage_Handler
        weak_alias BusFault_Handler
        weak_alias UsageFault_Handler
        weak_alias SVC_Handler
        weak_alias DebugMon_Handler
        weak_alias PendSV_Handler
        weak_alias SysTick_Handler
        weak_alias EXTI0_IRQHandler
        weak_alias TIM2_IRQHandler
        .end
