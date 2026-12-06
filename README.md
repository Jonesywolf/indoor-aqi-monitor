# Indoor AQI Monitor

Firmware for a standalone indoor air-quality monitor: an **ESP32-C3 SuperMini**, a **Sensirion SEN66** sensor over I2C, and an addressable-LED status indicator. Readings will be published to **Home Assistant** over MQTT.

**Current status: Milestone 3 code complete** — SEN66 telemetry, indoor scoring, status LEDs, and the dimming policy are implemented. The lux input is stubbed, so the LEDs use dim fallback brightness. Physical sensor, color, supply, and loop-timing checks remain pending. See [ROADMAP.md](ROADMAP.md) for the VEML7700 integration in Milestone 3.5 and Wi-Fi/MQTT in Milestone 4.

## Hardware (provisional — not yet verified on a board)

| Function | GPIO | Notes |
| --- | --- | --- |
| LED data | 3 | Temporary: 4 × SK6812 **RGBW** (GRBW order). Final: 2×2 WS2812B **RGB** (GRB order). |
| I2C SDA | 6 | SEN66; optional VEML7700 will share this bus in Milestone 3.5 |
| I2C SCL | 7 | Same bus |
| USB | 18/19 | Native USB CDC Serial and flashing — do not reuse |

Wiring notes:

With power disconnected, wire by signal name (not wire color alone):

| Connection | Wire to |
| --- | --- |
| SEN66 pin 1, VDD | Regulated **3.3 V** (±5%), capable of at least 350 mA peak for the sensor |
| SEN66 pin 2, GND | Common ground |
| SEN66 pin 3, SDA | SuperMini GPIO 6 |
| SEN66 pin 4, SCL | SuperMini GPIO 7 |
| SEN66 pins 5 and 6, NC | Leave unconnected |
| LED 5 V and GND | Suitable 5 V supply and common ground |
| LED DIN (first pixel) | SuperMini GPIO 3, through a 3.3 V→5 V level shifter and ~330 Ω series resistor near DIN |

The SEN66 pin numbers and optional cable colors are in [Sensirion's wiring guide](https://github.com/Sensirion/arduino-i2c-sen66#connect-the-sensor); check the connector orientation before applying power. If using a breakout, follow its labels and supply specifications instead of assuming its connector pin numbering matches the bare sensor.

- Use an external regulated 3.3 V sensor supply unless the SuperMini's regulator is known to handle the sensor's 350 mA peak **plus** the board's own load. Connect its ground to the SuperMini ground; do not connect independent regulator outputs together. Never apply 5 V to the bare SEN66 supply.
- I2C needs SDA and SCL pull-ups to **3.3 V**, not 5 V. If none are fitted, add one approximately 4.7 kΩ resistor from each line to 3.3 V; check existing breakout pull-ups first.
- ESP32-C3 logic is 3.3 V. Many 5 V WS2812B/SK6812 parts need a level shifter such as a 5 V-powered 74AHCT125 for reliable data; connect its ground to common ground and configure its output enable according to its datasheet.
- Add a bulk capacitor (e.g. 100–1000 µF, rated for the supply voltage) across the LED supply. Size that supply for full brightness, about 60–80 mA per pixel at full white. Software brightness limiting is not a substitute for adequate power.
- Connect all grounds together, but do not tie independent 5 V supply outputs together or backfeed USB. Avoid strapping pins (GPIO 2, 8, 9) for new connections, and check your SuperMini's silkscreen.

## Configuration

GPIO defaults live in [include/pins.h](include/pins.h); other settings live in [include/config.h](include/config.h). They are validated at compile time, for example rejecting USB pins or a color order that doesn't match the channel count. Pin validation does not guarantee that a GPIO is exposed or safe on a particular SuperMini board.

To override settings without editing tracked files, copy [include/config.local.example.h](include/config.local.example.h) to `include/config.local.h`. That file is gitignored; Wi-Fi/MQTT credentials will also go there in Milestone 4.

| Setting | Default | Meaning |
| --- | --- | --- |
| `AQI_LED_PIN` | 3 | LED data GPIO |
| `AQI_LED_COUNT` | 4 | Number of pixels |
| `AQI_LED_RGBW` | 1 | 1 = 4-channel RGBW, 0 = 3-channel RGB |
| `AQI_LED_ORDER` | `NEO_GRBW` / `NEO_GRB` | NeoPixel color order constant |
| `AQI_LED_BRIGHTNESS` | 24 | Brightness cap 0–255 (0 = LEDs off) |
| `AQI_LED_FALLBACK_BRIGHTNESS` | 4 | Status brightness when lux is unavailable or stale, limited by the cap |
| `AQI_LED_DARK_BRIGHTNESS` | 4 | Minimum for valid low lux; 0 turns status LEDs off in the dark |
| `AQI_LED_DIAGNOSTIC` | 0 | 1 runs the diagnostic color/white/chase at the configured cap instead of status lights |
| `AQI_I2C_SDA_PIN` / `AQI_I2C_SCL_PIN` | 6 / 7 | I2C bus |
| `AQI_SEN66_I2C_ADDRESS` | `0x6B` | SEN66 I2C address |
| `AQI_I2C_TIMEOUT_MS` | 30 | Maximum I2C transaction timeout |
| `AQI_MAX_SENSOR_OPERATION_US` | 75000 | SEN66 service-time overrun warning threshold |

**Switching to the WS2812B matrix:** build the `esp32-c3-supermini-rgb` environment, or set `AQI_LED_RGBW 0` in `config.local.h`. No code changes are needed.

## Build, upload, monitor

PlatformIO's VS Code extension works, or use the CLI (`pio` is at `%USERPROFILE%\.platformio\penv\Scripts\platformio.exe` if it isn't on PATH):

