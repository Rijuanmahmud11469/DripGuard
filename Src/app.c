/*
 * app.c  --  User interface (OLED + keypad) and the main application loop.
 *
 * MENU  A: start infusion   B: drop calibration   C: servo calibration   D: PI gains
 * RUN   *: pause   #: resume / acknowledge alarm   A: new rate   C: mute   D: stop
 * Number entry:  digits, * = backspace, # = OK, D = cancel
 */
#include "app.h"
#include "board.h"
#include "oled.h"
#include "keypad.h"
#include "servo.h"
#include "drop_sensor.h"
#include "sensors.h"
#include "control.h"
#include "settings.h"
#include "uart_log.h"
#include "config.h"

typedef enum {
    S_MENU, S_ENTRY, S_DROPSET, S_RUN,
    S_CAL_DROP, S_CAL_RESULT, S_SERVO
} screen_t;

/* what the number-entry screen is collecting */
typedef enum {
    E_RATE, E_BAG, E_NEWRATE, E_CALVOL, E_KP, E_KI
} entry_t;

static screen_t s_scr = S_MENU;
static entry_t  s_entry;
static char     s_num[6];
static uint8_t  s_nlen;

static uint32_t s_rate_x10, s_bag_ml;
static int8_t   s_temp = -127;
static uint8_t  s_hum;
static uint32_t s_mute_until;
static uint32_t s_click_until;

/* drop calibration */
static uint32_t s_cal_n = CAL_DROPS_DEFAULT;
static uint32_t s_cal_start_count;
static uint8_t  s_cal_counting;
static int32_t  s_cal_opening = 400;
static uint32_t s_cal_result_nl;

/* servo calibration */
static int32_t  s_srv_angle = 900;

/* ----------------------------------------------------------------- */
static void beep_click(void) { s_click_until = millis() + 15; }

static void entry_begin(entry_t e)
{
    s_entry = e;
    s_nlen = 0;
    s_num[0] = 0;
    s_scr = S_ENTRY;
}

static uint32_t entry_value(void)
{
    uint32_t v = 0;
    for (uint8_t i = 0; i < s_nlen; i++) v = v * 10U + (uint32_t)(s_num[i] - '0');
    return v;
}

static void entry_done(uint32_t v)
{
    switch (s_entry) {
    case E_RATE:
        if (v < 1 || v > 999) return;
        s_rate_x10 = v * 10U;
        entry_begin(E_BAG);
        break;
    case E_BAG:
        if (v < 5 || v > 3000) return;
        s_bag_ml = v;
        s_scr = S_DROPSET;
        break;
    case E_NEWRATE:
        if (v < 1 || v > 999) return;
        ctl_set_target(v * 10U);
        s_scr = S_RUN;
        break;
    case E_CALVOL:                         /* entered in 0.01 mL steps */
        if (v < 10 || v > 5000) return;
        s_cal_result_nl = (v * 10000U) / s_cal_n;
        s_scr = S_CAL_RESULT;
        break;
    case E_KP:
        if (v > 2000) return;
        g_set.kp_q10 = (int32_t)v;
        entry_begin(E_KI);
        break;
    case E_KI:
        if (v > 2000) return;
        g_set.ki_q10 = (int32_t)v;
        g_pi.kp = g_set.kp_q10;
        g_pi.ki = g_set.ki_q10;
        settings_save();
        s_scr = S_MENU;
        break;
    }
}

static void start_run(uint32_t drop_nl)
{
    ctl_start(s_rate_x10, s_bag_ml, drop_nl);
    s_scr = S_RUN;
}

