#include "realtek_spi_led_strip/encoding.h"
#include <array>
#include <cassert>
#include <vector>
using namespace esphome::realtek_spi_led_strip;
int main() {
  std::array<uint8_t, 256> input{};
  std::array<uint8_t, 2048> output{};
  for (size_t i = 0; i < input.size(); i++) input[i] = i;
  for (bool eight_bits : {false, true}) {
    const uint8_t zero = eight_bits ? 0xC0 : 0x40;
    const uint8_t one = eight_bits ? 0xF8 : 0x78;
    encode(input.data(), input.size(), zero, one, output.data());
    for (size_t i = 0; i < input.size(); i++) {
      uint8_t decoded = 0;
      for (size_t bit = 0; bit < 8; bit++) {
        const auto symbol = output[i * 8 + bit];
        assert(symbol == zero || symbol == one);
        decoded = (decoded << 1) | (symbol == one);
      }
      assert(decoded == input[i]);
    }
    for (size_t count : {133, 216, 682}) {
      std::vector<uint8_t> maximum(count * 24 + 2, 0xA5);
      std::vector<uint8_t> pixels(count * 3, 0);
      pixels.back() = 1;
      encode(pixels.data(), pixels.size(), zero, one, maximum.data() + 1);
      assert(maximum.front() == 0xA5 && maximum.back() == 0xA5);
      assert(maximum[1] == zero && maximum[maximum.size() - 2] == one);
    }
  }
  static_assert(MAX_LEDS * 24 / 4 <= 4095);
  static_assert((MAX_LEDS + 1) * 24 / 4 > 4095);
}
