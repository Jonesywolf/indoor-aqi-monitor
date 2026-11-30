# Roadmap

Development happens in milestones that can each be verified independently. Each milestone separates work that can be done and tested **without hardware** from checks that need the **physical parts**, so progress doesn't wait for every component to arrive.

| Milestone | Can complete without hardware | Needs hardware later |
| --- | --- | --- |
| 1. Skeleton & bring-up ✅ code done | Host tests, RGBW + RGB firmware builds | Bare board (Serial, on-device tests); SK6812 strip (colors/order) |
| 2. SEN66 & Serial telemetry ✅ code done | Sensor state machine and parsing against a fake transport | SEN66 + adequate 3.3 V supply |
| 3. Scoring, status LEDs, dimming policy ✅ code done | AQI, indoor-status, RGB/RGBW, and dimming tests with no real lux input | Verify status patterns and brightness on the strip and final 2×2 WS2812B matrix |
| 3.5. VEML7700 ambient light sensor | Driver state and error handling against a fake transport | VEML7700 shared-bus operation, response to room light, and placement |
| 4. Wi-Fi, MQTT, Home Assistant | Payload & discovery tests; Python validator against sample messages; local broker | Board on Wi-Fi; Home Assistant on the Mac Mini |

The firmware must work with any optional part missing. With no SEN66, it shows a "no sensor" status, never "good air". With no VEML7700, it uses dim brightness. With no network, Serial logging and the LEDs keep working.

## Cross-cutting principles

### Timing and latency

There are no hard real-time requirements. Readings arrive about once per second, publishing is slower, and the LED signal timing is generated in hardware by the NeoPixel library's RMT driver. "Latency" here means only that **one slow subsystem must not freeze the others**, and that should be measured rather than assumed:

- **Milestone 1:** `loop()` never calls `delay()`. Each subsystem has its own rollover-safe `millis()` timer, and the Serial status line reports `worst_loop`.
- **Milestone 2:** the pinned SEN66 driver waits 20 ms for each data-ready/read command. The normal ready-and-read path can add about 40 ms to one pass; a 30 ms I2C timeout bounds the failed-transaction path. The default 75 ms SEN66 operation threshold logs overruns, and hardware testing must confirm the observed worst loop time.
- **Milestone 4:** verify that Wi-Fi/broker outages and reconnects stay within that limit. Move networking into its own FreeRTOS task **only if** the measurements show it's needed.
- No generic schedulers or RTOS task structures are added in advance.

### Structure

- `lib/MonitorCore/`: pure C++ logic with no Arduino headers, including timers, patterns, scoring, and status policy. It is tested on the PC (`pio test -e native`) and on the board (`pio test -e esp32-c3-test`).
- `src/hal/`: thin hardware adapters for LEDs, SEN66, and VEML7700 (stub until Milestone 3.5).
- `src/services/`: Wi-Fi and MQTT (Milestone 4).
- `src/app/`: orchestration only.
- Configuration is in `include/config.h`; local overrides and secrets go in the gitignored `include/config.local.h`.
- Components are added only when a milestone needs them.

---

## Milestone 1 — Project skeleton & Serial bring-up ✅

Done in code: `platformio.ini` (RGBW, RGB, native-test, and on-device-test environments); validated pin/LED configuration; a non-blocking Serial status line; a low-brightness red/green/blue/white/off + chase LED test. The PC suite retains the original 12 bring-up and 7 SEN66 tests alongside the Milestone 3 tests.

