/*
 * control.c  --  The closed loop:
 *
 *   drop ISR -> interval queue -> moving average (asm) -> flow in 0.1 mL/h
 *            -> error = target - flow -> PI (asm) -> valve opening -> servo PWM
 *
 * plus volume counting, the sonar cross-check and the safety alarms.
 */
#include "control.h"
#include "drop_sensor.h"
#include "servo.h"
#include "board.h"
#include "uart_log.h"
#include "config.h"

ctl_t g_ctl;
pi_t  g_pi;

static ma_t     s_ma;
static uint32_t s_drops_seen;        /* drop_count() already added to volume   */
static uint32_t s_drop_rem_nl;       /* sub-microlitre remainder               */
static uint32_t s_last_drop_ms;      /* millis() of the last counted drop      */
static uint32_t s_ref_ms;            /* start / resume time                    */
static uint32_t s_drops_at_ref;      /* drop_count() at start / resume         */
static uint32_t s_last_pi_ms;
static uint32_t s_pause_ms, s_drops_at_pause;
static uint8_t  s_ff_count;          /* consecutive "too fast" drops            */
static uint32_t s_closed_since;      /* millis() when the valve reached <= 5%   */
static int32_t  s_opening_before_pause;

static void ma_reset(void)
{
    s_ma.sum = 0; s_ma.idx = 0; s_ma.count = 0;
    s_ma.len = (MA_LEN < 1) ? 1 : (MA_LEN > 8 ? 8 : MA_LEN);
    for (int i = 0; i < 8; i++) s_ma.buf[i] = 0;
}

const char *ctl_alarm_name(alarm_t a)
{
    switch (a) {
    case ALM_OCCLUSION: return "OCCLUSION";
    case ALM_FREEFLOW:  return "FREE FLOW";
    case ALM_EMPTY:     return "BAG EMPTY";
    default:            return "";
    }
}

void ctl_init(void)
{
    g_ctl.drop_nl = DROP_NL_20;
    g_ctl.sonar_ml = -1;
    g_ctl.sonar_base_mm = -1;
    g_pi.kp = PI_KP_Q10;
    g_pi.ki = PI_KI_Q10;
    g_pi.out_min = 0;
    g_pi.out_max = 1000;
    g_pi.integ = (int32_t)PI_START_OPENING << 10;
    ma_reset();
}

void ctl_set_drop_nl(uint32_t nl) { g_ctl.drop_nl = nl; }

uint32_t ctl_expected_interval_ms(void)
{
    if (g_ctl.target_x10 == 0) return 60000;
    /* interval_ms = drop_nl * 36 / flow_x10 */
    return (g_ctl.drop_nl * 36U) / g_ctl.target_x10;
}

int32_t ctl_remaining_ml(void)
{
    return (int32_t)g_ctl.bag_ml - (int32_t)(g_ctl.delivered_ul / 1000U);
}

static void raise_alarm(alarm_t a)
{
    if (g_ctl.alarm != ALM_NONE) return;
    g_ctl.alarm = a;
    if (a == ALM_FREEFLOW || a == ALM_EMPTY) {
        g_ctl.opening = 0;                 /* close the clamp */
        valve_set_opening(0);
    }
    /* ALM_OCCLUSION: hold the current position (PI is frozen while alarmed) */
    uart_printf("# ALARM,%u,%s\r\n", millis(), ctl_alarm_name(a));
}

void ctl_start(uint32_t target_x10, uint32_t bag_ml, uint32_t drop_nl)
{
    g_ctl.target_x10 = target_x10;
    g_ctl.bag_ml = bag_ml;
    g_ctl.drop_nl = drop_nl;
    g_ctl.active = 1;
    g_ctl.paused = 0;
    g_ctl.alarm = ALM_NONE;
    g_ctl.warn = 0;
    g_ctl.delivered_ul = 0;
    g_ctl.sonar_ml = -1;
    g_ctl.sonar_base_mm = -1;           /* next sonar reading becomes the tare */
    s_drops_seen = drop_count();
    s_drop_rem_nl = 0;
    s_ref_ms = millis();
    s_last_drop_ms = s_ref_ms;
    s_drops_at_ref = s_drops_seen;
    s_last_pi_ms = s_ref_ms;
    s_ff_count = 0;
    s_closed_since = 0;
    g_pi.integ = (int32_t)PI_START_OPENING << 10;
    g_ctl.opening = PI_START_OPENING;
    valve_set_opening(g_ctl.opening);
    ma_reset();
    uart_printf("# START,target_x10=%u,bag_ml=%u,drop_nl=%u,kp=%d,ki=%d\r\n",
                target_x10, bag_ml, drop_nl, g_pi.kp, g_pi.ki);
    uart_printf("t_ms,drop,interval_ms,inst_x10,flow_x10,target_x10,opening,angle_x10,"
                "delivered_ul,sonar_ml,alarm\r\n");
}