/* ------------------------------ keys ------------------------------ */
static void on_key(char k)
{
    beep_click();
    switch (s_scr) {
    case S_MENU:
        if (k == 'A') entry_begin(E_RATE);
        else if (k == 'B') { s_cal_counting = 0; s_scr = S_CAL_DROP; valve_set_opening(s_cal_opening); }
        else if (k == 'C') { s_srv_angle = servo_get_angle_x10(); s_scr = S_SERVO; }
        else if (k == 'D') entry_begin(E_KP);
        break;

    case S_ENTRY:
        if (k >= '0' && k <= '9' && s_nlen < 5) { s_num[s_nlen++] = k; s_num[s_nlen] = 0; }
        else if (k == '*' && s_nlen) s_num[--s_nlen] = 0;
        else if (k == '#' && s_nlen) entry_done(entry_value());
        else if (k == 'D') s_scr = (s_entry == E_NEWRATE) ? S_RUN : S_MENU;
        break;

    case S_DROPSET:
        if (k == '1') start_run(DROP_NL_20);
        else if (k == '2') start_run(DROP_NL_60);
        else if (k == '3') start_run(g_set.drop_nl);
        else if (k == 'D') s_scr = S_MENU;
        break;

    case S_RUN:
        if (k == '*') ctl_pause();
        else if (k == '#') { if (g_ctl.alarm != ALM_NONE) ctl_ack_alarm(); else ctl_resume(); }
        else if (k == 'A') entry_begin(E_NEWRATE);
        else if (k == 'C') s_mute_until = millis() + 60000U;
        else if (k == 'D') { ctl_stop(); s_scr = S_MENU; }
        if (!g_ctl.active) s_scr = S_MENU;   /* EMPTY alarm acknowledged */
        break;

    case S_CAL_DROP:
        if (k == '1') s_cal_n = 100;
        else if (k == '2') s_cal_n = 200;
        else if (k == '#') { s_cal_start_count = drop_count(); s_cal_counting = 1;
                             valve_set_opening(s_cal_opening); }
        else if (k == '3' || k == '9') {   /* 3 = more open, 9 = more closed */
            s_cal_opening += (k == '3') ? 50 : -50;
            if (s_cal_opening < 0) s_cal_opening = 0;
            if (s_cal_opening > 1000) s_cal_opening = 1000;
            valve_set_opening(s_cal_opening);
        }
        else if (k == 'D') { s_cal_counting = 0; valve_set_opening(0); s_scr = S_MENU; }
        break;

    case S_CAL_RESULT:
        if (k == '#') { g_set.drop_nl = s_cal_result_nl; settings_save(); s_scr = S_MENU; }
        else if (k == 'D') s_scr = S_MENU;
        break;

    case S_SERVO: {
        int32_t step = 0;
        if (k == '2') step = 10;  else if (k == '8') step = -10;
        else if (k == '3') step = 50; else if (k == '9') step = -50;
        else if (k == '1') step = 2;  else if (k == '7') step = -2;
        if (step) {
            s_srv_angle += step;
            if (s_srv_angle < 0) s_srv_angle = 0;
            if (s_srv_angle > 1800) s_srv_angle = 1800;
            servo_set_angle_x10(s_srv_angle);
            uart_printf("# ANGLE,%u,%d\r\n", millis(), s_srv_angle);
        }
        if (k == 'A') g_set.open_x10 = s_srv_angle;
        if (k == 'B') g_set.closed_x10 = s_srv_angle;
        if (k == '#') { valve_set_points(g_set.open_x10, g_set.closed_x10); settings_save(); }
        if (k == 'D') { valve_set_points(g_set.open_x10, g_set.closed_x10); s_scr = S_MENU; }
        break; }
    }
}

/* ----------------------------- drawing ---------------------------- */
static void fmt_x10(char *b, int n, uint32_t v) { xsprintf(b, n, "%u.%u", v / 10U, v % 10U); }

