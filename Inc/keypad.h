#ifndef KEYPAD_H
#define KEYPAD_H
void keypad_init(void);
void keypad_scan(void);   /* call every 10 ms                          */
char keypad_get(void);    /* returns '0'..'9','A'..'D','*','#' or 0     */
#endif
