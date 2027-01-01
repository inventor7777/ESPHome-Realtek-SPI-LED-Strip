#include "realtek_spi_led_strip/realtek_spi_led_strip.h"
#include <cassert>
#include <array>
#include <cstdlib>
#include <vector>

using esphome::realtek_spi_led_strip::RealtekSPILEDStrip;
struct TestStrip : RealtekSPILEDStrip {
  explicit TestStrip(uint16_t count = 25) : RealtekSPILEDStrip(count) {}
  ~TestStrip() { std::free(pixels_); std::free(effects_); std::free(encoded_); }
  void prime() { pixels_[0] = 0x80; effects_[0] = 0xAA; }
  uint8_t effect() const { return effects_[0]; }
  void set_last_pixel_bit() { pixels_[count_ * 3 - 1] = 1; }
  void misalign_dma() { ++encoded_; }
  void realign_dma() { --encoded_; }
};
static TestStrip *active;
static uint32_t now;
static unsigned transfers, frees, latches;
static unsigned initializations;
static int expected_bits, expected_hz;
static std::array<int, 4> last_pins;
static bool init_ok, dma_ok, dma_stuck, fifo_stuck;
static std::vector<uint8_t> sent;

namespace esphome {
uint32_t millis() { return now; }
void delay(uint32_t ms) { now += ms; }
void delayMicroseconds(uint32_t us) {
  assert(us == 300);
  ++latches;
}
}
extern "C" {
void spi_init(spi_t *spi, int mosi, int miso, int clock, int cs) {
  ++initializations;
  last_pins = {mosi, clock, miso, cs};
  if (init_ok) spi->hal_ssi_adaptor.tx_done_callback = [](void *) {};
}
void spi_free(spi_t *) { ++frees; }
void spi_format(spi_t *, int bits, int mode, int slave) {
  assert(bits == expected_bits && mode == 0 && slave == 0);
}
void spi_frequency(spi_t *, int hz) { assert(hz == expected_hz); }
int spi_busy(spi_t *) {
  // DMA may have finished while the last symbols are still in the FIFO.
  return fifo_stuck || now < 3;
}
int32_t spi_master_write_stream_dma(spi_t *spi, char *data, uint32_t length) {
  // Regression: native mark_shown_() must run BEFORE the first transfer.
  assert(active->power_requested);
  ++transfers;
  assert(length == static_cast<uint32_t>(active->size()) * 24);
  // The SDK's aligned-byte-stream path reads four source bytes per DMA item.
  assert(reinterpret_cast<uintptr_t>(data) % 4 == 0);
  assert(length % 4 == 0 && length / 4 <= 4095);
  sent.assign(data, data + length);
  if (dma_stuck) spi->state = SPI_STATE_TX_BUSY;
  return dma_ok ? HAL_OK : -1;
}
}

static void reset(TestStrip &strip) {
  active = &strip;
  now = transfers = frees = latches = 0;
  initializations = 0;
  expected_bits = 7;
  expected_hz = 6000000;
  strip.set_pins(4, 3, 20, 2);
  init_ok = dma_ok = true;
  dma_stuck = fifo_stuck = false;
  sent.clear();
}
int main() {
  {
    TestStrip strip; reset(strip);
    strip.setup(); strip.prime(); strip.clear_effect_data();
    assert((last_pins == std::array<int, 4>{4, 3, 20, 2}));
    assert(strip.size() == 25 && strip.effect() == 0);
    strip.write_state(nullptr);
    assert(!strip.is_failed() && transfers == 1 && now == 3 && latches == 2);
    assert(sent[0] == 0x78 && sent[1] == 0x40 && sent.back() == 0x40);
    strip.on_shutdown(); strip.on_shutdown();
    strip.write_state(nullptr);
    assert(frees == 1 && transfers == 1);
  }
  // Every supported mapping, including mixed groups, must reach the SDK unchanged.
  for (int data : {4, 9, 19})
    for (int clock : {3, 8, 16})
      for (int miso : {10, 20})
        for (int cs = 0; cs < 24; ++cs) {
          if (cs == data || cs == clock || cs == miso) continue;
          TestStrip strip; reset(strip);
          strip.set_pins(data, clock, miso, cs);
          strip.setup();
          assert(!strip.is_failed() && initializations == 1);
          assert((last_pins == std::array<int, 4>{data, clock, miso, cs}));
          strip.write_state(nullptr);
          assert(transfers == 1);
          strip.on_shutdown();
        }
  for (uint16_t count : {133, 170, 171, 216, 682}) {
    for (int bits : {7, 8}) {
      TestStrip strip(count); reset(strip);
      expected_bits = bits;
      expected_hz = bits == 8 ? 7500000 : 6000000;
      const uint8_t zero = bits == 8 ? 0xC0 : 0x40;
      const uint8_t one = bits == 8 ? 0xF8 : 0x78;
      strip.set_pins(4, 3, 20, 23);
      strip.set_timing(expected_hz, bits, zero, one, 300);
      strip.setup(); strip.prime(); strip.set_last_pixel_bit();
      strip.write_state(nullptr);
      assert(!strip.is_failed() && transfers == 1 && strip.size() == count);
      assert((last_pins == std::array<int, 4>{4, 3, 20, 23}));
      assert(sent.size() == count * 24U);
      assert(sent.front() == one && sent[1] == zero && sent.back() == one);
      strip.on_shutdown();
    }
  }
  for (uint16_t count : {0, 683}) {
    TestStrip strip(count); reset(strip);
    strip.setup(); strip.write_state(nullptr);
    assert(strip.is_failed() && initializations == 0 && transfers == 0);
  }
  {
    TestStrip strip(682); reset(strip);
    strip.misalign_dma();
    strip.setup(); strip.write_state(nullptr);
    assert(strip.is_failed() && initializations == 0 && transfers == 0);
    strip.realign_dma();
  }
  {
    TestStrip strip; reset(strip);
    strip.set_pins(0xFF, 0xFF, 0xFF, 0xFF);
    strip.setup(); strip.write_state(nullptr);
    assert(strip.is_failed() && initializations == 0 && transfers == 0);
  }
  {
    TestStrip strip; reset(strip); init_ok = false;
    strip.setup(); strip.write_state(nullptr);
    assert(strip.is_failed() && transfers == 0 && latches == 0);
  }
  for (int fault = 0; fault < 3; ++fault) {
    TestStrip strip; reset(strip); strip.setup();
    dma_ok = fault != 0; dma_stuck = fault == 1; fifo_stuck = fault == 2;
    // Unsigned elapsed-time arithmetic must survive clock wraparound.
    if (fault == 1) now = UINT32_MAX - 10;
    strip.write_state(nullptr);
    assert(strip.is_failed() && frees == 1 && transfers == 1 && latches == 1);
    strip.write_state(nullptr); strip.on_shutdown();
    assert(transfers == 1 && frees == 1);
  }
}
