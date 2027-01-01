#pragma once
#include "esphome/components/light/addressable_light.h"
#include "esphome/core/helpers.h"
// The vendor Mbed header and Arduino both declare a different global PinMode.
#define PinMode RealtekSDKPinMode
extern "C" {
#include "objects.h"
#include "spi_api.h"
#include "spi_ex_api.h"
}
#undef PinMode

namespace esphome::realtek_spi_led_strip {
class RealtekSPILEDStrip : public light::AddressableLight {
 public:
  explicit RealtekSPILEDStrip(uint16_t count);
  void set_pins(uint8_t data, uint8_t clock, uint8_t miso, uint8_t cs) {
    data_pin_ = data; clock_pin_ = clock; miso_pin_ = miso; cs_pin_ = cs;
  }
  void set_order(uint8_t r, uint8_t g, uint8_t b) { r_ = r; g_ = g; b_ = b; }
  void set_timing(uint32_t hz, uint8_t bits, uint8_t zero, uint8_t one, uint32_t reset) {
    hz_ = hz; bits_ = bits; zero_ = zero; one_ = one; reset_us_ = reset;
  }
  void setup() override;
  void dump_config() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::IO; }
  int32_t size() const override { return count_; }
  void clear_effect_data() override;
  light::LightTraits get_traits() override;
  void write_state(light::LightState *state) override;
 protected:
  light::CorrectedBufferColorAccessor color_accessor_;
  spi_t spi_{};
  uint8_t *pixels_{nullptr}, *effects_{nullptr}, *encoded_{nullptr};
  uint16_t count_;
  uint8_t data_pin_{0xFF}, clock_pin_{0xFF}, miso_pin_{0xFF}, cs_pin_{0xFF};
  uint8_t r_{1}, g_{0}, b_{2}, bits_{7}, zero_{0x40}, one_{0x78};
  uint32_t hz_{6000000}, reset_us_{300};
  bool initialized_{false};
};
}  // namespace esphome::realtek_spi_led_strip