void ctl_set_target(uint32_t target_x10)
{
    g_ctl.target_x10 = target_x10;
    s_ff_count = 0;
    s_drops_at_ref = drop_count();      /* re-arm "settled" checks */
    s_ref_ms = millis();
    uart_printf("# TARGET,%u,%u\r\n", millis(), target_x10);
}

void ctl_pause(void)
{
    if (!g_ctl.active || g_ctl.paused) return;
    g_ctl.paused = 1;
    s_opening_before_pause = g_ctl.opening;
    s_pause_ms = millis();
    s_drops_at_pause = drop_count();
    valve_set_opening(0);
    uart_printf("# PAUSE,%u\r\n", s_pause_ms);
}

void ctl_resume(void)
{
    if (!g_ctl.active || !g_ctl.paused || g_ctl.alarm != ALM_NONE) return;
    g_ctl.paused = 0;
    g_ctl.opening = s_opening_before_pause;
    valve_set_opening(g_ctl.opening);
    s_ref_ms = millis();
    s_drops_at_ref = drop_count();
    s_last_pi_ms = s_ref_ms;
    s_ff_count = 0;
    uart_printf("# RESUME,%u\r\n", s_ref_ms);
}

void ctl_stop(void)
{
    g_ctl.active = 0;
    g_ctl.paused = 0;
    g_ctl.alarm = ALM_NONE;
    g_ctl.opening = 0;
    valve_set_opening(0);
    uart_printf("# STOP,%u,delivered_ul=%u\r\n", millis(), g_ctl.delivered_ul);
}

void ctl_ack_alarm(void)
{
    if (g_ctl.alarm == ALM_NONE) return;
    alarm_t a = g_ctl.alarm;
    g_ctl.alarm = ALM_NONE;
    if (a == ALM_EMPTY) { ctl_stop(); return; }
    /* after acknowledging, stay paused with the clamp closed; '#' resumes */
    if (a == ALM_FREEFLOW) s_opening_before_pause = 0;   /* restart from closed */
    else s_opening_before_pause = g_ctl.opening;
    g_ctl.paused = 1;
    s_pause_ms = millis();
    s_drops_at_pause = drop_count();
    valve_set_opening(0);
}

/* The error is expressed in permille OF THE TARGET (100 = 10 % too slow), so the
 * same gains behave alike at 30 mL/h and at 300 mL/h. */
static void run_pi(uint32_t meas_x10)
{
    if (g_ctl.target_x10 == 0) return;
    int32_t err = (((int32_t)g_ctl.target_x10 - (int32_t)meas_x10) * 1000) / (int32_t)g_ctl.target_x10;
    if (err < -2000) err = -2000;
    if (err >  1000) err =  1000;
    g_ctl.opening = pi_step_asm(&g_pi, err);
    valve_set_opening(g_ctl.opening);
    s_last_pi_ms = millis();
}

static void on_interval(uint32_t ticks)
{
    if (ticks == 0) return;
    uint32_t avg = ma_update_asm(&s_ma, ticks);
    g_ctl.last_interval_ms = ticks / TICKS_PER_MS;
    g_ctl.inst_flow_x10 = (g_ctl.drop_nl * 360U) / ticks;
    g_ctl.flow_x10      = (g_ctl.drop_nl * 360U) / avg;

    if (g_ctl.active && !g_ctl.paused && g_ctl.alarm == ALM_NONE) {
        run_pi(g_ctl.flow_x10);

        /* free-flow: drops keep coming much faster than the target although the
         * valve has been (almost) shut for 10 s, or far faster than the target after
         * the loop has settled. Uses the latest interval (not the average) so the
         * filter's memory of earlier fast drops can't trigger it. */
        uint32_t now = millis();
        if (g_ctl.opening > 50) s_closed_since = 0;
        else if (s_closed_since == 0) s_closed_since = now ? now : 1;
        uint8_t shut = s_closed_since && (now - s_closed_since) >= 10000U;
        uint8_t settled = (drop_count() - s_drops_at_ref) >= 20U;
        uint32_t f100 = g_ctl.inst_flow_x10 * 100U;
        if ((shut && f100 > g_ctl.target_x10 * FREEFLOW_PCT) ||
            (settled && f100 > g_ctl.target_x10 * FREEFLOW_HARD_PCT)) {
            if (++s_ff_count >= FREEFLOW_DROPS) raise_alarm(ALM_FREEFLOW);
        } else {
            s_ff_count = 0;
        }
    }

    uart_printf("%u,%u,%u,%u,%u,%u,%d,%d,%u,%d,%d\r\n",
                millis(), drop_count(), g_ctl.last_interval_ms, g_ctl.inst_flow_x10,
                g_ctl.flow_x10, g_ctl.target_x10, g_ctl.opening, servo_get_angle_x10(),
                g_ctl.delivered_ul, g_ctl.sonar_ml, (int32_t)g_ctl.alarm);
}

