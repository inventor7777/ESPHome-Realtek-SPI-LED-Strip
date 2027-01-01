"""End-to-end schema tests using the installed ESPHome, without flashing."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class NativeSchemaTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = Path(__file__).resolve().parent
        cls.base = (cls.directory / "native.yaml").read_text().replace(
            "path: ../components", f"path: {cls.directory.parent / 'components'}"
        )

    def validate(self, text, error=None):
        with tempfile.TemporaryDirectory(prefix="realtek-led-schema-") as tmp:
            path = Path(tmp) / "test.yaml"
            path.write_text(text)
            result = subprocess.run(
                [sys.executable, "-m", "esphome", "config", str(path)],
                capture_output=True, text=True, timeout=60,
            )
        output = result.stdout + result.stderr
        if error is None:
            self.assertEqual(result.returncode, 0, output)
        else:
            self.assertNotEqual(result.returncode, 0, output)
            errors = (error,) if isinstance(error, str) else error
            self.assertTrue(any(message in output for message in errors), output)

    def test_native_features(self):
        self.validate(self.base)

    def test_rejected_configurations(self):
        cases = [
            ("num_leds: 25", "num_leds: 171", "170"),
            ("num_leds: 25", "num_leds: 0", "1"),
            ("channel_colors: GRB", "channel_colors: RGBW", "Unknown value"),
            ("channel_colors: GRB", "channel_colors: GRB\n    bit1: 0x7F", "high/low pulses"),
            ("    pin: PA4", "    pin: PA14", "SPI0 pin must be one of"),
            ("channel_colors: GRB", "channel_colors: GRB\n    reset_time: 49us", "50us"),
            ("channel_colors: GRB", "channel_colors: GRB\n    spi_frequency: 11MHz", "10000000"),
        ]
        for old, new, error in cases:
            with self.subTest(new=new):
                self.validate(self.base.replace(old, new), error)

    def test_required_pins(self):
        for line in ("    pin: PA4\n", "    clock_pin: PA3\n", "    miso_pin: PA20\n", "    cs_pin: PA2\n"):
            with self.subTest(line=line):
                self.validate(self.base.replace(line, ""), "is a required option")

    def test_pin_mappings_and_ownership(self):
        for key, old, choices in (("pin", 4, (4, 9, 19)), ("clock_pin", 3, (3, 8, 16)),
                                  ("miso_pin", 20, (10, 20)), ("cs_pin", 2, (2, 7, 15))):
            for pin in choices:
                with self.subTest(key=key, pin=pin):
                    text = self.base.replace(f"    {key}: PA{old}\n", f"    {key}: PA{pin}\n")
                    self.validate(text)
                    self.validate(text.replace("    pin: PA14\n", f"    pin: PA{pin}\n"), "multiple places")
            wrong = 3 if key != "clock_pin" else 4
            self.validate(self.base.replace(f"    {key}: PA{old}\n", f"    {key}: PA{wrong}\n"), f"SPI0 {key} must be one of")

    def test_pin_electrical_modes_and_nc(self):
        for key, old in (("pin", 4), ("clock_pin", 3), ("miso_pin", 20), ("cs_pin", 2)):
            for body, error in ((f"{{number: PA{old}, inverted: true}}", "inversion"),
                                (f"{{number: PA{old}, allow_other_uses: true}}", "exclusive use"),
                                (f"{{number: PA{old}, mode: {{input: true, output: true}}}}", ("electrical modes", "pin mode is not supported")),
                                ("NC", "Cannot resolve pin name"), ("null", "pin")):
                with self.subTest(key=key, body=body):
                    self.validate(self.base.replace(f"    {key}: PA{old}\n", f"    {key}: {body}\n"), error)

    def test_codegen_passes_pins(self):
        text = self.base.replace("pin: PA4\n", "pin: PA19\n").replace("clock_pin: PA3\n", "clock_pin: PA16\n")
        text = text.replace("miso_pin: PA20\n", "miso_pin: PA10\n").replace("cs_pin: PA2\n", "cs_pin: PA15\n")
        with tempfile.TemporaryDirectory(prefix="realtek-led-codegen-") as tmp:
            path = Path(tmp) / "test.yaml"
            path.write_text(text)
            result = subprocess.run([sys.executable, "-m", "esphome", "compile", "--only-generate", str(path)],
                                    capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            main = (Path(tmp) / ".esphome/build/realtek-led-native-test/src/main.cpp").read_text()
            self.assertIn("->set_pins(19, 16, 10, 15);", main)

    def test_spi_exclusive(self):
        # Releases without a LibreTiny SPI hub reject this before final validation.
        self.validate(self.base + "\nspi:\n  clk_pin: PA3\n  mosi_pin: PA4\n",
                      ("exclusive use of SPI0", "This feature is only available"))

    def test_single_strip(self):
        self.validate(self.base + "\n  - platform: realtek_spi_led_strip\n    name: Second\n    num_leds: 1\n"
                      "    pin: PA9\n    clock_pin: PA8\n    miso_pin: PA10\n    cs_pin: PA7\n", "exclusive use of SPI0")


if __name__ == "__main__":
    unittest.main()
