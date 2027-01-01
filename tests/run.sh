#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 tests/schema_test.py
if [ -n "${ESPHOME_PYTHON:-}" ]; then
  "$ESPHOME_PYTHON" tests/native_schema_test.py
fi
binary=$(mktemp /tmp/realtek-led-test.XXXXXX)
trap 'rm -f "$binary"' EXIT
clang++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -I components tests/encoding_test.cpp -o "$binary"
"$binary"
echo 'LED encoding tests passed'
clang++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable -fsanitize=address,undefined -I tests/stubs -I components tests/driver_test.cpp components/realtek_spi_led_strip/realtek_spi_led_strip.cpp -o "$binary"
"$binary"
echo 'LED driver lifecycle tests passed'
