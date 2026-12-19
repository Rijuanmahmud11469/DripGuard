/* Host simulation: real control.c + C twins of the asm + a plant model */
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>
#include "control.h"
#include "drop_sensor.h"

/* ---- C twins of control_asm.s (verified equal by asm_model.py) ---- */
uint32_t ma_update_asm(ma_t *m, uint32_t x){
  uint32_t old = (m->count < m->len) ? 0 : m->buf[m->idx];
  m->sum = m->sum - old + x; m->buf[m->idx] = x;
  m->idx = (m->idx + 1 >= m->len) ? 0 : m->idx + 1;
  if (m->count < m->len) m->count++;
  return m->sum / m->count; }
int32_t pi_step_asm(pi_t *s, int32_t e){
  int32_t p = s->kp*e, it = s->integ + s->ki*e;
  if (it < (s->out_min<<10)) it = s->out_min<<10;
  if (it > (s->out_max<<10)) it = s->out_max<<10;
  int32_t u = (p+it)>>10;
  if (u > s->out_max){ u = s->out_max; if (e<=0) s->integ=it; }
  else if (u < s->out_min){ u = s->out_min; if (e>=0) s->integ=it; }
  else s->integ = it;
  return u; }

/* ---- stubs for hardware ---- */
static uint32_t now_ms, ticks_now;      /* ticks 0.1 ms */
static uint32_t q[64], qh, qt, count, last_t; static int have_last;
static int32_t opening_cmd;
uint32_t millis(void){ return now_ms; }
uint32_t drop_now_ticks(void){ return ticks_now; }
int drop_pop_interval(uint32_t *t){ if(qt==qh) return 0; *t=q[qt]; qt=(qt+1)%64; return 1; }
uint32_t drop_count(void){ return count; }
void drop_reset_count(void){ count=0; }
uint32_t drop_ms_since_last(void){ return (ticks_now-last_t)/10; }
static int blocked;
uint32_t drop_beam_blocked_ms(void){ return blocked ? 1000 : 0; }
uint32_t drop_last_pulse_ms10(void){ return 30; }
uint8_t drop_idle_level(void){ return 1; }
uint8_t drop_has_last(void){ return have_last; }
void valve_set_opening(int32_t p){ if(p<0)p=0; if(p>1000)p=1000; opening_cmd=p; }
int32_t valve_get_opening(void){ return opening_cmd; }
int32_t servo_get_angle_x10(void){ return 0; }
static FILE *g_logf;
void uart_printf(const char *fmt, ...){ if(!g_logf) return; va_list ap; va_start(ap,fmt); vfprintf(g_logf,fmt,ap); va_end(ap); }

static void push_drop(void){
  if (have_last && ticks_now - last_t < 600) return;          /* blanking */
  if (have_last){ q[qh]=ticks_now-last_t; qh=(qh+1)%64; }
  last_t=ticks_now; have_last=1; count++; }

/* ---- plant: gravity flow through a pinch cam ---- */
static double plant_flow(double t, double p, double head, double creep, int mode){
  if (mode==1) return 0;                      /* occlusion */
  if (mode==2) p = 1000;                      /* tube slipped out of the cam */
  double pe = p - creep;                      /* tubing creep: same angle, less flow */
  double g = pe <= 100 ? 0 : pow((pe-100)/900.0, 1.6);
  if (g>1) g=1;
  return 1100.0*sqrt(head/0.8)*g;             /* mL/h */
}

typedef struct { const char *name; double T; int fault_mode; double fault_t;
                 double head2_t; uint32_t bag; uint32_t tgt2; double tgt2_t; } scen_t;