```text
pio run -e esp32-c3-supermini                 # RGBW test LEDs
pio run -e esp32-c3-supermini-rgb             # final WS2812B matrix
pio run -e esp32-c3-supermini -t upload
pio device monitor
```

Expected Serial output (115200 baud). Status lines repeat every 5 s, so a monitor attached late still sees the configuration:

```text
Indoor AQI Monitor - Milestone 3 scoring and status LEDs
LED: GPIO 3, 4 x RGBW, brightness 4/255
SEN66: I2C address 0x6B, SDA 6, SCL 7, timeout 30 ms
[sensor] reset sent; settling
[sensor] continuous measurement started; warming up
[sensor] pm1=1.2ug/m3 pm2.5=4.5ug/m3 pm4=7.8ug/m3 pm10=10.1ug/m3 co2=800.0ppm temperature=25.0C humidity=45.7% voc_index=-- nox_index=--
[status] uptime=5s sensor=measuring indoor=not-ready cause=-- pm2.5_aqi_estimate_10min=-- led=status gpio=3 4xRGBW bright=4 worst_loop=40123us
```

For board bring-up, set `AQI_LED_DIAGNOSTIC` to `1` in your local config and rebuild. The LEDs then step once per second through **red → green → blue → white → off**, followed by a single lit pixel **chasing** from pixel 0 to the last. On RGBW strips, diagnostic white uses only the dedicated white channel; on RGB it mixes R+G+B. `worst_loop` is the longest single `loop()` pass since the previous status line.

The SEN66 is reset and started using timed states, then its data-ready flag is checked without waiting in a loop. New values are read about once per second. The nine values are PM1.0/2.5/4/10 (µg/m³), CO₂ (ppm), temperature (°C), humidity (%), and unitless VOC/NOx indices. Unknown sensor placeholders and stale or failed readings print as `--`; the status line reports `sensor=stale` when every last-good value has expired, and each value's last-good timestamp is tracked independently. A missing sensor is retried after 5 seconds without stopping the LEDs or Serial status. Sensirion's driver waits 20 ms per data-ready/read command; the normal path can therefore add about 40 ms to one loop pass. I2C calls have a 30 ms timeout, and SEN66 service overruns above 75 ms are logged.

## Scoring and status lights

