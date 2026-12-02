#include "column_timer.h"
#include "config.h"
#include "led_output.h"
#include "driver/gptimer.h"

#define TIMER_HZ 10000000

static gptimer_handle_t timer = nullptr;
static volatile uint16_t column = 0;
static volatile bool running = false;

static bool IRAM_ATTR on_alarm(gptimer_handle_t, const gptimer_alarm_event_data_t*, void*) {
  if (!running) return false;
  if (column + 1 < COLUMNS_PER_REV) {
    column = column + 1;
    led_send_column(column);
  }
  return false;
}

void column_timer_begin() {
  gptimer_config_t cfg = {};
  cfg.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  cfg.direction = GPTIMER_COUNT_UP;
  cfg.resolution_hz = TIMER_HZ;
  ESP_ERROR_CHECK(gptimer_new_timer(&cfg, &timer));
  gptimer_event_callbacks_t cbs = {};
  cbs.on_alarm = on_alarm;
  ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer, &cbs, nullptr));
  ESP_ERROR_CHECK(gptimer_enable(timer));
}

void IRAM_ATTR column_timer_sync(uint32_t rev_us) {
  if (!timer || rev_us == 0) return;
  gptimer_alarm_config_t a = {};
  a.alarm_count = (uint64_t)rev_us * (TIMER_HZ / 1000000) / COLUMNS_PER_REV;
  a.reload_count = 0;
  a.flags.auto_reload_on_alarm = 1;
  gptimer_set_raw_count(timer, 0);
  gptimer_set_alarm_action(timer, &a);
  column = 0;
  led_send_column(0);
  if (!running) {
    running = true;
    gptimer_start(timer);
  }
}

void column_timer_stop() {
  if (!running) return;
  running = false;
  gptimer_stop(timer);
}

uint16_t column_timer_current() { return column; }
