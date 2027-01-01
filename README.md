# Realtek SPI LED strip

The `realtek_spi_led_strip` light platform drives one-wire RGB addressable LEDs
using SPI0 DMA on LibreTiny RTL8720C / AmebaZ2. It provides the normal ESPHome
addressable-light interface, including transitions, effects, partitions and
per-pixel lambdas. No `spi:` hub is required. Requires ESPHome 2026.11 or later.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/inventor7777/ESPHome-Realtek-SPI-LED-Strip
    components: [realtek_spi_led_strip]

light:
  - platform: realtek_spi_led_strip
    name: Light
    num_leds: 30
    pin: PA4
    clock_pin: PA3
    miso_pin: PA20
    cs_pin: PA2
    channel_colors: GRB
```

## Configuration variables

- **num_leds** (**Required**, int): Number of RGB pixels, from 1 to 682.
- **channel_colors** (*Optional*, string): Wire channel order: `RGB`, `RBG`,
  `GRB`, `GBR`, `BGR` or `BRG`. Defaults to `GRB`. RGBW is not supported.
- **pin** (**Required**, pin): LED data / SPI0 MOSI: `PA4`, `PA9` or `PA19`.
- **clock_pin** (**Required**, pin): SPI0 clock: `PA3`, `PA8` or `PA16`.
- **miso_pin** (**Required**, pin): Reserved SPI0 input: `PA10` or `PA20`.
- **cs_pin** (**Required**, pin): Pin reserved for the SDK's unused chip-select
  argument. Use a hardware CS pin (`PA2`, `PA7` or `PA15`) or another available
  PA pin as a placeholder, such as `PA23`. It must be exposed by the selected
  board and unused by other hardware or components.
- **spi_frequency** (*Optional*, frequency): Requested SPI clock, from 1MHz to
  10MHz. Defaults to `6MHz`. The SDK chooses a hardware divider.
- **bits_per_symbol** (*Optional*, int): SPI bits per LED bit, from 4 to 8.
  Defaults to `7`.
- **bit0**, **bit1** (*Optional*, hex): Encoded zero/one pulses, MSB first within
  `bits_per_symbol`. Each must start high and end low; one must have a longer
  high pulse. Defaults to `0x40` and `0x78`.
- **reset_time** (*Optional*, time): Low interval after each completed frame,
  from 50us to 10ms. Defaults to `300us`.
- All standard [light](https://esphome.io/components/light/) and
  [addressable light](https://esphome.io/components/light/#addressable-light-effects)
  options are available, including `id`, `output_id`, `color_correct`,
  `gamma_correct`, `restore_mode`, `effects` and `default_transition_length`.

Use `spi_frequency`, `bits_per_symbol`, `bit0` and `bit1` to match your
LEDs' timing requirements. The defaults do not imply compatibility with every
WS2812-style LED.

SPI0 is exclusive: only one instance is supported, without a `spi:` hub. All
four configured pins are reserved because the SDK configures all four pads;
connect only `pin` to the LED data input. Pin choices are independent across
signals, subject to availability on the selected board. Board pin names and
aliases are resolved by ESPHome before signal validation and pin conflict checks.
All four pins must be distinct. A placeholder CS pin is still claimed and muxed
by the SDK; leave it unconnected. It does not become a hardware CS output on a
pad without that function, and it is not available for GPIO or PWM use.
Pin inversion, alternate electrical modes and `allow_other_uses: true` are not
supported. A transfer fault disables output and marks the component failed
rather than retrying indefinitely.

All four pin fields are required and have no defaults. Unused MISO and CS
cannot be omitted or set to `NC` in this driver: the SDK registration loop does
not skip them, and a supported `NC` initialization path has not been established.
See the [SDK investigation](docs/DEVELOPMENT.md#unused-miso-and-cs) for details.
