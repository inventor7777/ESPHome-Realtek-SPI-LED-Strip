#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome::realtek_spi_led_strip {
// Each pixel expands to 24 bytes. The SDK uses 32-bit DMA source reads for
// these four-byte-aligned frames: 682 * 24 / 4 = 4092 of 4095 transfers.
constexpr uint16_t MAX_LEDS = 682;
// One SPI frame per LED bit; the SDK emits the low bits_per_symbol bits.
inline void encode(const uint8_t *rgb, size_t length, uint8_t zero, uint8_t one, uint8_t *out) {
  for (size_t i = 0; i < length; i++)
    for (int bit = 7; bit >= 0; bit--)
      *out++ = (rgb[i] & (1U << bit)) ? one : zero;
}
}  // namespace esphome::realtek_spi_led_strip
