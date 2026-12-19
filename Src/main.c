/*
 * main.c  --  DripGuard: closed-loop gravity IV infusion regulator
 * CSE331 / CSE331L, North South University
 *
 * Target : STM32F103C8T6 "Blue Pill", bare-metal (no HAL), C + ARM assembly
 * Build  : STM32CubeIDE "Empty" project, or the Makefile in standalone/
 *
 * Set TEST_MODE in Inc/config.h:
 *   0 = full application, 1 = drop sensor, 2 = keypad, 3 = servo, 4 = sonar + DHT11, 5 = buzzer
 */
#include "board.h"
#include "oled.h"
#include "keypad.h"
#include "servo.h"
#include "drop_sensor.h"
#include "sensors.h"
#include "uart_log.h"
#include "control.h"
#include "settings.h"
#include "app.h"
#include "config.h"

/* Some startup files call SystemInit() before main; ours does nothing
 * because board_init() sets the clocks. Weak so it never clashes. */
__attribute__((weak)) void SystemInit(void) { }

int main(void)
{
    board_init();
    uart_init();

    int oled_ok = (oled_init() == 0);
    if (!oled_ok) {                    /* no display: 10 fast blinks, then carry on */
        for (int i = 0; i < 20; i++) { led_toggle(); delay_ms(50); }
    }
    oled_clear();
    oled_text(0, 0, "DripGuard v1.0");
    oled_text(0, 2, g_clock_on_hse ? "Clock 72MHz HSE" : "Clock 64MHz HSI !");
    oled_printf(0, 3, "Mode %d", TEST_MODE);
    oled_flush();
    uart_printf("\r\n# DripGuard v1.0, mode %d, clk %u, oled %s\r\n",
                TEST_MODE, g_sysclk_hz, oled_ok ? "ok" : "FAIL");

    keypad_init();
    servo_init();
    sonar_init();
    dht11_init();
    drop_init();                       /* learns sensor idle level: keep chamber still */
    oled_printf(0, 4, "Sensor idle = %d", drop_idle_level());
    oled_flush();
    delay_ms(800);

#if TEST_MODE == 0
    app_run();
#else
    test_run(TEST_MODE);
#endif
    for (;;) { }
}

/* ======================= bring-up test modes ======================= */
void test_run(int mode)
{
    char hist[22] = { 0 };
    int32_t angle = 900;
    int sweep = 0, dir = 10;
    uint32_t t_key = 0, t_draw = 0, t_slow = 0, t_buzz = 0;
    int32_t dist = -1; int8_t temp = 0; uint8_t hum = 0;
    int dht_ok = 0, dht_err = 0;

    settings_load();
    ctl_init();
    ctl_set_drop_nl(DROP_NL_20);
    if (mode == 3) servo_set_angle_x10(angle);

    for (;;) {
        uint32_t now = millis();
        ctl_poll();                                  /* flow from drop intervals */

        if (now - t_key >= 10U) { t_key = now; keypad_scan(); }
        char k = keypad_get();

        if (mode == 1 && k == '#') drop_reset_count();
        if (mode == 2 && k) {                        /* shift key into history */
            for (int i = 0; i < 19; i++) hist[i] = hist[i + 1];
            hist[19] = k; hist[20] = 0;
            uart_printf("key %c\r\n", k);
        }
        if (mode == 3 && k) {
            switch (k) {
            case '2': angle += 10; break;
            case '8': angle -= 10; break;
            case '3': angle += 50; break;
            case '9': angle -= 50; break;
            case '0': angle = 900; break;
            case '*': sweep = !sweep; break;
            default: break;
            }
            if (angle < 0) angle = 0;
            if (angle > 1800) angle = 1800;
            servo_set_angle_x10(angle);
        }
        if (mode == 3 && sweep && now - t_slow >= 30U) {
            t_slow = now;
            angle += dir;
            if (angle >= 1800 || angle <= 0) dir = -dir;
            servo_set_angle_x10(angle);
        }
        if (mode == 4 && now - t_slow >= 1000U) {
            t_slow = now;
            dist = sonar_read_mm();
            if (dht11_read(&temp, &hum) == 0) dht_ok++; else dht_err++;
            uart_printf("dist_mm=%d temp=%d hum=%u ok=%d err=%d\r\n",
                        dist, (int32_t)temp, (uint32_t)hum, dht_ok, dht_err);
        }
        if (mode == 5 && now - t_buzz >= 1000U) {
            t_buzz = now;
            buzzer_set(1);
            led_toggle();
            delay_ms(100);
            buzzer_set(0);
        }

        if (now - t_draw < 150U) continue;
        t_draw = now;
        oled_clear();
        switch (mode) {
        case 1: {
            uint32_t f = g_ctl.flow_x10;
            oled_text(0, 0, "TEST 1: DROP SENSOR");
            oled_printf(0, 2, "Drops    %u", drop_count());
            oled_printf(0, 3, "Interval %u ms", g_ctl.last_interval_ms);
            oled_printf(0, 4, "Flow@20  %u.%u mL/h", f / 10U, f % 10U);
            oled_printf(0, 5, "Pulse    %u.%u ms", drop_last_pulse_ms10() / 10U, drop_last_pulse_ms10() % 10U);
            oled_printf(0, 6, "Pin %u idle %u blk %u", gpio_read(GPIOA, 0), drop_idle_level(),
                        drop_beam_blocked_ms());
            oled_text(0, 7, "#=reset count");
            break; }
        case 2:
            oled_text(0, 0, "TEST 2: KEYPAD");
            oled_text(0, 2, "Press every key:");
            oled_text(0, 4, hist);
            oled_text(0, 6, "1 2 3 A / 4 5 6 B");
            oled_text(0, 7, "7 8 9 C / * 0 # D");
            break;
        case 3:
            oled_text(0, 0, "TEST 3: SERVO");
            oled_printf(0, 2, "Angle %d.%d deg", angle / 10, angle % 10);
            oled_printf(0, 3, "Pulse %d us", SERVO_MIN_US + (angle * (SERVO_MAX_US - SERVO_MIN_US)) / 1800);
            oled_printf(0, 4, "Flow  %u.%u mL/h", g_ctl.flow_x10 / 10U, g_ctl.flow_x10 % 10U);
            oled_text(0, 5, sweep ? "SWEEPING (*=stop)" : "");
            oled_text(0, 6, "2/8 +-1  3/9 +-5");
            oled_text(0, 7, "0=90deg  *=sweep");
            break;
        case 4:
            oled_text(0, 0, "TEST 4: SONAR + DHT");
            if (dist >= 0) oled_printf(0, 2, "Distance %d mm", dist);
            else           oled_text(0, 2, "Distance  timeout");
            oled_printf(0, 4, "Temp %d C  Hum %u%%", (int32_t)temp, (uint32_t)hum);
            oled_printf(0, 5, "DHT ok %d err %d", dht_ok, dht_err);
            break;
        case 5:
            oled_text(0, 0, "TEST 5: BUZZER");
            oled_text(0, 2, "Beep every second");
            oled_text(0, 4, "LED blinks too");
            oled_text(0, 7, "PB13 output test");
            break;
        }
        oled_flush();
    }
}
