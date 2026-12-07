#pragma once
#define COLUMNS_PER_REV   200
#define LEDS_PER_CHAIN     36
#define CHAINS              4
#define ROWS               72
#define TARGET_REV_US   40000
#define LED_CLOCK_HZ 12000000
#define LED_CURRENT_CAP_MA 800
#define HEARTBEAT_TIMEOUT_MS 1000

#define LED_MA_PER_CHANNEL 18
#define LED_IDLE_MA         1

#define BLINK_MIN_MS      2500
#define BLINK_MAX_MS      6000
#define BLINK_LEN_MS       120
#define GLANCE_MIN_MS     6000
#define GLANCE_MAX_MS    14000
#define GLANCE_HOLD_MIN_MS 600
#define GLANCE_HOLD_MAX_MS 1500
#define GLANCE_MAX_COLS      3
#define SLEEP_AFTER_MS   120000
#define DARK_AFTER_MS    600000
#define SLEEP_DIM_PCT        30

#define HALL_MIN_REV_US  10000
#define HALL_SHOW_REV_US 80000
#define HALL_GOOD_REVS       4

#define LED_GLOBAL_BRIGHTNESS 31
#define LED_SKEW_FIX          1
