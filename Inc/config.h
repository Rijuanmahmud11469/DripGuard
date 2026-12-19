/*
 * config.h  --  Every number you might need to change lives here.
 * DripGuard: closed-loop gravity IV infusion regulator (CSE331)
 */
#ifndef CONFIG_H
#define CONFIG_H

/* =====================================================================
 * 1. BUILD MODE
 *    0 = full DripGuard application
 *    1 = drop-sensor test   (count, interval, pulse width, idle level)
 *    2 = keypad test        (shows each key pressed)
 *    3 = servo test         (2/8 = +/-1 deg, 3/9 = +/-5 deg, * = sweep)
 *    4 = sonar + DHT11 test
 *   5 = buzzer + status LED test
 * Flash mode 1..4 one by one on Day 1, then set back to 0.
 * ===================================================================== */
#define TEST_MODE            0

/* =====================================================================
 * 2. DISPLAY
 * ===================================================================== */
#define OLED_I2C_ADDR        0x3C   /* 7-bit address (0x78 when written as 8-bit) */
#define OLED_SH1106          0      /* 1 if your module is a 1.3" SH1106          */
#define I2C_USE_SOFTWARE     0      /* 1 = bit-banged I2C on PB6/PB7 (fallback)   */
#define I2C_FAST_MODE        0      /* 1 = 400 kHz, 0 = 100 kHz (safer first bring-up) */

/* =====================================================================
 * 3. DROP SENSOR
 * ===================================================================== */
#define DROP_BLANK_MS        60     /* ignore edges closer than this to the last drop  */
#define STREAM_BLOCK_MS      400    /* beam blocked longer than this = continuous stream */
#define MA_LEN               4      /* moving-average length (drop intervals), 1..8     */

/* Default drop volume in nanolitres (nL) per drop.
 *   20 gtt/mL -> 50000 nL,   15 gtt/mL -> 66667 nL,   60 gtt/mL -> 16667 nL
 * Drop calibration (menu B) replaces this with the measured value.            */
#define DROP_NL_20           50000UL
#define DROP_NL_60           16667UL
#define CAL_DROPS_DEFAULT    100

/* =====================================================================
 * 4. SERVO / PINCH CAM
 *    Angles are in 0.1 degree units (900 = 90.0 deg).
 *    SERVO_OPEN_X10  : angle where the cam just stops touching the tube
 *    SERVO_CLOSED_X10: angle where the flow just stops completely
 *    Find both on Day 2 with menu C (or test mode 3) and type them here,
 *    or save them from menu C (they are stored in flash).
 * ===================================================================== */
#define SERVO_MIN_US         500    /* pulse width at 0 deg   (SG90: 500..600)  */
#define SERVO_MAX_US         2400   /* pulse width at 180 deg (SG90: 2300..2500) */
#define SERVO_OPEN_X10       300    /* 30.0 deg  -- placeholder, calibrate!     */
#define SERVO_CLOSED_X10     1500   /* 150.0 deg -- placeholder, calibrate!     */

/* =====================================================================
 * 5. PI CONTROLLER (gains are Q10 fixed point: 1024 = 1.0)
 *    error unit : permille of target (+100 = 10 % too slow)
 *    output unit: valve opening 0..1000 permille
 *    Defaults KP=40, KI=20 (simulated: within 1% at 30-300 mL/h); tune (see the build guide).
 * ===================================================================== */
#define PI_KP_Q10            40
#define PI_KI_Q10            20
#define PI_START_OPENING     250    /* valve opening at start (permille); low = no bolus */
#define PI_IDLE_PERIOD_MS    1000   /* run PI this often while no drops arrive */

/* =====================================================================
 * 6. ALARMS
 * ===================================================================== */
#define OCC_FACTOR           4      /* no drop for OCC_FACTOR x expected interval ... */
#define OCC_MIN_MS           15000  /* ... and at least this long -> OCCLUSION      */
#define START_GRACE_MS       60000  /* no occlusion alarm in the first minute       */
#define FREEFLOW_PCT         150    /* flow > 150% of target ...                     */
#define FREEFLOW_DROPS       5      /* ... for this many drops, valve <= 5% for 10 s */
#define FREEFLOW_HARD_PCT    200    /* flow > 200% for FREEFLOW_DROPS after settling */
#define BAG_LOW_PCT          10     /* warn when remaining < 10% of bag volume       */
#define SONAR_MISMATCH_ML    30     /* warn if sonar and drop volume differ by more  */

/* =====================================================================
 * 7. SONAR CROSS-CHECK (collection jar)
 * ===================================================================== */
#define JAR_DIAMETER_MM      110    /* inside diameter of the collection jar */

/* =====================================================================
 * 8. BUZZER
 * ===================================================================== */
#define BUZZER_ACTIVE_LOW    0      /* 1 for 3-pin buzzer modules with PNP transistor */

/* =====================================================================
 * 9. UART LOG (USART1 TX = PA9, 115200 8N1). Set 0 to disable.
 * ===================================================================== */
#define UART_LOG             1

#endif /* CONFIG_H */
