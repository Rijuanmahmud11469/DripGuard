FLASH THESE IN ORDER — DISCONNECT POWER BEFORE CHANGING WIRES

01_OLED_Keypad.hex       OLED + 4x4 keypad; test all keys
02_IR_Drop_Sensor.hex    Add IR sensor; compare 50 drops by eye and on screen
03_Servo_PWM.hex         Add SG90 and external 5 V; test with NO tube/cam load
04_Sonar_DHT11.hex       Add HC-SR04 and DHT11; use ECHO divider and DHT pull-up
05_Buzzer_LED.hex        Add NPN buzzer driver and active buzzer
06_Full_DripGuard.hex    Full app; only use after calibration and individual tests

Matching .bin files are included. Prefer .hex files for STM32CubeProgrammer.
The HEX files were built with Clang/LLD for Cortex-M3 from the included sources.
