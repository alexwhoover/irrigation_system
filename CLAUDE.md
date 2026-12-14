# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

Firmware for a Raspberry Pi Pico 2 W (RP2350, `PICO_BOARD=pico2_w`) that reads capacitive soil moisture sensors on the on-chip ADC (GP26–GP28) and streams CSV over USB serial every 5 s. C++17, Pico SDK 2.3.1, built with CMake + Ninja via the Raspberry Pi Pico VS Code extension (toolchain lives under `~/.pico-sdk/`).

## Commands

There are two **separate** CMake projects: the firmware (root `CMakeLists.txt`, Pico cross-toolchain) and the host unit tests (`tests/CMakeLists.txt`, native `g++`). Don't try to build tests through the firmware project or vice versa.

Firmware (build dir `build/`, already configured by the Pico extension):
```sh
~/.pico-sdk/ninja/v1.13.2/ninja -C build
```
Flash: VS Code tasks "Run Project" (picotool load over USB) or "Flash" (OpenOCD / CMSIS-DAP).

The firmware configure step needs WiFi/MQTT settings: copy `secrets.cmake.example` to the gitignored `secrets.cmake` (or pass `-DWIFI_SSID=...` etc.). CMake fails with a clear message if they're missing. The values are written into `build/generated/NetworkConfig.h` from `NetworkConfig.h.in`. Never commit `secrets.cmake`. To check that the firmware compiles without touching the user's `build/`, configure a throwaway directory with dummy `-D` values.

Host unit tests (doctest, vendored in `tests/third_party/doctest`):
```sh
cmake -S tests -B tests/build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
# or run directly; single test case / file via doctest filters:
tests/build/unit_tests.exe -tc="voltage to moisture percent"
tests/build/unit_tests.exe -sf="*test_MoistureSensor*"
```
On Windows the CMake/Ninja binaries are under `~/.pico-sdk/cmake/v4.3.4/bin/` and `~/.pico-sdk/ninja/v1.13.2/` (see `.vscode/tasks.json`, "Run Unit Tests"). Tests compile with `-Wall -Wextra -Wpedantic`.

New test files must be added to `add_executable(unit_tests ...)` in `tests/CMakeLists.txt`; new firmware sources to `add_executable(irrigation_system ...)` in the root `CMakeLists.txt`.

## Architecture

The key design constraint is a split between **platform-neutral** code (host-testable) and **Pico-specific** code:

- `AnalogInput` (include/AnalogInput.hpp) is the hardware abstraction. `MoistureSensor` depends only on it. `PicoAdcInput` is the real implementation (oversampled, discards first conversion after channel switch); `tests/FakeAnalogInput.hpp` is the test double.
- `fail()` (include/Fail.hpp) replaces the SDK's `panic()` in neutral code. Implementation is selected at link time: `src/Fail.cpp` → `panic()` on firmware; `tests/FailHost.cpp` → throws `std::runtime_error` so tests can `CHECK_THROWS`.
- Platform-neutral sources compiled into tests: `src/MoistureSensor.cpp`, `src/CsvReporter.cpp`, plus header-only `PlantProfiles.hpp` and `RoundedAverage.hpp`. Do not include `pico/*` or `hardware/*` headers from these; anything needing the SDK belongs in `PicoAdcInput` / `irrigation_system.cpp`. Pure logic pulled out of Pico code (e.g. `roundedAverage`) goes in a neutral header so it can be tested.

Data flow (`irrigation_system.cpp`): `PicoAdcInput` → `MoistureSensor::read()` (voltage → % via per-sensor dry/wet calibration, clamped; voltage *falls* as moisture rises) → hysteresis `needsWater` state from the plant's `PlantProfile` (on below `minMoisturePct`, off above `targetMoisturePct`) → `CsvReporter` prints a row. The CSV header is reprinted whenever a USB serial host (re)connects.

Networking (Pico-only code): `WifiLink` (CYW43 station) and `MqttPublisher` (lwIP MQTT client) are both non-blocking. `poll()` runs once per loop and (re)connects in the background, rate-limited by the PC-testable `RetryTimer`, so sampling and USB CSV output continue while the network is down.
- The build uses `pico_cyw43_arch_lwip_threadsafe_background`. lwIP calls made from the main loop must be wrapped in `cyw43_arch_lwip_begin()/end()`. lwIP callbacks run in the background context and should only set `volatile` flags; do logging from `poll()`.
- The lwIP settings are in the root `lwipopts.h`. `MQTT_OUTPUT_RINGBUF_SIZE` is raised to 1024 bytes because the default 256 is smaller than a multi-sensor payload.
- MQTT topics: `irrigation/<MQTT_DEVICE_ID>/readings` (JSON) and `irrigation/<id>/status` (retained `online`, with `offline` as the last will). The broker is Mosquitto on the Raspberry Pi.
- Network status goes to USB serial as lines starting with `# `, mixed in with the CSV rows.
- A 10 s hardware watchdog reboots the Pico if the main loop stops running.

Notes:
- `MoistureSensor` holds a reference to its `AnalogInput`; inputs must outlive sensors.
- Adding a plant: add to `PlantType` enum (before `Count`) **and** a matching row in `kPlantProfiles` in the same order. `static_assert`s enforce count and `0 <= min < target <= 100`.
- CSV columns: `timestamp_ms`, then per sensor `<name>_V,<name>_pct,<name>_needs_water` — changing these affects anything parsing serial captures.
- `formatReadingsJson()` (include/JsonFormatter.hpp) defines the MQTT payload sent to the Raspberry Pi 5 dashboard (planned in `dashboard/`, Django). It is a contract between the two: change both together.
- `docs/` is gitignored (local-only).
