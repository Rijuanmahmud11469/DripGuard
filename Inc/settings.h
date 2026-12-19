/*
 * settings.h  --  Calibration values kept in the last 1 KB flash page
 * (0x0800FC00) so they survive power-off on demo day.
 */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdint.h>

typedef struct {
    uint32_t magic;
    uint32_t drop_nl;        /* calibrated drop volume, nanolitres        */
    int32_t  open_x10;       /* servo angle: cam off the tube             */
    int32_t  closed_x10;     /* servo angle: tube fully pinched           */
    int32_t  kp_q10;
    int32_t  ki_q10;
    uint32_t checksum;
} settings_t;

extern settings_t g_set;

void settings_load(void);    /* loads flash copy, or defaults from config.h */
int  settings_save(void);    /* 0 = OK                                       */

#endif
