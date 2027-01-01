# Development notes

## SDK behavior

Realtek AmebaZ2 `spi_api.c`, `spi_ex_api.c`, `objects.h`, `hal_ssi.c` are the
primary API references. `spi_init` registers all four SPI0 pins and has a void
return. Its early initialization failure leaves the TX callback unset.
`spi_master_write_stream_dma` allocates TX DMA lazily. DMA completion clears
`SPI_STATE_TX_BUSY`, but SPI FIFO data can still be on the wire: completion
waits for both that flag and `spi_busy()` before resetting/latching.
Each RGB pixel expands to 24 symbol bytes. For these buffers, the examined
revision-3 ROM's `hal_ssi_dma_send_init` uses 32-bit source reads and byte-wide
SPI FIFO writes: it divides the byte length by four when the length is divisible
by four. The 4095-transfer block therefore fits 682 RGB pixels (16,368 bytes,
4092 source transfers); 683 pixels would require 4098 transfers. Setup checks
the LED count and four-byte buffer alignment before initializing SPI. This
keeps the entire frame in one DMA block without software restart gaps. The
SDK comment about automatic multi-block support is not used as a guarantee.
DMA is continuous; a bounded synchronous wait prevents buffer reuse in flight.
Timeout or DMA-start failure calls `spi_free` and disables the component.

No native SPI hub is used: Arduino SPI transaction helpers normally configure
eight-bit frames, whereas this output requires configurable frame sizes.
Only RTL8720C is supported. All four pins are required and passed from YAML to
`spi_init` as SDK `PinName` values, without pin defaults.
Validation checks MOSI/clock/MISO mappings, selected board's available PA pins,
electrical modes, exclusive pin ownership, another strip and a SPI hub. Other
code directly using the SDK's SPI0 outside ESPHome validation is not detectable.

### Unused MISO and CS

Investigated against the installed Realtek AmebaZ2 SDK and LibreTiny 1.14.0:

- LibreTiny's `boards/variants/generic-rtl8720cf-2mb-896k.h` lists independent
  SPI0 choices: MOSI PA4/PA9/PA19, clock PA3/PA8/PA16, MISO PA10/PA20 and
  CS PA2/PA7/PA15. These are signal-specific hardware mappings. The LED protocol
  consumes only MOSI, so the unused CS argument may instead reserve another
  available PA pad, including PA23.
- `component/common/mbed/targets/hal/rtl8710c/spi_api.c:spi_init` copies all
  four supplied pins into the adapter and calls `hal_ssi_init`.
- `component/soc/realtek/8710c/fwlib/source/ram_ns/hal_ssi.c:hal_ssi_pin_ctl`
  registers or unregisters each of the four pin bytes with `PID_SPI0`.
  There is no `NC` skip. Initialization stops if registration fails.
- `rtl8710c_pin_name.h` defines `PIN_NC` as `0xFF`. The pinmux API delegates
  through ROM stubs. Disassembly of `hal_pin_register_rtl8710c_patch` in
  `lib_soc_is.a` shows that port indices above 1, except virtual port 4, return
  error 3; `0xFF >> 5` is port 7. This does not provide a supported unused-pin
  mechanism.
- The examined revision-3 ROM pinmux registration path checks port and ownership
  and selects the peripheral mux without validating a hardware CS signal route.
  Its pad-power routine handles PA23 explicitly. A spare PA pad can therefore
  satisfy the SDK's unused CS argument without occupying a hardware CS pin.
  This does not create a CS signal on that pad. Board availability, distinct
  pins, exclusive ownership and normal electrical-mode checks still apply.
  The SDK may configure another alternate function on the placeholder pad;
  it must be unused by the attached circuit. Other chip revisions/packages
  require their own hardware verification.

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
They also verify native and placeholder CS pin combinations reach `spi_init`
unchanged, seven- and eight-bit symbols reach DMA intact for 133/171/216/682
pixels, and zero/oversize counts, unaligned buffers and unconfigured pins fail
before SDK initialization.
They do not emulate the ESPHome color pipeline or Realtek electrical behavior.

For full schema validation with an installed ESPHome, run
`ESPHOME_PYTHON=/path/to/esphome/python sh tests/run.sh`. This also validates
`tests/native.yaml`, including a power supply, color/gamma correction, restore,
transitions, addressable and ordinary effects, per-pixel lambdas and a partition.
It verifies rejection of invalid LED counts, RGBW, bad pulses/timing/pins,
pin conflicts, duplicate pins and multiple strips. A SPI hub is rejected by
either the driver or ESPHome's platform support check, depending on the version.
Required pins, each signal's alternate mappings and pin conflicts, invalid
electrical modes, sharing overrides, null and `NC` are covered. The alternate
pin codegen tests verify alternate mappings and PA23 placeholders, RGB order,
eight-bit C0/F8 symbols, 7.5 MHz and 216/682-pixel counts reach generated C++.
Counts 1 through 682 are accepted; 683 is rejected. A placeholder can free a
hardware CS pin for another component while remaining exclusively reserved.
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
