import ast
from itertools import product
from pathlib import Path
from types import SimpleNamespace
import unittest

class Invalid(ValueError):
    def __init__(self, message, **kwargs): super().__init__(message)

class SchemaTest(unittest.TestCase):
    def setUp(self):
        path = Path(__file__).resolve().parents[1]/"components/realtek_spi_led_strip/light.py"
        nodes = [n for n in ast.parse(path.read_text()).body if isinstance(n, ast.FunctionDef)]
        self.full = {}
        self.scope = {"cv": SimpleNamespace(Invalid=Invalid), "libretiny": SimpleNamespace(get_libretiny_family=lambda: "RTL8720C"), "FAMILY_RTL8720C": "RTL8720C", "fv": SimpleNamespace(full_config=SimpleNamespace(get=lambda: self.full))}
        exec(compile(ast.Module(body=nodes, type_ignores=[]), str(path), "exec"), self.scope)
        self.config = {"pin":{"number":4}, "clock_pin":{"number":3}, "miso_pin":{"number":20}, "cs_pin":{"number":2}, "bits_per_symbol":7,"bit0":0x40,"bit1":0x78}
    def test_pulses(self):
        self.scope["validate"](self.config)
        for zero, one in ((0,120),(0xC0,0xF8),(0x40,0x41),(0x40,0x60),(0x60,0x40),(0x40,0x40),(0x40,0x7F)):
            # 0x60 is a valid longer pulse.
            c = dict(self.config, bit0=zero, bit1=one)
            if (zero,one) == (0x40,0x60): self.scope["validate"](c)
            else:
                with self.assertRaises(Invalid): self.scope["validate"](c)
    def test_family_and_pins(self):
        for key in ("pin","clock_pin","miso_pin","cs_pin"):
            c = dict(self.config); c[key] = {"number":99}
            with self.assertRaises(Invalid): self.scope["validate"](c)
        self.scope["libretiny"].get_libretiny_family = lambda: "RTL8710B"
        with self.assertRaises(Invalid): self.scope["validate"](self.config)
    def test_all_pin_mappings(self):
        keys = ("pin", "clock_pin", "miso_pin", "cs_pin")
        for values in product((4, 9, 19), (3, 8, 16), (10, 20), range(24)):
            config = dict(self.config)
            config.update({key: {"number": value} for key, value in zip(keys, values)})
            if len(set(values)) < 4:
                with self.assertRaisesRegex(Invalid, "distinct"):
                    self.scope["validate"](config)
            else:
                self.scope["validate"](config)
    def test_eight_bit_symbols(self):
        config = dict(self.config, bits_per_symbol=8, bit0=0xC0, bit1=0xF8)
        config["cs_pin"] = {"number": 23}
        self.scope["validate"](config)
        for key in ("pin", "clock_pin", "miso_pin"):
            invalid = dict(config)
            invalid[key] = {"number": 23}
            with self.assertRaises(Invalid):
                self.scope["validate"](invalid)
    def test_pin_modes(self):
        for key in ("pin", "clock_pin", "miso_pin", "cs_pin"):
            for override in ({"inverted": True}, {"allow_other_uses": True}, *(
                {"mode": {mode: True}} for mode in
                ("open_drain", "pullup", "pulldown", "analog", "output" if key == "miso_pin" else "input")
            )):
                config = dict(self.config)
                config["cs_pin"] = {"number": 23}
                config[key] = dict(config[key], **override)
                with self.subTest(key=key, override=override), self.assertRaises(Invalid):
                    self.scope["validate"](config)
    def test_exclusivity(self):
        self.full["light"] = [{"platform":"realtek_spi_led_strip"}]
        self.scope["final_validate"](self.config)
        self.full["light"] *= 2
        with self.assertRaises(Invalid): self.scope["final_validate"](self.config)
        self.full.clear(); self.full["spi"] = [{"id":"other"}]
        with self.assertRaises(Invalid): self.scope["final_validate"](self.config)

if __name__ == "__main__": unittest.main()
