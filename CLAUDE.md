# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

Firmware for a Raspberry Pi Pico 2 W (RP2350, `PICO_BOARD=pico2_w`) that reads capacitive soil moisture sensors on the on-chip ADC (GP26–GP28) every 5 s. It streams CSV over USB serial and publishes JSON over WiFi/MQTT to a Raspberry Pi 5. C++17, Pico SDK 2.3.1, built with CMake + Ninja via the Raspberry Pi Pico VS Code extension (toolchain lives under `~/.pico-sdk/`).

`dashboard/` is a Django app (Docker Compose) that runs on the Pi 5: it stores the MQTT readings and serves the "My Plants" dashboard. The firmware stays at the repo root because the Pico VS Code extension expects `CMakeLists.txt` there.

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

Dashboard (from `dashboard/`, Python 3.12 venv in `dashboard/.venv`). `DJANGO_DEBUG=1` is needed locally: it supplies a dev secret key and plain static storage.
```sh
py -3.12 -m venv .venv && .venv/Scripts/python -m pip install -r requirements.txt
DJANGO_DEBUG=1 .venv/Scripts/python manage.py test                       # all
DJANGO_DEBUG=1 .venv/Scripts/python manage.py test plants.tests.ChartTests  # one class
DJANGO_DEBUG=1 .venv/Scripts/python manage.py makemigrations plants
DJANGO_DEBUG=1 .venv/Scripts/python manage.py runserver   # DB in dashboard/data/ (gitignored)
```
On the Pi it runs with `docker compose up -d --build` (see `dashboard/README.md`). The user types all commands on the Pi themselves; guide them step by step rather than running anything there.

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

Dashboard (`dashboard/`, Django 5.2):
- Docker Compose runs three services from one image: `migrate` (one-shot), `web` (gunicorn + WhiteNoise, published on host port 8090 on all interfaces for the LAN) and `listener` (`manage.py mqtt_listen`, a paho-mqtt client that reaches the Mosquitto on the Pi via `host.docker.internal`). They share SQLite in WAL mode on the `data` volume, which also holds uploaded photos.
- `plants/ingest.py` validates and stores messages. It contains no MQTT code, so it is unit-tested directly. It always updates the latest values on `Plant`, but writes a `Reading` history row at most every `HISTORY_INTERVAL_SECONDS` (default 60 s; the Pico sends every 5 s). Old rows are pruned hourly.
- Each plant has exactly one sensor. A `Plant` is auto-created on first sight of `(device, sensor id)`, and the user sets its display name and photo in the admin.
- Photos are iPhone portraits. The admin form (`PlantAdminForm`) passes uploads through `plants/photos.py`, which turns them upright using the EXIF rotation and shrinks them to a JPEG of at most 600×800. Cards show the photo uncropped at a fixed 120 px width (96 px on phones). Don't crop photos to a square; the user asked for uncropped portraits.
- The page is server-rendered and titled "Alex's Greenery", with a full-width green header band. It started from `docs/dashboard_mockup.html`, but the user has since customised it. Cards are rounded with a 2px border and a light grey fill (#F5F7F4), and contain **no graph**. The photo is on the left. To its right, vertically centred, are the name, a big %, a status pill (watering can + "Needs water" in orange, or leaf + "Doing well" in green), and a 0–100% moisture gauge bar. The bar has the min–target ideal zone shaded and a marker at the current value (`views._gauge`), with "Ideal 25–45%" under it. Voltage is shown only in the pop-up. The photo has a 3px green border flush against it (no padding or mat). Desktop photos are 150px wide; phone photos are 120px.
- The user doesn't want cards highlighted when clicked or tapped: no focus outline, no hover border or shadow, and no iOS tap flash. When the pop-up opens, focus goes to the dialog itself so the × isn't ringed.
- Tapping or clicking a card (or Enter/Space) opens a `<dialog>` pop-up on the same page with that plant's history graph. Each card carries the pop-up's markup in a `<template class="card-history">`, which the JS in `dashboard.html` copies into the dialog. The pop-up has a header (photo, name, ×) and stat tiles (Now, Ideal range, Updated + sensor voltage). On phones, Updated becomes a full-width row. The graph sits in a bordered panel with the range buttons at its top right. The graph has **no legend and no inline labels** (user's choice). The template is pre-rendered with the 1 week graph. The "1 day / 1 week / 1 month" buttons fetch `plants/<pk>/chart/?range=day|week|month` (`views.plant_chart`, which renders `_chart.html`) into `.chart-slot`. There is no "7-day history" text on the cards; the user removed it.
- The graph is an inline SVG (336×100 viewBox, y = 100 − %) built from bucketed averages in `plants/charts.py` (`RANGES`: 15 min buckets for a day, 1 h for a week, 4 h for a month); there is no JS chart library.
- The page refreshes by fetching `?partial=1` every 30 s. If a pop-up is open, it is refilled from the refreshed card and keeps the selected range. Closing it resets the range to 1 week.
- The Pi also runs an unrelated Docker app on ports 3000, 8080 and 3306, published through a Cloudflare tunnel. Don't reuse those ports, and keep the dashboard out of the tunnel.

Notes:
- `MoistureSensor` holds a reference to its `AnalogInput`; inputs must outlive sensors.
- Adding a plant: add to `PlantType` enum (before `Count`) **and** a matching row in `kPlantProfiles` in the same order. `static_assert`s enforce count and `0 <= min < target <= 100`.
- CSV columns: `timestamp_ms`, then per sensor `<name>_V,<name>_pct,<name>_needs_water` — changing these affects anything parsing serial captures.
- `formatReadingsJson()` (include/JsonFormatter.hpp) defines the MQTT payload sent to the Raspberry Pi 5 dashboard. It is a contract with `dashboard/plants/ingest.py`: change both together.
- `docs/` is gitignored (local-only).