static void draw(void)
{
    char b[24];
    oled_clear();

    switch (s_scr) {
    case S_MENU:
        oled_text(0, 0, "DripGuard IV control");
        oled_text(0, 2, "A  Start infusion");
        oled_text(0, 3, "B  Drop calibration");
        oled_text(0, 4, "C  Servo calibration");
        oled_text(0, 5, "D  PI gains");
        xsprintf(b, sizeof b, "%u.%u", g_set.drop_nl / 1000U, (g_set.drop_nl % 1000U) / 100U);
        if (s_temp > -100) oled_printf(0, 7, "drop %suL %dC %u%%", b, (int32_t)s_temp, (uint32_t)s_hum);
        else               oled_printf(0, 7, "drop %suL", b);
        break;

    case S_ENTRY: {
        static const char *const title[] = { "Target rate", "Bag volume", "New target rate",
                                             "Measured volume", "Kp (Q10, 1024=1)", "Ki (Q10, 1024=1)" };
        static const char *const unit[]  = { "mL/h", "mL", "mL/h", "x0.01 mL", "", "" };
        oled_text(0, 0, title[s_entry]);
        if (s_entry == E_CALVOL) oled_printf(0, 1, "for %u drops", s_cal_n);
        if (s_entry == E_KP) oled_printf(0, 1, "now %d", g_set.kp_q10);
        if (s_entry == E_KI) oled_printf(0, 1, "now %d", g_set.ki_q10);
        oled_text_big(0, 3, s_nlen ? s_num : "_");
        oled_text(13, 4, unit[s_entry]);
        oled_text(0, 7, "*=del #=OK D=back");
        break; }

    case S_DROPSET:
        oled_text(0, 0, "Drip set / drop size");
        oled_text(0, 2, "1  20 drops/mL");
        oled_text(0, 3, "2  60 drops/mL");
        oled_printf(0, 4, "3  calibrated %u.%u", (10000000U / g_set.drop_nl) / 10U,
                    (10000000U / g_set.drop_nl) % 10U);
        oled_text(0, 7, "D=back");
        break;

    case S_RUN: {
        if (g_ctl.alarm != ALM_NONE) {
            oled_printf(0, 0, "!! %s !!", ctl_alarm_name(g_ctl.alarm));
            oled_invert_row(0);
        } else {
            fmt_x10(b, sizeof b, g_ctl.target_x10);
            oled_printf(0, 0, "%s  T %s", g_ctl.paused ? "PAUSE" : "RUN  ", b);
        }
        fmt_x10(b, sizeof b, g_ctl.flow_x10);
        oled_text_big(0, 2, b);
        oled_text(15, 3, "mL/h");
        int32_t left = ctl_remaining_ml();
        oled_printf(0, 5, "Del %u.%u Left %d", g_ctl.delivered_ul / 1000U,
                    (g_ctl.delivered_ul % 1000U) / 100U, left < 0 ? 0 : left);
        oled_printf(0, 6, "Valve %d%% Ang %d", g_ctl.opening / 10, servo_get_angle_x10() / 10);
        if (g_ctl.alarm != ALM_NONE)            oled_text(0, 7, "#=ack C=mute");
        else if (g_ctl.warn & WARN_BAG_LOW)     oled_text(0, 7, "BAG LOW");
        else if (g_ctl.warn & WARN_SONAR)       oled_printf(0, 7, "VOL CHECK son %d", g_ctl.sonar_ml);
        else if (g_ctl.sonar_ml >= 0)           oled_printf(0, 7, "son %dmL %dC", g_ctl.sonar_ml, (int32_t)s_temp);
        else                                    oled_printf(0, 7, "drop %ums %dC", g_ctl.last_interval_ms, (int32_t)s_temp);
        break; }

    case S_CAL_DROP: {
        uint32_t n = drop_count() - s_cal_start_count;
        oled_text(0, 0, "DROP CALIBRATION");
        if (s_cal_counting) {
            oled_printf(0, 2, "Drops %u / %u", n, s_cal_n);
            if (n >= s_cal_n) {                    /* done: close and ask volume */
                s_cal_counting = 0;
                valve_set_opening(0);
                s_mute_until = 0;
                entry_begin(E_CALVOL);
            }
        } else {
            oled_printf(0, 2, "Count: %u drops", s_cal_n);
            oled_text(0, 3, "1=100  2=200");
        }
        oled_printf(0, 4, "Valve %d%%  3/9 +-", s_cal_opening / 10);
        fmt_x10(b, sizeof b, g_ctl.flow_x10);
        oled_printf(0, 5, "Flow %s mL/h", b);
        oled_text(0, 7, "#=start  D=exit");
        break; }

    case S_CAL_RESULT:
        oled_text(0, 0, "DROP SIZE RESULT");
        oled_printf(0, 2, "%u.%u uL per drop", s_cal_result_nl / 1000U, (s_cal_result_nl % 1000U) / 100U);
        oled_printf(0, 3, "= %u.%u drops/mL", (10000000U / s_cal_result_nl) / 10U,
                    (10000000U / s_cal_result_nl) % 10U);
        oled_text(0, 7, "#=save  D=discard");
        break;

    case S_SERVO:
        oled_text(0, 0, "SERVO CALIBRATION");
        oled_printf(0, 2, "Angle %d.%d deg", s_srv_angle / 10, s_srv_angle % 10);
        fmt_x10(b, sizeof b, g_ctl.flow_x10);
        oled_printf(0, 3, "Flow  %s mL/h", b);
        oled_printf(0, 4, "Open %d Close %d", g_set.open_x10 / 10, g_set.closed_x10 / 10);
        oled_text(0, 5, "2/8:1 3/9:5 1/7:.2");
        oled_text(0, 6, "A=set open B=closed");
        oled_text(0, 7, "#=save D=exit");
        break;
    }
    oled_flush();
}

/* ----------------------------- buzzer ----------------------------- */
static void buzzer_update(uint32_t now)
{
    int on = 0;
    if (now < s_click_until) on = 1;
    if (now >= s_mute_until) {
        if (g_ctl.alarm != ALM_NONE) on = ((now / 250U) & 1U);           /* fast beep */
        else if (g_ctl.active && g_ctl.warn) on = (now % 5000U) < 100U;  /* chirp     */
    }
    buzzer_set(on);
}

/* ------------------------------ main ------------------------------ */
void app_run(void)
{
    settings_load();
    ctl_init();
    g_pi.kp = g_set.kp_q10;
    g_pi.ki = g_set.ki_q10;
    ctl_set_drop_nl(g_set.drop_nl);
    valve_set_points(g_set.open_x10, g_set.closed_x10);
    valve_set_opening(0);                 /* fail-safe: clamp closed until a run starts */
    uart_printf("# DripGuard boot, drop_nl=%u open=%d closed=%d kp=%d ki=%d\r\n",
                g_set.drop_nl, g_set.open_x10, g_set.closed_x10, g_set.kp_q10, g_set.ki_q10);

    uint32_t t_key = 0, t_draw = 0, t_dht = 0, t_sonar = 0;
    for (;;) {
        uint32_t now = millis();
        ctl_poll();

        if (now - t_key >= 10U) { t_key = now; keypad_scan(); }
        char k = keypad_get();
        if (k) on_key(k);

        if (now - t_draw >= 200U) { t_draw = now; draw(); }

        if (now - t_dht >= 2000U) {
            t_dht = now;
            int8_t t; uint8_t h;
            if (dht11_read(&t, &h) == 0) { s_temp = t; s_hum = h; }
        }
        if (g_ctl.active && now - t_sonar >= 1000U) {
            t_sonar = now;
            ctl_sonar_update(sonar_read_mm());
        }
        buzzer_update(now);
    }
}
