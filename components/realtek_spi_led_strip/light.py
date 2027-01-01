"""DMA waveform output for RGB addressable LEDs on AmebaZ2."""
from esphome import pins, final_validate as fv
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light, libretiny
from esphome.components.libretiny.const import FAMILY_RTL8720C
from esphome.const import CONF_OUTPUT_ID, CONF_NUM_LEDS

DEPENDENCIES = ["libretiny"]
ns = cg.esphome_ns.namespace("realtek_spi_led_strip")
Strip = ns.class_("RealtekSPILEDStrip", light.AddressableLight)

def validate(config):
    if libretiny.get_libretiny_family() != FAMILY_RTL8720C:
        raise cv.Invalid("Only RTL8720C / AmebaZ2 is supported")
    used_pins = set()
    for key, supported in (
        ("pin", (4, 9, 19)),
        ("clock_pin", (3, 8, 16)),
        ("miso_pin", (10, 20)),
        # CS is unused by the LED protocol. The SDK can reserve another PA
        # pad as a placeholder; the GPIO schema checks board availability.
        ("cs_pin", range(24)),
    ):
        if config[key]["number"] not in supported:
            choices = ", ".join(f"PA{pin}" for pin in supported)
            raise cv.Invalid(f"SPI0 {key} must be one of: {choices}", path=[key])
        if config[key]["number"] in used_pins:
            raise cv.Invalid("SPI0 pins must be distinct", path=[key])
        used_pins.add(config[key]["number"])
        mode = config[key].get("mode", {})
        opposite = "output" if key == "miso_pin" else "input"
        if config[key].get("inverted", False) or any(
            mode.get(x, False) for x in (opposite, "open_drain", "pullup", "pulldown", "analog")
        ):
            raise cv.Invalid("SPI pins do not support inversion or alternate electrical modes", path=[key])
        if config[key].get("allow_other_uses", False):
            raise cv.Invalid("SPI0 requires exclusive use of its configured pins", path=[key])
    bits = config["bits_per_symbol"]
    zero, one = config["bit0"], config["bit1"]
    # A high pulse followed by low, with a longer pulse for one.
    def pulse(value):
        wire = f"{value:0{bits}b}"
        return (0 < value < (1 << bits) and wire.startswith("1")
                and wire.endswith("0") and "01" not in wire)
    if not pulse(zero) or not pulse(one) or one <= zero:
        raise cv.Invalid("bit0 and bit1 must be MSB-first high/low pulses fitting bits_per_symbol; bit1 must be longer")
    return config

CONFIG_SCHEMA = cv.All(light.ADDRESSABLE_LIGHT_SCHEMA.extend({
    cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(Strip),
    cv.Required(CONF_NUM_LEDS): cv.int_range(min=1, max=682),
    cv.Required("pin"): pins.internal_gpio_output_pin_schema,
    cv.Required("clock_pin"): pins.internal_gpio_output_pin_schema,
    cv.Required("miso_pin"): pins.internal_gpio_input_pin_schema,
    cv.Required("cs_pin"): pins.internal_gpio_output_pin_schema,
    cv.Optional("channel_colors", default="GRB"): cv.one_of(*light.RGB_ORDERS, upper=True),
    cv.Optional("spi_frequency", default="6MHz"): cv.All(cv.frequency, cv.int_range(min=1000000, max=10000000)),
    cv.Optional("bits_per_symbol", default=7): cv.int_range(min=4, max=8),
    cv.Optional("bit0", default=0x40): cv.hex_uint8_t,
    cv.Optional("bit1", default=0x78): cv.hex_uint8_t,
    cv.Optional("reset_time", default="300us"): cv.All(cv.positive_time_period_microseconds, cv.Range(min=cv.TimePeriod(microseconds=50), max=cv.TimePeriod(milliseconds=10))),
}).extend(cv.COMPONENT_SCHEMA), validate)

def final_validate(config):
    full = fv.full_config.get()
    if full.get("spi") or sum(x.get("platform") == "realtek_spi_led_strip" for x in full.get("light", [])) > 1:
        raise cv.Invalid("This driver requires exclusive use of SPI0; only one strip and no spi hub are supported")
FINAL_VALIDATE_SCHEMA = final_validate

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID], config[CONF_NUM_LEDS])
    await light.register_light(var, config)
    await cg.register_component(var, config)
    cg.add(var.set_pins(config["pin"]["number"], config["clock_pin"]["number"],
                        config["miso_pin"]["number"], config["cs_pin"]["number"]))
    order = config["channel_colors"]
    cg.add(var.set_order(order.index("R"), order.index("G"), order.index("B")))
    cg.add(var.set_timing(config["spi_frequency"], config["bits_per_symbol"], config["bit0"], config["bit1"], config["reset_time"].total_microseconds))
