#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome::realtek_spi_led_strip {
// One SPI frame per LED bit; the SDK emits the low bits_per_symbol bits.
inline void encode(const uint8_t *rgb, size_t length, uint8_t zero, uint8_t one, uint8_t *out) {
  for (size_t i = 0; i < length; i++)
    for (int bit = 7; bit >= 0; bit--)
      *out++ = (rgb[i] & (1U << bit)) ? one : zero;
}
}  // namespace esphome::realtek_spi_led_strip
