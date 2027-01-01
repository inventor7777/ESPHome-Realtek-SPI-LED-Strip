# Development notes

## SDK behavior

Realtek AmebaZ2 `spi_api.c`, `spi_ex_api.c`, `objects.h`, `hal_ssi.c` are the
primary API references. `spi_init` registers all four SPI0 pins and has a void
return. Its early initialization failure leaves the TX callback unset.
`spi_master_write_stream_dma` allocates TX DMA lazily. DMA completion clears
`SPI_STATE_TX_BUSY`, but SPI FIFO data can still be on the wire: completion
waits for both that flag and `spi_busy()` before resetting/latching.
At most 4080 symbol bytes (170 RGB pixels) fit the SDK's 4095-transfer block.
DMA is continuous; a bounded synchronous wait prevents buffer reuse in flight.
Timeout or DMA-start failure calls `spi_free` and disables the component.

No native SPI hub is used: Arduino SPI transaction helpers normally configure
eight-bit frames, whereas this output requires configurable frame sizes.
Only RTL8720C is supported. All four pins are required and passed from YAML to
`spi_init` as SDK `PinName` values, without pin defaults.
Validation checks the SPI0 signal mappings, selected board's available pins,
electrical modes, exclusive pin ownership, another strip and a SPI hub. Other
code directly using the SDK's SPI0 outside ESPHome validation is not detectable.

### Unused MISO and CS

Investigated against the installed Realtek AmebaZ2 SDK and LibreTiny 1.14.0:

- LibreTiny's `boards/variants/generic-rtl8720cf-2mb-896k.h` lists independent
  SPI0 choices: MOSI PA4/PA9/PA19, clock PA3/PA8/PA16, MISO PA10/PA20 and
  CS PA2/PA7/PA15. These are signal-specific hardware mappings, not arbitrary GPIOs.
- `component/common/mbed/targets/hal/rtl8710c/spi_api.c:spi_init` copies all
  four supplied pins into the adapter and calls `hal_ssi_init`.
- `component/soc/realtek/8710c/fwlib/source/ram_ns/hal_ssi.c:hal_ssi_pin_ctl`
  registers or unregisters each of the four pin bytes with `PID_SPI0`.
  There is no `NC` skip. Initialization stops if registration fails.
- `rtl8710c_pin_name.h` defines `PIN_NC` as `0xFF`. The pinmux API delegates
  through ROM stubs. Disassembly of `hal_pin_register_rtl8710c_patch` in
  `lib_soc_is.a` shows that port indices above 1, except virtual port 4, return
  error 3; `0xFF >> 5` is port 7. This does not provide a supported unused-pin
  mechanism, and the full ROM pinmux wrapper was not available as source.

Conclusion: no supported way to leave MISO or CS unclaimed was established
through the current `spi_init` path. Both remain explicitly required and
reserved, even though the LED protocol only uses MOSI. The schema rejects
omission, null and `NC`. A custom lower-level initialization path would need
separate work and hardware validation; silently passing `NC`, releasing pins
behind the SDK's back, or weakening ESPHome's conflict checks is not used.

## Checks

Run `sh tests/run.sh`. ASan/UBSan encoding tests round-trip all 256 byte values
and check the maximum buffer boundary. Schema tests cover pulse shape, family,
pins and peripheral exclusivity. The driver lifecycle tests compile the actual
driver against host doubles and check power requests before DMA, FIFO drain,
DMA start failure, both busy timeouts, clock rollover and repeated shutdown.
They also verify all 54 supported pin combinations reach `spi_init` unchanged
and that unconfigured pins fail before SDK initialization.
They do not emulate the ESPHome color pipeline or Realtek electrical behavior.

For full schema validation with an installed ESPHome, run
`ESPHOME_PYTHON=/path/to/esphome/python sh tests/run.sh`. This also validates
`tests/native.yaml`, including a power supply, color/gamma correction, restore,
transitions, addressable and ordinary effects, per-pixel lambdas and a partition.
It verifies rejection of invalid LED counts, RGBW, bad pulses/timing/pins,
pin conflicts and multiple strips. A SPI hub is rejected by either the driver
or ESPHome's platform support check, depending on the ESPHome version.
Required pins, each signal's alternate mappings and pin conflicts, invalid
electrical modes, sharing overrides, null and `NC` are covered. The alternate
pin codegen test verifies YAML values reach the generated C++ setter.
Use `python -m esphome compile --only-generate tests/native.yaml` for codegen.

Native power-supply requests in `mark_shown_()` must
enable and settle the LED rail before DMA sends a frame. Doing this only after
DMA can lose the first frame when the rail was off. Color correction, brightness,
transitions, effects, restore and partition access remain owned by the native
`AddressableLight`/`CorrectedBufferColorAccessor` implementation.

For hardware validation, verify off/primary colors, pixel addressing and effects,
confirm the other reserved pins are safe, and measure clock, symbol timing,
idle-low/latch behavior and uninterrupted DMA.

## SDK compatibility

The vendor Mbed `PinMode` typedef conflicts with Arduino's type. SDK header
inclusion locally renames that typedef, without changing either SDK ABI.
With `CONFIG_DEBUG_LOG=0`, vendor `diag.h` forgets `DBG_SSI_ERR`, leaving
undefined function calls in the SPI objects. A guarded weak C function routes
those calls to ESPHome error logging. Remove it when the SDK fixes the macro.

Dynamic pixel/effect/DMA buffers use 28 bytes per RGB pixel, in addition to
the static memory reported at link.

## ESPHome 2026.11 color accessor

The native `AddressableLight` API replaced `get_view_internal()` with an
`ESPColorAccessor`. This driver supplies a `CorrectedBufferColorAccessor` over
its existing pixel/effect buffers, with the configured RGB byte offsets and
native color correction. The SPI encoding, timing and DMA path are unchanged.
The source now targets ESPHome 2026.11 or later; no compatibility shim is used.
