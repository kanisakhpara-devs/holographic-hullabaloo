#include "led_output.h"
#include "pins.h"
#include "config.h"
#include "framebuffer.h"
#include "hall_timing.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"

static const int CHAIN_BYTES = 4 + LEDS_PER_CHAIN * 4 + 4;
static const int OUT_BYTES = CHAIN_BYTES * 4;

// bit order not yet checked on hardware: on D0 the first LED byte after the 32 zero bits should read 0xFF.
static spi_device_handle_t spi = nullptr;
static uint8_t* out[2] = {nullptr, nullptr};
static uint32_t spread[256];
static TaskHandle_t task = nullptr;
static volatile bool enabled = false;
static volatile bool busy = false;
static volatile uint32_t late = 0;

struct Chain { uint8_t blade; uint8_t first_row; };
// Checked against pcb/hub and pcb/blade: D0..D3 = blade 1 A, blade 1 B, blade 2 A, blade 2 B.
// Chain A starts mid-blade (row 35) and runs to the top; chain B starts at the tab (row 71) and runs to the middle.
static const Chain chains[CHAINS] = {
  {0, 35},
  {0, 71},
  {1, 35},
  {1, 71},
};

static void make_spread() {
  for (int x = 0; x < 256; x++) {
    uint32_t v = 0;
    for (int j = 0; j < 8; j++)
      if (x & (0x80 >> j)) v |= 1UL << (28 - 4 * j);
    spread[x] = v;
  }
}

static void build(uint16_t col, uint8_t* dst) {
  static uint8_t chain[CHAINS][CHAIN_BYTES];
  const fb_frame_t& fb = fb_front();

  uint32_t rev = hall_rev_us();
  uint32_t col_ns = rev ? rev * 1000 / COLUMNS_PER_REV : TARGET_REV_US * 1000 / COLUMNS_PER_REV;
  static const uint32_t NS_PER_CLOCK_X256 = 256000000000ULL / LED_CLOCK_HZ;

  for (int ch = 0; ch < CHAINS; ch++) {
    uint8_t* p = chain[ch];
    p[0] = p[1] = p[2] = p[3] = 0;
    uint16_t c = (col + chains[ch].blade * (COLUMNS_PER_REV / 2)) % COLUMNS_PER_REV;
    uint16_t n = (c + 1) % COLUMNS_PER_REV;
    for (int k = 0; k < LEDS_PER_CHAIN; k++) {
      uint32_t w = 0;
#if LED_SKEW_FIX
      uint32_t clocks = 32 * (k + 2);
      w = (uint32_t)((uint64_t)clocks * NS_PER_CLOCK_X256 / col_ns);
      if (w > 255) w = 255;
#endif
      int row = chains[ch].first_row - k;
      const uint8_t* a = fb[c][row];
      const uint8_t* b = fb[n][row];
      uint8_t* led = p + 4 + k * 4;
      led[0] = 0xE0 | LED_GLOBAL_BRIGHTNESS;
      led[1] = (uint8_t)((a[2] * (256 - w) + b[2] * w) >> 8);
      led[2] = (uint8_t)((a[1] * (256 - w) + b[1] * w) >> 8);
      led[3] = (uint8_t)((a[0] * (256 - w) + b[0] * w) >> 8);
    }
    uint8_t* e = p + 4 + LEDS_PER_CHAIN * 4;
    e[0] = e[1] = e[2] = e[3] = 0;
  }

  for (int i = 0; i < CHAIN_BYTES; i++) {
    uint32_t v = spread[chain[0][i]] | (spread[chain[1][i]] << 1) | (spread[chain[2][i]] << 2) |
                 (spread[chain[3][i]] << 3);
    dst[i * 4 + 0] = v >> 24;
    dst[i * 4 + 1] = v >> 16;
    dst[i * 4 + 2] = v >> 8;
    dst[i * 4 + 3] = v;
  }
}

static void led_task(void*) {
  int cur = 0;
  int32_t ready_col = -1;
  for (;;) {
    uint32_t v = 0;
    xTaskNotifyWait(0, UINT32_MAX, &v, portMAX_DELAY);
    if (!enabled || v == 0) continue;
    uint16_t col = (uint16_t)(v - 1);
    busy = true;
    if (ready_col != col) build(col, out[cur]);

    spi_transaction_t t = {};
    t.flags = SPI_TRANS_MODE_QIO;
    t.length = OUT_BYTES * 8;
    t.tx_buffer = out[cur];
    if (spi_device_queue_trans(spi, &t, 0) == ESP_OK) {
      uint16_t nxt = (col + 1) % COLUMNS_PER_REV;
      build(nxt, out[cur ^ 1]);
      spi_transaction_t* done;
      spi_device_get_trans_result(spi, &done, portMAX_DELAY);
      cur ^= 1;
      ready_col = nxt;
    } else {
      ready_col = -1;
    }
    busy = false;
  }
}

void led_begin() {
  pinMode(PIN_LED_EN, OUTPUT);
  digitalWrite(PIN_LED_EN, LOW);
  make_spread();

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_LED_D0;
  bus.miso_io_num = PIN_LED_D1;
  bus.quadwp_io_num = PIN_LED_D2;
  bus.quadhd_io_num = PIN_LED_D3;
  bus.sclk_io_num = PIN_LED_CLK;
  bus.max_transfer_sz = OUT_BYTES;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

  spi_device_interface_config_t dev = {};
  dev.mode = 0;
  dev.clock_speed_hz = LED_CLOCK_HZ;
  dev.spics_io_num = -1;
  dev.queue_size = 2;
  dev.flags = SPI_DEVICE_HALFDUPLEX;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));

  for (int i = 0; i < 2; i++) {
    out[i] = (uint8_t*)heap_caps_malloc(OUT_BYTES, MALLOC_CAP_DMA);
    memset(out[i], 0, OUT_BYTES);
  }
  xTaskCreatePinnedToCore(led_task, "leds", 4096, nullptr, configMAX_PRIORITIES - 2, &task, 1);
}

void led_power(bool on) {
  if (on == enabled) return;
  if (on) {
    digitalWrite(PIN_LED_EN, HIGH);
    delay(2);
    enabled = true;
  } else {
    enabled = false;
    for (int i = 0; i < 5 && busy; i++) delay(1);
    digitalWrite(PIN_LED_EN, LOW);
  }
}

void IRAM_ATTR led_send_column(uint16_t column) {
  if (!task || !enabled) return;
  if (busy) late = late + 1;
  BaseType_t woken = pdFALSE;
  xTaskNotifyFromISR(task, (uint32_t)column + 1, eSetValueWithOverwrite, &woken);
  if (woken) portYIELD_FROM_ISR();
}

uint32_t led_late_columns() { return late; }
