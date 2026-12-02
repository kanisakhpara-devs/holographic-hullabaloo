#include "hall_timing.h"
#include "pins.h"
#include "config.h"
#include "framebuffer.h"
#include "column_timer.h"
#include "driver/mcpwm_cap.h"
#include "driver/gpio.h"

static mcpwm_cap_timer_handle_t cap_timer = nullptr;
static mcpwm_cap_channel_handle_t cap_chan = nullptr;
static uint32_t ticks_per_us = 80;

static volatile uint32_t last_cap = 0;
static volatile bool have_last = false;
static volatile uint32_t last_pulse_us = 0;
static volatile uint32_t revs[4] = {0, 0, 0, 0};
static volatile uint8_t rev_i = 0;
static volatile uint8_t good_revs = 0;
static volatile uint32_t avg_us = 0;
static volatile uint32_t pulses = 0;

static bool IRAM_ATTR on_capture(mcpwm_cap_channel_handle_t, const mcpwm_capture_event_data_t* e, void*) {
  uint32_t now_us = (uint32_t)esp_timer_get_time();
  if (!have_last) {
    last_cap = e->cap_value;
    have_last = true;
    last_pulse_us = now_us;
    return false;
  }
  uint32_t rev = (e->cap_value - last_cap) / ticks_per_us;
  uint32_t min_rev = avg_us ? avg_us / 2 : HALL_MIN_REV_US;
  if (rev < HALL_MIN_REV_US || rev < min_rev) return false;

  last_cap = e->cap_value;
  last_pulse_us = now_us;
  pulses = pulses + 1;
  if (avg_us && rev > avg_us * 2) good_revs = 0;
  revs[rev_i] = rev;
  rev_i = (rev_i + 1) & 3;
  if (good_revs < 255) good_revs = good_revs + 1;
  uint8_t n = good_revs < 4 ? good_revs : 4;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < n; i++) sum += revs[(rev_i - 1 - i) & 3];
  avg_us = sum / n;

  fb_swap();
  if (good_revs >= HALL_GOOD_REVS && avg_us < HALL_SHOW_REV_US) column_timer_sync(avg_us);
  return false;
}

void hall_begin() {
  mcpwm_capture_timer_config_t tcfg = {};
  tcfg.group_id = 0;
  tcfg.clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT;
  ESP_ERROR_CHECK(mcpwm_new_capture_timer(&tcfg, &cap_timer));
  uint32_t res = 0;
  if (mcpwm_capture_timer_get_resolution(cap_timer, &res) == ESP_OK && res >= 1000000) ticks_per_us = res / 1000000;

  mcpwm_capture_channel_config_t ccfg = {};
  ccfg.gpio_num = PIN_HALL;
  ccfg.prescale = 1;
  ccfg.flags.neg_edge = 1;
  ccfg.flags.pos_edge = 0;
  ESP_ERROR_CHECK(mcpwm_new_capture_channel(cap_timer, &ccfg, &cap_chan));
  gpio_pullup_en((gpio_num_t)PIN_HALL);

  mcpwm_capture_event_callbacks_t cbs = {};
  cbs.on_cap = on_capture;
  ESP_ERROR_CHECK(mcpwm_capture_channel_register_event_callbacks(cap_chan, &cbs, nullptr));
  ESP_ERROR_CHECK(mcpwm_capture_channel_enable(cap_chan));
  ESP_ERROR_CHECK(mcpwm_capture_timer_enable(cap_timer));
  ESP_ERROR_CHECK(mcpwm_capture_timer_start(cap_timer));
}

uint32_t hall_rev_us() {
  return avg_us;
}

bool hall_spinning() {
  uint32_t avg = avg_us;
  if (!have_last || avg == 0) return false;
  uint32_t since = (uint32_t)esp_timer_get_time() - last_pulse_us;
  if (since > avg * 2 || since > HALL_SHOW_REV_US * 2) {
    good_revs = 0;
    avg_us = 0;
    column_timer_stop();
    return false;
  }
  return good_revs >= HALL_GOOD_REVS && avg < HALL_SHOW_REV_US;
}

uint32_t hall_pulses() { return pulses; }