void ctl_poll(void)
{
    uint32_t now = millis();

    /* 1. volume: every counted drop adds one drop volume */
    uint32_t dc = drop_count();
    if (dc != s_drops_seen) {
        uint32_t n = dc - s_drops_seen;
        s_drops_seen = dc;
        s_last_drop_ms = now;
        if (g_ctl.active) {
            uint32_t nl = n * g_ctl.drop_nl + s_drop_rem_nl;
            g_ctl.delivered_ul += nl / 1000U;
            s_drop_rem_nl = nl % 1000U;
        }
    }

    /* 2. new intervals -> filter -> flow -> PI */
    uint32_t ticks;
    while (drop_pop_interval(&ticks)) on_interval(ticks);

    /* 3. no drops lately: the real flow is at most one drop per 'since' ms */
    uint32_t ref = (s_last_drop_ms > s_ref_ms) ? s_last_drop_ms : s_ref_ms;
    uint32_t since = now - ref;
    uint32_t exp_ms = ctl_expected_interval_ms();
    if (since > 3000U && since > 2U * g_ctl.last_interval_ms) {
        uint32_t bound = (g_ctl.drop_nl * 36U) / since;
        if (bound < g_ctl.flow_x10) g_ctl.flow_x10 = bound;   /* display decays to 0 */
    }

    if (!g_ctl.active) return;

    if (!g_ctl.paused && g_ctl.alarm == ALM_NONE) {
        /* keep the loop alive between drops so a too-closed valve opens up */
        if (since > (exp_ms * 3U) / 2U && (now - s_last_pi_ms) >= PI_IDLE_PERIOD_MS) {
            run_pi((g_ctl.drop_nl * 36U) / since);
        }

        /* occlusion: no drop for OCC_FACTOR x expected interval (min OCC_MIN_MS) */
        uint32_t occ_ms = exp_ms * OCC_FACTOR;
        if (occ_ms < OCC_MIN_MS) occ_ms = OCC_MIN_MS;
        uint8_t started = (dc - s_drops_at_ref) >= 3U || (now - s_ref_ms) > START_GRACE_MS;
        if (started && since > occ_ms) raise_alarm(ALM_OCCLUSION);

        /* continuous stream through the drip chamber */
        if (drop_beam_blocked_ms() > STREAM_BLOCK_MS) raise_alarm(ALM_FREEFLOW);
    }

    /* while paused the clamp is shut: drops that keep coming = free flow */
    if (g_ctl.paused && g_ctl.alarm == ALM_NONE &&
        (now - s_pause_ms) > 10000U && (dc - s_drops_at_pause) >= 5U + 3U) {
        raise_alarm(ALM_FREEFLOW);
    }

    /* bag volume */
    int32_t left = ctl_remaining_ml();
    if (left <= 0) raise_alarm(ALM_EMPTY);
    if ((uint32_t)(left < 0 ? 0 : left) * 100U < g_ctl.bag_ml * BAG_LOW_PCT) g_ctl.warn |= WARN_BAG_LOW;
    else g_ctl.warn &= (uint8_t)~WARN_BAG_LOW;
}

/* Sonar looks down into the collection jar. The first reading after START
 * is the tare; afterwards  volume = (tare - distance) x jar area.          */
void ctl_sonar_update(int32_t dist_mm)
{
    if (!g_ctl.active || dist_mm <= 0) return;
    if (g_ctl.sonar_base_mm < 0) { g_ctl.sonar_base_mm = dist_mm; return; }
    int32_t level = g_ctl.sonar_base_mm - dist_mm;
    if (level < 0) level = 0;
    const int32_t area_mm2 = (7854 * JAR_DIAMETER_MM * JAR_DIAMETER_MM) / 10000;  /* pi d^2 / 4 */
    g_ctl.sonar_ml = (level * area_mm2) / 1000;

    int32_t counted = (int32_t)(g_ctl.delivered_ul / 1000U);
    int32_t diff = g_ctl.sonar_ml - counted;
    if (diff < 0) diff = -diff;
    int32_t limit = counted / 5;
    if (limit < SONAR_MISMATCH_ML) limit = SONAR_MISMATCH_ML;
    if (counted >= 50 && diff > limit) g_ctl.warn |= WARN_SONAR;
    else g_ctl.warn &= (uint8_t)~WARN_SONAR;
}
