#pragma once
// Host doubles for the light lifecycle. Firmware compilation checks the real API.
#include <cstdint>
#include <initializer_list>

namespace esphome {
namespace setup_priority { constexpr float IO = 900; }
namespace light {
struct LightState {};
enum class ColorMode { RGB };
struct LightTraits {
  void set_supported_color_modes(std::initializer_list<ColorMode>) {}
};
struct ChannelColors { uint8_t r, g, b; };
struct CorrectedBufferColorAccessor {
  CorrectedBufferColorAccessor() = default;
  CorrectedBufferColorAccessor(uint8_t *, uint8_t *, ChannelColors, void *) {}
};
class AddressableLight {
 public:
  virtual ~AddressableLight() = default;
  virtual void setup() = 0;
  virtual void dump_config() = 0;
  virtual void on_shutdown() = 0;
  virtual float get_setup_priority() const = 0;
  virtual int32_t size() const = 0;
  virtual void clear_effect_data() = 0;
  virtual LightTraits get_traits() = 0;
  virtual void write_state(LightState *) = 0;
  bool is_failed() const { return failed_; }
  void mark_failed() { failed_ = true; }
  bool power_requested{false};
 protected:
  void mark_shown_() { power_requested = true; }
  CorrectedBufferColorAccessor *accessor_{nullptr};
  int correction_{};
  bool failed_{false};
};
}  // namespace light
}  // namespace esphome
