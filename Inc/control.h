/*
 * control.h  --  Flow measurement, PI control, volume tracking and alarms.
 *
 * Units used everywhere:
 *   flow, target ... 0.1 mL/h   (1200 = 120.0 mL/h)
 *   drop volume  ... nL         (50000 = 50 uL = 20 drops/mL)
 *   valve        ... permille   (0 = pinched shut, 1000 = fully open)
 *   PI error     ... permille of the target (+100 = flow 10 % below target)
 *
 * Flow from one drop interval (TIM2 ticks of 0.1 ms):
 *   flow[mL/h] = drop[mL] * 3600 / interval[s]
 *   flow_x10   = drop_nl * 1e-6 * 3600 * 10 / (ticks / 10000) = drop_nl * 360 / ticks
 */
#ifndef CONTROL_H
#define CONTROL_H
#include <stdint.h>

/* ---- structures shared with control_asm.s (offsets must match!) ---- */
typedef struct {
    uint32_t sum;       /* +0  */
    uint32_t idx;       /* +4  */
    uint32_t count;     /* +8  */
    uint32_t len;       /* +12 */
    uint32_t buf[8];    /* +16 */
} ma_t;

typedef struct {
    int32_t kp;         /* +0  Q10 */
    int32_t ki;         /* +4  Q10 */
    int32_t integ;      /* +8  Q10 */
    int32_t out_min;    /* +12 */
    int32_t out_max;    /* +16 */
} pi_t;

uint32_t ma_update_asm(ma_t *m, uint32_t sample);
int32_t  pi_step_asm(pi_t *s, int32_t error);

typedef enum { ALM_NONE = 0, ALM_OCCLUSION, ALM_FREEFLOW, ALM_EMPTY } alarm_t;
#define WARN_BAG_LOW  0x01
#define WARN_SONAR    0x02

typedef struct {
    /* run settings */
    uint32_t target_x10;
    uint32_t bag_ml;
    uint32_t drop_nl;
    /* state */
    uint8_t  active;          /* an infusion run exists (running or paused) */
    uint8_t  paused;
    alarm_t  alarm;
    uint8_t  warn;
    /* measurements */
    uint32_t flow_x10;        /* moving-average flow                   */
    uint32_t inst_flow_x10;   /* flow from the latest interval only    */
    uint32_t last_interval_ms;
    uint32_t delivered_ul;    /* counted volume, microlitres            */
    int32_t  opening;         /* valve command, permille               */
    int32_t  sonar_ml;        /* -1 = no reading                        */
    int32_t  sonar_base_mm;   /* jar distance at start (tare)           */
} ctl_t;

extern ctl_t g_ctl;
extern pi_t  g_pi;

void     ctl_init(void);
void     ctl_start(uint32_t target_x10, uint32_t bag_ml, uint32_t drop_nl);
void     ctl_set_target(uint32_t target_x10);
void     ctl_pause(void);
void     ctl_resume(void);
void     ctl_stop(void);
void     ctl_ack_alarm(void);
void     ctl_poll(void);                 /* call continuously from main loop */
void     ctl_sonar_update(int32_t dist_mm);
void     ctl_set_drop_nl(uint32_t nl);   /* drop size used for flow display  */
int32_t  ctl_remaining_ml(void);
uint32_t ctl_expected_interval_ms(void);
const char *ctl_alarm_name(alarm_t a);

#endif
