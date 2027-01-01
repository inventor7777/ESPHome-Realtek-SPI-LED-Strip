#include "realtek_spi_led_strip/encoding.h"
#include <array>
#include <cassert>
using namespace esphome::realtek_spi_led_strip;
int main() {
  std::array<uint8_t, 256> input{};
  std::array<uint8_t, 2048> output{};
  for (size_t i = 0; i < input.size(); i++) input[i] = i;
  encode(input.data(), input.size(), 0x40, 0x78, output.data());
  for (size_t i = 0; i < input.size(); i++) {
    uint8_t decoded = 0;
    for (size_t bit = 0; bit < 8; bit++) {
      const auto symbol = output[i * 8 + bit];
      assert(symbol == 0x40 || symbol == 0x78);
      decoded = (decoded << 1) | (symbol == 0x78);
    }
    assert(decoded == input[i]);
  }
  std::array<uint8_t, 4082> maximum{};
  maximum.front() = maximum.back() = 0xA5;
  std::array<uint8_t, 510> pixels{};
  encode(pixels.data(), pixels.size(), 0x40, 0x78, maximum.data()+1);
  assert(maximum.front() == 0xA5 && maximum.back() == 0xA5);
}