Remaining: the hardware checklist in [README.md](README.md#milestone-1-hardware-checklist-pending--board-not-yet-connected).

## Milestone 2 — SEN66 driver & Serial telemetry ✅ code done; hardware pending

Goal: reliably read all nine SEN66 values and print them, handling missing, warming-up, and faulty sensors without blocking.

- Use Sensirion's official [`arduino-i2c-sen66`](https://github.com/Sensirion/arduino-i2c-sen66) library, pinned to a specific version. Its default I2C address is **0x6B**.
- Initialize `Wire` on SDA 6 / SCL 7 with an I2C timeout, so a missing or stuck sensor can't hang the loop.
- Use timed states for reset → settle → start measurement → warm-up → reading → error/backoff → retry. Do **not** copy the library example's `delay(1200)` / `while (!Serial)` startup. Measure the library's internal command delays and keep them within the per-loop limit.
- Read every **~1 s**. Poll the data-ready flag rather than assuming a fixed cadence.
- Values and units:
  - PM1.0 / PM2.5 / PM4 / PM10: µg/m³
  - CO₂: ppm
  - Temperature: °C
  - Relative humidity: %
  - VOC index and NOx index: unitless Sensirion indices
- Track validity separately for each value and record when the last good reading was taken. Treat sensor "unknown" placeholder values, the start-up warm-up period, and CRC/read failures as **unavailable** — never as zero or as clean air.
- Log each parsed reading and any errors to Serial. A missing sensor must not stop the LEDs or the status line.
- **Tests (no hardware):** a fake I2C transport that simulates delayed readiness, reset/retry timing, placeholder values, CRC errors, stale data, failure → recovery, and `millis()` rollover.
- **Hardware check:** real readings look plausible (e.g. CO₂ rises when you breathe near the sensor). Measure the worst loop time with the sensor attached. Check that the 3.3 V supply holds up at the sensor's 350 mA peak.

The implementation keeps the Milestone 1 LED diagnostic active while the sensor starts and reports readings. The official Sensirion Arduino library is pinned to 1.3.1; simple reset/start commands are sent directly over `Wire` so the library's built-in 1200 ms reset and 50 ms start delays do not block the main loop. Its data-ready/read API has fixed 20 ms waits, which are scheduled outside the loop and bounded by the I2C timeout.

## Milestone 3 — Transparent scoring, status LEDs, dimming policy ✅ code done; hardware pending

### Scoring (research summary)

The EPA AQI covers outdoor **PM, ozone, CO, SO₂ and NO₂**, not CO₂ or Sensirion VOC/NOx indices. The official particle AQI uses **24-hour averages**; AirNow's "NowCast" uses several hours of data. The monitor reports two **separately named** results:

1. **PM2.5 AQI (indoor estimate):** apply the EPA's **2024-revised** breakpoints, truncation and rounding to a rolling 10-minute sample average. Withhold the estimate until a full window has elapsed, starting over after invalid data or a stale gap. It is not the official daily AQI or NowCast.
2. **Indoor status (worst pollutant):** score the latest fresh PM2.5 sample with the EPA concentration bands, and CO₂, VOC, and NOx with separate configurable ventilation/event thresholds. Report the worst severity and its pollutant. This result can appear before the PM2.5 AQI estimate: all four pollutant readings must be valid and fresh, but the LEDs do not wait for the full PM2.5 window. On a drop, hysteresis keeps the LEDs from flickering at a boundary. Temperature and humidity do not affect the status.

The [README](README.md#scoring-and-status-lights) documents the thresholds, tie order, and patterns. Milestone 4 will publish available raw values unchanged.

### Status LEDs

- Use green → yellow → orange → red → purple (purple also covers Hazardous PM2.5). Use distinct patterns for Not Ready (warming up, missing/stale readings), No Sensor (address NACK), and Fault (other driver errors).
- Every pixel shows the same status, so the code works on the 4-pixel strip and the 2×2 matrix without any spatial mapping. On RGBW pixels, the white channel stays off for status colors.
- Keep the color/white/chase diagnostic available through a build-time setting.

### Dimming policy and tests (no hardware)

- Filter lux and apply hysteresis between brightness bands. Allow a configurable dark-room minimum, including off. Use a separate dim fallback when lux is missing or stale. The Milestone 3 VEML7700 stub always reports lux unavailable, so firmware uses the dim fallback.
- Test PM2.5 breakpoints, truncation/rounding, invalid inputs, full-window readiness, rolling expiration, and rollover.
- Test pollutant severity and tie order, invalid/stale data, hysteresis, RGB/RGBW rendering, and synthetic lux including fallback and off mode.

## Milestone 3.5 — VEML7700 ambient light sensor

- Replace the Phase 3 stub with an optional [VEML7700](https://learn.adafruit.com/adafruit-veml7700/overview) driver on the existing I2C bus; no extra GPIO. Check the VEML7700's `0x10` address against the SEN66's `0x6B`, the combined bus pull-ups, and the breakout's power requirements.
- Use timers for integration and retries, not delays. Supply timestamped lux to the existing policy; keep the dim fallback if the sensor is missing, invalid, or stale. Exercise integration timing, errors, unplug/recovery, and rollover against a fake transport.
- On the board, verify that both sensors can share the bus and that transitions between dark and bright rooms work without disrupting SEN66 readings, LEDs, or Serial. Check the measured worst loop time.
- Mount the sensor facing away from the status LEDs to avoid feedback. Disable or cover the breakout's power LED. No sunset scheduling or location lookup.

## Milestone 4 — Wi-Fi, MQTT & Home Assistant

### How MQTT fits together

An MQTT **broker**, such as [Mosquitto](https://mosquitto.org/), is a small server that relays messages. The firmware *publishes* to it; your Python script and Home Assistant *subscribe*. Both connect to the broker, not to the device directly. Plan:

1. Run Mosquitto locally (on the PC or Mac Mini). Use a small **Python [paho-mqtt](https://pypi.org/project/paho-mqtt/)** script that subscribes, checks each message against the expected format, and prints or saves the values. It is tested first against sample messages, then against the real device.
2. Later, run **Home Assistant on the Mac Mini** with its [MQTT integration](https://www.home-assistant.io/integrations/mqtt/) pointed at the same broker. The device appears automatically through MQTT discovery.

### Firmware

- Wi-Fi reconnects using events, with timed backoff; no blocking `WiFi.begin()` wait loops. Use an MQTT client that works with the pinned ESP32 Arduino core. Check that a broker that can't be reached doesn't exceed the per-loop time limit (see *Timing* above).
- Publish one **versioned JSON message** about every 10–60 s (configurable). It contains:
  - available raw sensor values from the nine SEN66 fields
  - per-value validity
  - sensor state and data age
  - PM2.5 AQI estimate, plus its averaging window
  - indoor status, plus the pollutant causing it
  - lux and LED brightness, when the VEML7700 is enabled
- Omit unavailable measurements and derived scores, including the PM2.5 estimate before its full window and indoor status when Not Ready. Do not send nulls, numeric placeholders, or an unavailable status as a score; retain separate validity and sensor-state metadata.
- **Home Assistant discovery:** one entity per raw reading, with appropriate `device_class`, `unit_of_measurement`, and `state_class: measurement`, so Home Assistant records long-term statistics for trend graphs. Add separate entities for the AQI estimate and indoor status.
  - Discovery uses stable unique IDs based on the chip ID.
  - VOC/NOx indices have no unit, and their device class must not imply a gas concentration.
- **Availability:** a retained online/offline topic with an MQTT Last Will. Discovery is sent again on reconnect and when Home Assistant restarts. Measurement messages expire, so old data isn't shown as current.
- **Optional remote brightness/off override** through an MQTT number/select entity. Invalid commands are rejected, and there is an explicit "auto" (return to lux dimming) option.
- Credentials go only in the gitignored `config.local.h` and are never logged. The broker uses username/password authentication on the trusted LAN and is not exposed to the internet.
- Serial logging and the LEDs keep working whenever Wi-Fi, the broker or Home Assistant is unavailable.

### Tests

- **No hardware:** exact JSON format, units and omission of unavailable readings/scores; discovery messages and IDs; reconnect/backoff timing; override command parsing and expiry; Python validator against sample messages.
- **Hardware:** unplugging and restoring the broker or Wi-Fi does not stall the LEDs or sensor; entities appear in Home Assistant, update, and graph over time; restarting Home Assistant re-creates them; the Python script receives every field.

---

## Sources

- EPA AQI basics and pollutants: <https://www.airnow.gov/aqi/aqi-basics/>
- Daily AQI vs NowCast averaging: <https://www.airnow.gov/aqi/aqi-basics/using-air-quality-index/>
- 2024 PM NAAQS / AQI revision: <https://www.epa.gov/pm-pollution/final-reconsideration-national-ambient-air-quality-standards-particulate-matter-pm>
- EPA AQI calculation and breakpoints: [AirNow Technical Assistance Document](https://www.airnow.gov/publications/air-quality-index/technical-assistance-document-for-reporting-the-daily-aqi/) and [40 CFR Part 58, Appendix G](https://www.law.cornell.edu/cfr/text/40/appendix-G_to_part_58)
- Sensirion SEN66: <https://sensirion.com/products/catalog/SEN66> and driver <https://github.com/Sensirion/arduino-i2c-sen66>
- Sensirion VOC/NOx index algorithm: <https://github.com/Sensirion/gas-index-algorithm>
- Home Assistant MQTT & discovery: <https://www.home-assistant.io/integrations/mqtt/>