static void run(scen_t sc, uint32_t target){
  now_ms=ticks_now=0; qh=qt=count=0; have_last=0; last_t=0; blocked=0;
  srand(7); ctl_init(); if(getenv("KP")) g_pi.kp=atoi(getenv("KP")); if(getenv("KI")) g_pi.ki=atoi(getenv("KI")); ctl_start(target*10, sc.bag, 50000);
  double vol_ul=0, actual_ul=0, drop_ul=50.0*(1+((rand()%100)-50)/2000.0);
  double err_sum=0; int err_n=0; double t_alarm=-1; double settle=-1;
  double win_start=0, win_vol=0, v300=-1, t300=0;
  for (uint32_t step=0; step < (uint32_t)(sc.T*1000); step++){
    double t = step/1000.0;
    double head = (sc.head2_t>0 && t>sc.head2_t) ? 0.5 : 0.8;
    double creep = 80.0*fmin(t/1200.0,1.0);
    int mode = (sc.fault_mode && t>sc.fault_t) ? sc.fault_mode : 0;
    if (sc.tgt2 && t>=sc.tgt2_t && g_ctl.target_x10!=sc.tgt2*10) ctl_set_target(sc.tgt2*10);
    static double actual_p=0; if (step==0) actual_p=opening_cmd;
    double db = getenv("DB") ? atof(getenv("DB")) : 0;       /* servo dead-band, permille */
    if (fabs(opening_cmd-actual_p) > db) actual_p = opening_cmd;
    double f = plant_flow(t, actual_p, head, creep, mode) * (1+0.02*sin(t/7.0));
    vol_ul += f*1000.0/3600.0/1000.0;          /* uL in 1 ms */
    if (vol_ul >= drop_ul){ vol_ul-=drop_ul; actual_ul+=drop_ul; push_drop();
       drop_ul = 50.0*(1+((rand()%100)-50)/2000.0); }
    now_ms=step; ticks_now=step*10;
    ctl_poll();
    if (g_ctl.alarm && t_alarm<0) t_alarm=t;
    if (v300<0 && t>=(sc.tgt2? sc.tgt2_t+300 : 300)){ v300=actual_ul; t300=t; }
    if (t>=win_start+60){ double avg=(actual_ul-win_vol)/1000.0*60.0; /* mL/h over the last minute */
       if (getenv("VERBOSE")) printf("  t=%4.0fs  true %6.1f mL/h  shown %5.1f  valve %4d%%\n",t,avg,g_ctl.flow_x10/10.0,opening_cmd/10);
       double tg=g_ctl.target_x10/10.0;
       if (settle<0 && fabs(avg-tg)/tg<0.05) settle=t;
       if (t>300){ err_sum+=fabs(avg-tg)/tg*100; err_n++; }
       win_start=t; win_vol=actual_ul; }
  }
  double vt = (actual_ul-v300)/1000.0/((sc.T-t300)/3600.0);
  printf("%-28s avg after settle %6.1f mL/h (target %u) err %+.2f%% | alarm=%-10s at %6.1fs | mean |1-min err| %.2f%% | first within 5%% at %.0fs | counted %.1f mL vs true %.1f mL\n",
    sc.name, vt, g_ctl.target_x10/10, (vt-g_ctl.target_x10/10.0)/(g_ctl.target_x10/10.0)*100, g_ctl.alarm?ctl_alarm_name(g_ctl.alarm):"none", t_alarm, err_n?err_sum/err_n:0, settle,
    g_ctl.delivered_ul/1000.0, actual_ul/1000.0);
}

int main(void){
  g_logf=fopen("sim_log.csv","w");
  scen_t normal={"normal 120 mL/h + bag lowered",1800,0,0,900,1000,0,0};
  run(normal,120);
  fclose(g_logf); g_logf=0;
  scen_t tc={"target change 120->200",1800,0,0,0,1000,200,600}; run(tc,120);
  scen_t occ={"occlusion at 300 s",600,1,300,0,1000,0,0}; run(occ,120);
  scen_t ff={"tube slips out at 300 s",600,2,300,0,1000,0,0}; run(ff,120);
  scen_t em={"bag 20 mL -> empty",900,0,0,0,20,0,0}; run(em,120);
  scen_t lo={"low rate 30 mL/h",2400,0,0,0,1000,0,0}; run(lo,30);
  scen_t hi={"high rate 300 mL/h",1800,0,0,900,1000,0,0}; run(hi,300);
  scen_t dn={"target change 200->60",1800,0,0,0,1000,60,600}; run(dn,200);
  return 0; }
