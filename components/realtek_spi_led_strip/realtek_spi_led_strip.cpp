#include "realtek_spi_led_strip.h"
#include "encoding.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
extern "C" {
#include "PinNames.h"
}

#ifndef DBG_SSI_ERR
// AmebaZ2 diag.h omits this macro when CONFIG_DEBUG_LOG is zero.
extern "C" __attribute__((weak)) void DBG_SSI_ERR(const char *format, ...) {
  va_list args;
  va_start(args, format);
  esphome::esp_log_vprintf_(ESPHOME_LOG_LEVEL_ERROR, "realtek_spi_led_strip", __LINE__, format, args);
  va_end(args);
}
#endif

namespace esphome::realtek_spi_led_strip {
static const char *const TAG = "realtek_spi_led_strip";
RealtekSPILEDStrip::RealtekSPILEDStrip(uint16_t count) : count_(count) {
  RAMAllocator<uint8_t> allocator;
  pixels_ = allocator.allocate(count * 3);
  effects_ = allocator.allocate(count);
  encoded_ = allocator.allocate(count * 24);
  if (pixels_) memset(pixels_, 0, count * 3);
  if (effects_) memset(effects_, 0, count);
}
void RealtekSPILEDStrip::setup() {
  if (count_ == 0 || count_ > MAX_LEDS) {
    ESP_LOGE(TAG, "LED count must be between 1 and %u", MAX_LEDS);
    mark_failed();
    return;
  }
  if (data_pin_ == 0xFF || clock_pin_ == 0xFF || miso_pin_ == 0xFF || cs_pin_ == 0xFF) {
    ESP_LOGE(TAG, "All four SPI0 pins must be configured");
    mark_failed();
    return;
  }
  if (!pixels_ || !effects_ || !encoded_) {
    ESP_LOGE(TAG, "LED buffer allocation failed");
    mark_failed();
    return;
  }
  if (reinterpret_cast<uintptr_t>(encoded_) % 4 != 0) {
    ESP_LOGE(TAG, "SPI DMA buffer must be four-byte aligned");
    mark_failed();
    return;
  }
  color_accessor_ = light::CorrectedBufferColorAccessor(pixels_, effects_, {r_, g_, b_}, &correction_);
  accessor_ = &color_accessor_;
  spi_init(&spi_, static_cast<PinName>(data_pin_), static_cast<PinName>(miso_pin_),
           static_cast<PinName>(clock_pin_), static_cast<PinName>(cs_pin_));
  // spi_init has no return value; missing callbacks identify its early error return.
  if (spi_.hal_ssi_adaptor.tx_done_callback == nullptr) {
    ESP_LOGE(TAG, "SPI0 initialization failed");
    mark_failed();
    return;
  }
  initialized_ = true;
  spi_format(&spi_, bits_, 0, 0);
  spi_frequency(&spi_, hz_);
  delayMicroseconds(reset_us_);
}
void RealtekSPILEDStrip::dump_config() {
  ESP_LOGCONFIG(TAG, "Realtek SPI LED strip: %u RGB LEDs (SPI0)", count_);
  ESP_LOGCONFIG(TAG, "  Data: PA%u, clock: PA%u, MISO: PA%u, CS: PA%u",
                data_pin_, clock_pin_, miso_pin_, cs_pin_);
  ESP_LOGCONFIG(TAG, "  Requested clock: %u Hz, %u bits, symbols %02X/%02X, reset %u us", hz_, bits_, zero_, one_, reset_us_);
}
void RealtekSPILEDStrip::on_shutdown() {
  if (initialized_) { spi_free(&spi_); initialized_ = false; }
}
light::LightTraits RealtekSPILEDStrip::get_traits() {
  light::LightTraits traits;
  traits.set_supported_color_modes({light::ColorMode::RGB});
  return traits;
}
void RealtekSPILEDStrip::clear_effect_data() {
  if (effects_) memset(effects_, 0, count_);
}
void RealtekSPILEDStrip::write_state(light::LightState *state) {
  if (is_failed() || !initialized_) return;
  // Native power-supply handling must enable and settle the rail before the
  // first frame is sent. Requesting it after DMA loses that frame when off.
  mark_shown_();
  encode(pixels_, count_ * 3, zero_, one_, encoded_);
  if (spi_master_write_stream_dma(&spi_, reinterpret_cast<char *>(encoded_), count_ * 24) != HAL_OK) {
    ESP_LOGE(TAG, "SPI DMA start failed");
    on_shutdown();
    mark_failed();
    return;
  }
  // DMA completion alone does not mean the last bit has left the SPI FIFO.
  const uint32_t start = millis();
  const uint32_t timeout = 20 + (count_ * 24U * bits_ * 1000U / hz_);
  while ((spi_.state & SPI_STATE_TX_BUSY) || spi_busy(&spi_)) {
    if (millis() - start > timeout) {
      ESP_LOGE(TAG, "SPI DMA timeout; disabling output");
      on_shutdown();
      mark_failed();
      return;
    }
    delay(1);
  }
  delayMicroseconds(reset_us_);
}
}  // namespace esphome::realtek_spi_led_strip
