; control_asm_keil.s  --  DripGuard control-loop math, ARM (Thumb-2) assembly
; Keil MDK / armasm syntax version of Src/control_asm.s (same instructions).
; In Keil add THIS file, not Src/control_asm.s (that one is GNU syntax).
;
; Called from C (control.c), AAPCS calling convention:
;   arguments in r0..r3, return value in r0, r4..r11 must be preserved.
;
; 1) uint32_t ma_update_asm(ma_t *m, uint32_t sample)   moving average
; 2) int32_t  pi_step_asm(pi_t *s, int32_t error)       PI with anti-windup

        PRESERVE8
        THUMB
        AREA    |.text|, CODE, READONLY, ALIGN=2

; ------------------------------------------------------------------
; ma_t layout (must match control.h):
;   +0 sum   +4 idx   +8 count   +12 len   +16 buf[8]
; ------------------------------------------------------------------
ma_update_asm   PROC
        EXPORT  ma_update_asm
        PUSH    {r4-r6, lr}
        LDR     r2, [r0, #0]            ; r2 = sum
        LDR     r3, [r0, #4]            ; r3 = idx
        LDR     r4, [r0, #8]            ; r4 = count
        LDR     r5, [r0, #12]           ; r5 = len
        ADD     r6, r0, #16             ; r6 = &buf[0]

        CMP     r4, r5                  ; buffer full?
        ITE     LT
        MOVLT   r12, #0                 ;   no : nothing leaves the window
        LDRGE   r12, [r6, r3, LSL #2]   ;   yes: oldest sample leaves
        SUB     r2, r2, r12             ; sum -= oldest
        STR     r1, [r6, r3, LSL #2]    ; buf[idx] = sample
        ADD     r2, r2, r1              ; sum += sample

        ADD     r3, r3, #1              ; idx = (idx + 1) % len
        CMP     r3, r5
        IT      GE
        MOVGE   r3, #0

        CMP     r4, r5                  ; if (count < len) count++
        IT      LT
        ADDLT   r4, r4, #1

        STR     r2, [r0, #0]
        STR     r3, [r0, #4]
        STR     r4, [r0, #8]
        UDIV    r0, r2, r4              ; return sum / count
        POP     {r4-r6, pc}
        ENDP

; ------------------------------------------------------------------
; pi_t layout (must match control.h):
;   +0 kp (Q10)  +4 ki (Q10)  +8 integ (Q10)  +12 out_min  +16 out_max
;
;   p     = kp * e
;   i_try = clamp(integ + ki * e, out_min<<10, out_max<<10)
;   u     = (p + i_try) >> 10
;   u > out_max: u = out_max, keep old integ if e > 0
;   u < out_min: u = out_min, keep old integ if e < 0
;   otherwise integ = i_try
; ------------------------------------------------------------------
pi_step_asm     PROC
        EXPORT  pi_step_asm
        PUSH    {r4-r7, lr}
        LDR     r2, [r0, #0]            ; kp
        MUL     r2, r2, r1              ; r2 = p = kp * e
        LDR     r3, [r0, #4]            ; ki
        MUL     r3, r3, r1              ; r3 = ki * e
        LDR     r4, [r0, #8]            ; integ
        ADD     r5, r4, r3              ; r5 = i_try

        LDR     r6, [r0, #12]           ; r6 = out_min
        LDR     r7, [r0, #16]           ; r7 = out_max
        LSL     r12, r6, #10            ; lower bound (Q10)
        CMP     r5, r12
        IT      LT
        MOVLT   r5, r12
        LSL     r12, r7, #10            ; upper bound (Q10)
        CMP     r5, r12
        IT      GT
        MOVGT   r5, r12

        ADD     r3, r2, r5              ; u_q10 = p + i_try
        ASR     r3, r3, #10             ; u = u_q10 >> 10 (keeps sign)

        CMP     r3, r7                  ; saturated high?
        BLE     pi_check_low
        MOV     r3, r7
        CMP     r1, #0
        BGT     pi_done                 ; error pushes further up: freeze integrator
        B       pi_commit

pi_check_low
        CMP     r3, r6                  ; saturated low?
        BGE     pi_commit
        MOV     r3, r6
        CMP     r1, #0
        BLT     pi_done                 ; error pushes further down: freeze integrator

pi_commit
        STR     r5, [r0, #8]            ; integ = i_try
pi_done
        MOV     r0, r3                  ; return u
        POP     {r4-r7, pc}
        ENDP

        END