**PM2.5 AQI estimate:** `pm2.5_aqi_estimate_10min` uses the 2024 revised [EPA PM2.5 breakpoints](https://www.airnow.gov/publications/air-quality-index/technical-assistance-document-for-reporting-the-daily-aqi/) on a rolling 10-minute sample average. The average is truncated to 0.1 µg/m³ before interpolation, then the index is rounded to the nearest integer. Above 500, the last band is extrapolated as EPA specifies. PM2.5 values outside the supported 0–1000 µg/m³ range are not scored. The estimate is `--` until a full window has elapsed; invalid samples and gaps of 3 seconds or more restart the window. This is an indoor estimate, not the official daily AQI or NowCast.

**Indoor status:** The LEDs use the latest PM2.5, CO₂, VOC, and NOx readings, not the 10-minute estimate. Once all four are valid and fresh, the worst severity wins; ties resolve in this order: PM2.5, CO₂, VOC, NOx. Temperature and humidity are telemetry only. All pixels show the same color; the RGBW white channel stays off.

| Pollutant / config | Moderate (yellow) | Elevated (orange) | Poor (red) | Very poor (purple) |
| --- | ---: | ---: | ---: | ---: |
| PM2.5 (µg/m³) | 9.1 | 35.5 | 55.5 | 125.5 |
| CO₂ (`AQI_CO2_THRESHOLDS`, ppm) | 800 | 1000 | 1400 | 2000 |
| VOC (`AQI_VOC_THRESHOLDS`, index) | 150 | 200 | 300 | 400 |
| NOx (`AQI_NOX_THRESHOLDS`, index) | 10 | 50 | 100 | 200 |

Below the first threshold the status is Good (green), not a guarantee of safe air. A severity increases at its threshold and decreases only below that threshold minus 1.0 µg/m³ for PM2.5 or 5% for gases. The CO₂ defaults are project ventilation indicators, informed by [CDC/NIOSH](https://www.cdc.gov/niosh/ventilation/faq/index.html) and [HSE](https://www.hse.gov.uk/ventilation/using-co2-monitors.htm), not health limits. The VOC and NOx defaults are project event thresholds: [Sensirion's indices](https://github.com/Sensirion/gas-index-algorithm) are relative to the sensor's learned background (typically VOC 100 and NOx 1), not gas concentrations.

| Status | Pattern | Meaning |
| --- | --- | --- |
| Not Ready | Slow cyan blink | A scoring reading is warming up, invalid, or stale |
| No Sensor | Short blue flash | The SEN66 did not acknowledge its I2C address |
| Fault | Double magenta flash | Other I2C or SEN66 driver failure |

**Dimming:** Milestone 3 always uses the dim fallback (4/255 by default) because the light sensor is stubbed. In Milestone 3.5, valid lux will select the dark minimum, a midpoint, or the cap. Filtered lux steps up at 5 and 50 lx and down below 4 and 40 lx; stale lux (3 seconds) returns to the fallback. Setting `AQI_LED_DARK_BRIGHTNESS` to `0` will allow lights to turn off on valid low lux; use `AQI_LED_BRIGHTNESS 0` to disable LEDs regardless of lux.

## Tests

The hardware-independent logic lives in [lib/MonitorCore](lib/MonitorCore). The same suite in [test/test_core](test/test_core) runs on your PC and on the board.

```text
pio test -e native                            # on the PC, no hardware
pio test -e esp32-c3-test                     # on a bare board over USB (no LEDs/sensor needed)
```

- `native` needs a desktop GCC. On this machine it was installed with `winget install BrechtSanders.WinLibs.POSIX.UCRT --scope user`; restart VS Code or the terminal afterwards so `g++` is on PATH.
- To compile the on-device tests without a board, run `pio test -e esp32-c3-test --without-uploading --without-testing`.
- Host tests use a fake SEN66 transport for startup, readiness, stale data, and recovery. They also cover EPA breakpoint math, the rolling window, indoor status and hysteresis, RGB/RGBW status patterns, and dimming against synthetic lux.

## Milestone 1 hardware checklist (pending — board not yet connected)

- [ ] Serial output appears on boot and when the monitor is attached later; the board keeps running with no USB host.
- [ ] With `AQI_LED_DIAGNOSTIC 1`, red/green/blue appear in the right colors. If red and green are swapped, the color order is wrong.
- [ ] The white step lights only the white LED die on SK6812 RGBW.
- [ ] The chase visits exactly `AQI_LED_COUNT` pixels in physical order.
- [ ] Brightness 24/255 is comfortable; the LEDs stay cool and the supply stays stable.
- [ ] `pio test -e esp32-c3-test` passes on the board.
- [ ] After moving to the WS2812B matrix: the RGB build shows correct colors on all four pixels.

## Milestone 2 hardware checklist (pending — SEN66 not yet connected)

- [ ] Confirm the SEN66 is supplied with 3.3 V and the supply can handle its 350 mA peak current.
- [ ] Connect SEN66 SDA/SCL to GPIO 6/7 and share ground with the ESP32-C3.
- [ ] Confirm readings appear after startup and are plausible; unknown values remain `--`, never zero.
- [ ] Disconnect and reconnect the sensor; confirm the LEDs and periodic status continue and telemetry recovers.
- [ ] Observe `worst_loop` and `[timing]` logs with the sensor attached; confirm the chosen operation limit is appropriate on the actual board.

## Milestone 3 hardware checklist (pending)

- [ ] Confirm Not Ready during warm-up, No Sensor with the SEN66 unplugged, and normal status once all four scoring readings are available.
- [ ] Confirm both RGBW and RGB LEDs show uniform status colors and that the default dim fallback is visible. The RGBW white channel should stay off in status mode.
- [ ] Confirm the PM2.5 estimate appears only after a full valid 10-minute window and restarts after data loss.
