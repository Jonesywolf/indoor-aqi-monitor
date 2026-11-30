# Roadmap

Development happens in milestones that can each be verified independently. Each milestone separates work that can be done and tested **without hardware** from checks that need the **physical parts**, so progress doesn't wait for every component to arrive.

| Milestone | Can complete without hardware | Needs hardware later |
| --- | --- | --- |
| 1. Skeleton & bring-up ✅ code done | Host tests, RGBW + RGB firmware builds | Bare board (Serial, on-device tests); SK6812 strip (colors/order) |
| 2. SEN66 & Serial telemetry ✅ code done | Sensor state machine and parsing against a fake transport | SEN66 + adequate 3.3 V supply |
| 3. Scoring, status LEDs, dimming | AQI / indoor-status / lux-dimming policy tests | VEML7700; final 2×2 WS2812B matrix |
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
- `src/hal/`: thin hardware adapters for LEDs, SEN66, and VEML7700.
- `src/services/`: Wi-Fi and MQTT (Milestone 4).
- `src/app/`: orchestration only.
- Configuration is in `include/config.h`; local overrides and secrets go in the gitignored `include/config.local.h`.
- Components are added only when a milestone needs them.

---

## Milestone 1 — Project skeleton & Serial bring-up ✅

Done in code: `platformio.ini` (RGBW, RGB, native-test, and on-device-test environments); validated pin/LED configuration; a non-blocking Serial status line; a low-brightness red/green/blue/white/off + chase LED test. The PC suite has 19 tests: 12 for Milestone 1 and 7 for SEN66.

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

## Milestone 3 — Transparent scoring, status LEDs, ambient dimming

### Scoring (research summary)

The EPA AQI covers outdoor **PM, ozone, CO, SO₂ and NO₂**. It does not cover CO₂ or Sensirion VOC/NOx indices. The official particle AQI uses **24-hour averages**; AirNow's "NowCast" uses several hours of data. VOC/NOx indices are **relative**: they adapt to the room's recent baseline (VOC index 100 ≈ typical background) and are not concentrations. So taking the maximum of a PM2.5 AQI, a CO₂ ppm figure and a VOC index would compare unlike quantities. Instead the firmware will report two **separately named** results:

1. **PM2.5 AQI (estimate):** the EPA PM2.5 breakpoint method on a short rolling average, such as 10 minutes, documented in the payload. It is labeled as an *indoor estimate*, not official daily AQI or NowCast.
   - Use the **2024-revised** PM2.5 breakpoints from the current EPA [Technical Assistance Document](https://www.airnow.gov/publications/air-quality-index/technical-assistance-document-for-reporting-the-daily-aqi/), including its truncation (0.1 µg/m³) and rounding rules. Verify the table against the document when implementing.
   - For reference, the 2024 table's "Good" range ends at 9.0 µg/m³ and "Moderate" at 35.4 µg/m³.
2. **Indoor status (worst pollutant):** each pollutant gets a severity level using its own documented thresholds. The LEDs show the worst level and the payload names which pollutant caused it.
   - PM2.5: the AQI categories above.
   - CO₂: ventilation thresholds; candidate defaults are ~800 / 1000 / 1400 / 2000 ppm. These are not health standards; find sources for the defaults and keep them configurable.
   - VOC / NOx indices: event thresholds relative to Sensirion's baseline (VOC 100, NOx 1), using Sensirion's guidance.
   - Temperature and humidity are comfort readings and do not affect air-quality status.
   - Missing or warming-up data produces a "not ready" status, never "good". Use hysteresis around thresholds to prevent flicker.

Raw values are always published unchanged (Milestone 4). These scores are for display only.

### Status LEDs

- Use EPA-style colors for severity: green → yellow → orange → red → purple. Use distinct patterns for warming-up, no sensor, and fault states.
- Every pixel shows the same status, so the code works on the 4-pixel strip and the 2×2 matrix without any spatial mapping. On RGBW pixels, the white channel stays off for status colors.

### Ambient-light dimming (VEML7700)

- Optional [VEML7700](https://learn.adafruit.com/adafruit-veml7700/overview) lux sensor on the **same I2C bus**, so no extra GPIO is needed. Before wiring, check its address against the SEN66, the bus pull-ups, and the breakout's power.
- Map lux to brightness with filtering and hysteresis. In a dark room, use a configurable minimum: very dim or off. **If the sensor is missing or its readings are stale, default to dim.** Sensor integration time is handled with timers, not delays.
- Mount it facing away from the status LEDs, so they don't brighten themselves in a loop. Disable or cover the breakout's power LED.
- No sunset scheduling or location lookup; the room's actual brightness is measured directly.

### Tests (no hardware)

- Every PM2.5 breakpoint boundary, truncation and rounding, and negative, NaN and out-of-range values.
- Per-pollutant severity, worst-pollutant selection, invalid or stale data, and hysteresis.
- Lux → brightness transitions, missing-sensor fallback, off mode, and RGB/RGBW rendering.

## Milestone 4 — Wi-Fi, MQTT & Home Assistant

### How MQTT fits together

An MQTT **broker**, such as [Mosquitto](https://mosquitto.org/), is a small server that relays messages. The firmware *publishes* to it; your Python script and Home Assistant *subscribe*. Both connect to the broker, not to the device directly. Plan:

1. Run Mosquitto locally (on the PC or Mac Mini). Use a small **Python [paho-mqtt](https://pypi.org/project/paho-mqtt/)** script that subscribes, checks each message against the expected format, and prints or saves the values. It is tested first against sample messages, then against the real device.
2. Later, run **Home Assistant on the Mac Mini** with its [MQTT integration](https://www.home-assistant.io/integrations/mqtt/) pointed at the same broker. The device appears automatically through MQTT discovery.

### Firmware

- Wi-Fi reconnects using events, with timed backoff; no blocking `WiFi.begin()` wait loops. Use an MQTT client that works with the pinned ESP32 Arduino core. Check that a broker that can't be reached doesn't exceed the per-loop time limit (see *Timing* above).
- Publish one **versioned JSON message** about every 10–60 s (configurable). It contains:
  - all nine raw sensor values
  - per-value validity
  - sensor state and data age
  - PM2.5 AQI estimate, plus its averaging window
  - indoor status, plus the pollutant causing it
  - lux and LED brightness, when the VEML7700 is enabled
- Invalid values are sent as JSON `null` or omitted — never `0` or `NaN`.
- **Home Assistant discovery:** one entity per raw reading, with appropriate `device_class`, `unit_of_measurement`, and `state_class: measurement`, so Home Assistant records long-term statistics for trend graphs. Add separate entities for the AQI estimate and indoor status.
  - Discovery uses stable unique IDs based on the chip ID.
  - VOC/NOx indices have no unit, and their device class must not imply a gas concentration.
- **Availability:** a retained online/offline topic with an MQTT Last Will. Discovery is sent again on reconnect and when Home Assistant restarts. Measurement messages expire, so old data isn't shown as current.
- **Optional remote brightness/off override** through an MQTT number/select entity. Invalid commands are rejected, and there is an explicit "auto" (return to lux dimming) option.
- Credentials go only in the gitignored `config.local.h` and are never logged. The broker uses username/password authentication on the trusted LAN and is not exposed to the internet.
- Serial logging and the LEDs keep working whenever Wi-Fi, the broker or Home Assistant is unavailable.

### Tests

- **No hardware:** exact JSON format, units and null handling; discovery messages and IDs; reconnect/backoff timing; override command parsing and expiry; Python validator against sample messages.
- **Hardware:** unplugging and restoring the broker or Wi-Fi does not stall the LEDs or sensor; entities appear in Home Assistant, update, and graph over time; restarting Home Assistant re-creates them; the Python script receives every field.

---

## Sources

- EPA AQI basics and pollutants: <https://www.airnow.gov/aqi/aqi-basics/>
- Daily AQI vs NowCast averaging: <https://www.airnow.gov/aqi/aqi-basics/using-air-quality-index/>
- 2024 PM NAAQS / AQI revision: <https://www.epa.gov/pm-pollution/final-reconsideration-national-ambient-air-quality-standards-particulate-matter-pm>
- Sensirion SEN66: <https://sensirion.com/products/catalog/SEN66> and driver <https://github.com/Sensirion/arduino-i2c-sen66>
- Sensirion VOC/NOx index algorithm: <https://github.com/Sensirion/gas-index-algorithm>
- Home Assistant MQTT & discovery: <https://www.home-assistant.io/integrations/mqtt/>
