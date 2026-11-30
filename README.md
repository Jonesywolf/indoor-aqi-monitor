# Indoor AQI Monitor

Firmware for a standalone indoor air-quality monitor: an **ESP32-C3 SuperMini**, a **Sensirion SEN66** sensor over I2C, and an addressable-LED status indicator. Readings will be published to **Home Assistant** over MQTT.

**Current status: Milestone 1** — project skeleton, non-blocking Serial output, and LED test patterns. See [ROADMAP.md](ROADMAP.md) for the later milestones: SEN66, scoring and dimming, then Wi-Fi/MQTT.

## Hardware (provisional — not yet verified on a board)

| Function | GPIO | Notes |
| --- | --- | --- |
| LED data | 3 | Temporary: 4 × SK6812 **RGBW** (GRBW order). Final: 2×2 WS2812B **RGB** (GRB order). |
| I2C SDA | 6 | Reserved for SEN66 (Milestone 2) and optional VEML7700 (Milestone 3) |
| I2C SCL | 7 | Same bus |
| USB | 18/19 | Native USB CDC Serial and flashing — do not reuse |

Wiring notes:

- ESP32-C3 logic is 3.3 V. Many WS2812B/SK6812 parts powered at 5 V need a 3.3 V→5 V level shifter (e.g. 74AHCT125) on the data line to be reliable.
- Add a ~330 Ω series resistor on the data line near the first LED. Add a bulk capacitor (e.g. 100–1000 µF) across the LED supply. Use a common ground between the LEDs, the board, and every supply.
- Size the LED supply for full brightness, about 60–80 mA per pixel at full white. Software brightness limiting is not a substitute for adequate power.
- Avoid strapping pins (GPIO 2, 8, 9) for new external connections, and check your SuperMini's silkscreen.
- SEN66 (Milestone 2) needs **3.3 V at up to 350 mA peak** per Sensirion. Check that the SuperMini regulator can supply that alongside everything else; otherwise use an external 3.3 V regulator.

## Configuration

All hardware settings live in [include/config.h](include/config.h). They are validated at compile time, for example rejecting USB pins or a color order that doesn't match the channel count.

To override settings without editing tracked files, copy [include/config.local.example.h](include/config.local.example.h) to `include/config.local.h`. That file is gitignored; Wi-Fi/MQTT credentials will also go there in Milestone 4.

| Setting | Default | Meaning |
| --- | --- | --- |
| `AQI_LED_PIN` | 3 | LED data GPIO |
| `AQI_LED_COUNT` | 4 | Number of pixels |
| `AQI_LED_RGBW` | 1 | 1 = 4-channel RGBW, 0 = 3-channel RGB |
| `AQI_LED_ORDER` | `NEO_GRBW` / `NEO_GRB` | NeoPixel color order constant |
| `AQI_LED_BRIGHTNESS` | 24 | Brightness cap 0–255 (0 = LEDs off) |
| `AQI_I2C_SDA_PIN` / `AQI_I2C_SCL_PIN` | 6 / 7 | Reserved I2C bus |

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
Indoor AQI Monitor - Milestone 1 bring-up
LED: GPIO 3, 4 x RGBW, brightness 24/255
I2C reserved: SDA 6, SCL 7
[status] uptime=5s led=6/9:chase gpio=3 4xRGBW bright=24 worst_loop=38us
```

The LEDs step once per second through **red → green → blue → white → off**, then a single lit pixel **chasing** from pixel 0 to the last. On RGBW strips, "white" uses only the dedicated white channel; on RGB it mixes R+G+B. `worst_loop` is the longest single `loop()` pass since the previous status line, used to catch blocking code in later milestones.

## Tests

The hardware-independent logic lives in [lib/MonitorCore](lib/MonitorCore). The same suite in [test/test_core](test/test_core) runs on your PC and on the board.

```text
pio test -e native                            # on the PC, no hardware
pio test -e esp32-c3-test                     # on a bare board over USB (no LEDs/sensor needed)
```

- `native` needs a desktop GCC. On this machine it was installed with `winget install BrechtSanders.WinLibs.POSIX.UCRT --scope user`; restart VS Code or the terminal afterwards so `g++` is on PATH.
- To compile the on-device tests without a board, run `pio test -e esp32-c3-test --without-uploading`. It builds, then stops with "Please specify `test_port`", which is expected.

## Milestone 1 hardware checklist (pending — board not yet connected)

- [ ] Serial output appears on boot and when the monitor is attached later; the board keeps running with no USB host.
- [ ] Red/green/blue appear in the right colors. If red and green are swapped, the color order is wrong.
- [ ] The white step lights only the white LED die on SK6812 RGBW.
- [ ] The chase visits exactly `AQI_LED_COUNT` pixels in physical order.
- [ ] Brightness 24/255 is comfortable; the LEDs stay cool and the supply stays stable.
- [ ] `pio test -e esp32-c3-test` passes on the board.
- [ ] After moving to the WS2812B matrix: the RGB build shows correct colors on all four pixels.
