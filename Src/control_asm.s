/*
 * control_asm.s  --  DripGuard control-loop math in ARM (Thumb-2) assembly.
 * Called from C (control.c) using the AAPCS calling convention:
 *   arguments in r0..r3, return value in r0,
 *   r4..r11 must be preserved (we push/pop the ones we use).
 *
 * 1) uint32_t ma_update_asm(ma_t *m, uint32_t sample)
 *    Moving-average filter of the last N drop intervals (ring buffer).
 *
 * 2) int32_t  pi_step_asm(pi_t *s, int32_t error)
 *    Discrete PI controller in Q10 fixed point with
 *      - integrator clamping           (anti-windup #1)
 *      - conditional integration       (anti-windup #2: freeze the
 *        integrator while the output is saturated in the same direction)
 *      - output limits (valve opening 0..1000 permille)
 */
        .syntax unified
        .cpu    cortex-m3
        .thumb
        .text

/* ------------------------------------------------------------------
 * ma_t layout (must match control.h):
 *   +0  sum      running sum of the samples in the buffer
 *   +4  idx      next slot to overwrite
 *   +8  count    number of valid samples (0..len)
 *   +12 len      window length N (1..8)
 *   +16 buf[8]   samples
 * ------------------------------------------------------------------ */
        .global ma_update_asm
        .type   ma_update_asm, %function
        .thumb_func
ma_update_asm:
        push    {r4-r6, lr}
        ldr     r2, [r0, #0]            @ r2 = sum
        ldr     r3, [r0, #4]            @ r3 = idx
        ldr     r4, [r0, #8]            @ r4 = count
        ldr     r5, [r0, #12]           @ r5 = len
        add     r6, r0, #16             @ r6 = &buf[0]

        cmp     r4, r5                  @ buffer full?
        ite     lt
        movlt   r12, #0                 @   no : nothing leaves the window
        ldrge   r12, [r6, r3, lsl #2]   @   yes: oldest sample leaves
        sub     r2, r2, r12             @ sum -= oldest
        str     r1, [r6, r3, lsl #2]    @ buf[idx] = sample
        add     r2, r2, r1              @ sum += sample

        add     r3, r3, #1              @ idx = (idx + 1) % len
        cmp     r3, r5
        it      ge
        movge   r3, #0

        cmp     r4, r5                  @ if (count < len) count++
        it      lt
        addlt   r4, r4, #1

        str     r2, [r0, #0]
        str     r3, [r0, #4]
        str     r4, [r0, #8]
        udiv    r0, r2, r4              @ return sum / count (hardware divide)
        pop     {r4-r6, pc}
        .size   ma_update_asm, . - ma_update_asm

/* ------------------------------------------------------------------
 * pi_t layout (must match control.h):
 *   +0  kp       proportional gain, Q10 (1024 = 1.0)
 *   +4  ki       integral gain per update, Q10
 *   +8  integ    integrator state, Q10 (output units << 10)
 *   +12 out_min  output lower limit (permille)
 *   +16 out_max  output upper limit (permille)
 *
 *   p      = kp * e
 *   i_try  = clamp(integ + ki * e, out_min<<10, out_max<<10)
 *   u      = (p + i_try) >> 10
 *   if u > out_max: u = out_max, keep old integ if e > 0
 *   if u < out_min: u = out_min, keep old integ if e < 0
 *   otherwise integ = i_try
 * ------------------------------------------------------------------ */
        .global pi_step_asm
        .type   pi_step_asm, %function
        .thumb_func
pi_step_asm:
        push    {r4-r7, lr}
        ldr     r2, [r0, #0]            @ kp
        mul     r2, r2, r1              @ r2 = p = kp * e            (Q10)
        ldr     r3, [r0, #4]            @ ki
        mul     r3, r3, r1              @ r3 = ki * e                (Q10)
        ldr     r4, [r0, #8]            @ integ
        add     r5, r4, r3              @ r5 = i_try = integ + ki*e

        ldr     r6, [r0, #12]           @ r6 = out_min
        ldr     r7, [r0, #16]           @ r7 = out_max
        lsl     r12, r6, #10            @ integrator lower bound (Q10)
        cmp     r5, r12
        it      lt
        movlt   r5, r12
        lsl     r12, r7, #10            @ integrator upper bound (Q10)
        cmp     r5, r12
        it      gt
        movgt   r5, r12

        add     r3, r2, r5              @ u_q10 = p + i_try
        asr     r3, r3, #10             @ u = u_q10 >> 10 (arithmetic shift keeps sign)

        cmp     r3, r7                  @ saturated high?
        ble     pi_check_low
        mov     r3, r7
        cmp     r1, #0
        bgt     pi_done                 @ error pushes further up: freeze integrator
        b       pi_commit

pi_check_low:
        cmp     r3, r6                  @ saturated low?
        bge     pi_commit
        mov     r3, r6
        cmp     r1, #0
        blt     pi_done                 @ error pushes further down: freeze integrator

pi_commit:
        str     r5, [r0, #8]            @ integ = i_try
pi_done:
        mov     r0, r3                  @ return u
        pop     {r4-r7, pc}
        .size   pi_step_asm, . - pi_step_asm

        .end
