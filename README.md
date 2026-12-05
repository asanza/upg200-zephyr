# UPG 200 pulse generator firmware

[![CI](https://github.com/asanza/upg200-zephyr/actions/workflows/ci.yml/badge.svg)](https://github.com/asanza/upg200-zephyr/actions/workflows/ci.yml)

Replacement firmware for the ELV UPG 200 universal pulse generator
(ELVjournal 1/2014, kit #1271), built on [Zephyr](https://zephyrproject.org),
and a desktop companion app that controls it over USB.

<img src="doc/images/device.jpg" alt="The UPG 200 running this firmware in pulse mode: 10.02 ms on, 10 ms off, continuous, 3.40 V" width="300" align="right">

## Features

- **Pulse mode:** on and off times from 10 µs to 99.99999 s in 10 µs steps,
  with a count of 1 to 9999 pulses, or 0 for continuous output.
- **PWM mode:** 1 Hz to 500 kHz, duty 0 to 100 %. Frequency and duty
  changes apply without glitches while the output runs. When a frequency
  can't be produced exactly, the display shows the actual one.
- **SEQ mode:** plays a sequence N times per start (0 = loop). A sequence
  is a list of pulses, or a PWM modulation table that the timer loads
  through DMA. There are three built-in sequences (a 50 Hz sine, a pulse
  ramp and SOS) and one slot in flash for your own.
- **Hardware-timed edges** on TIM3 CH3. Bursts always end low.
- **Trigger input** (falling edge) that starts an armed output.
- **Front panel UI** drawn with LVGL on the 128×128 OLED. Values show in
  readable units, and a waveform preview follows the settings.
- **Shell over USB** for remote control (`dev ...`) and for uploading
  sequences (`seq ...`). Every command answers with one `ok` or `error`
  line, so scripts can use it.
- **Companion app** ([`electron/`](electron/README.md)) for Linux, Windows
  and macOS. It changes the settings, draws sequences from the device and
  from files, checks that the device can play them, and uploads them.

### Front panel

| Control | Action |
|---|---|
| TA6 (encoder push), short | start / stop the output |
| TA6, long | arm the trigger input |
| TA2, long | invert the output |
| TA6 while the board is off | switch it on |

## Hardware

- STM32F107RC, 24 MHz crystal, 72 MHz system clock
- 128×128 SSD1351 OLED on an 8-bit 8080 bus (PC0..PC14)
- Keys TA1..TA5 (PB8..PB12), encoder DR1 (PB15/PB14) with push button TA6 (PB13)
- Pulse output PC8 (open drain to +Uvar), trigger input PB0
- Output level +Uvar = 2 × DAC1 (PA4), 2..5 V
- Console on USART2 (PA2/PA3) through the on-board CP2102 (USB), 115200 8N1
- Power latch HOLD on PB1

The board definition is in [`boards/elv/pulsegen`](boards/elv/pulsegen).

## Repository layout

| Path | Contents |
|---|---|
| `src/` | firmware: pulse engine, sequences, UI, shell commands |
| `boards/elv/pulsegen/` | Zephyr board definition |
| `dts/bindings/` | devicetree bindings for the OLED bus and pulse output |
| `tests/` | unit tests for native_sim (pulse arithmetic, sequences, UI formatting) |
| `electron/` | desktop companion app |
| `scripts/seqtool.py` | command-line tool that builds and uploads sequences |
| `scripts/gen_fonts.sh` | regenerates the trimmed UI fonts |
| `west.yml` | Zephyr revision and modules |

## Building the firmware

You need the [Zephyr SDK](https://docs.zephyrproject.org/latest/develop/getting_started/index.html)
(1.0.1) and a Python virtual environment with `west`.

### A new workspace

`west.yml` pins Zephyr and pulls only the modules this firmware uses
(CMSIS, hal_stm32, LVGL):

```console
mkdir upg200 && cd upg200
python3 -m venv .venv && source .venv/bin/activate
pip install west
west init -m https://github.com/asanza/upg200-zephyr
west update
pip install -r zephyr/scripts/requirements.txt
west sdk install -t arm-zephyr-eabi

cd upg200-zephyr
west build -b pulsegen
```

### An existing Zephyr workspace

If the checkout is outside the workspace, point west at Zephyr first.
Otherwise `west build` and `west flash` are "unknown commands":

```console
source ~/zephyrproject/.venv/bin/activate
source ~/zephyrproject/zephyr/zephyr-env.sh
west build -b pulsegen
```

The image is in `build/zephyr/zephyr.hex`.

## Flashing

With a J-Link on the SWD/JTAG header ST6:

```console
west flash
```

The J-Link runner needs `pylink`, from Zephyr's Python requirements. If
`west flash` says "one or more Python dependencies were missing", the
virtual environment isn't active. If the J-Link reports a supply voltage
of 0 V, the board has switched itself off: press TA6.

Without a debug probe, use the ROM bootloader on USART1 (header PRG1, with
BOOT0 high):

```console
west flash -r stm32flash --device /dev/ttyUSBx
```

Or flash a hex file from a release:

```console
JLinkExe -device STM32F107RC -if swd -speed 4000 -autoconnect 1
J-Link> loadfile upg200-firmware-v1.0.0.hex
J-Link> r
J-Link> g
J-Link> q
```

## Tests

The firmware's pure logic runs on the host under native_sim:

```console
west twister -T tests -p native_sim/native/64
```

The companion app's library tests run in node:

```console
cd electron && npm test
```

## Companion app

![The companion app showing a PWM modulation table loaded from a file, with its parameters, playability check and waveform](doc/images/companion-app.png)

See [`electron/README.md`](electron/README.md). To run it from source:

```console
cd electron
npm install
npm start
```

To build the installers for your OS (they go to `electron/dist/`):

```console
npm run dist
```

On Ubuntu 24.04 and later, prefer the `.deb` to the AppImage. The `.deb`
sets up Chromium's sandbox helper; the AppImage can't, and may need
`--no-sandbox`. To reach the serial port, your user needs to be in the
`dialout` group.

## Continuous integration and releases

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) runs on every push
and pull request:

1. **Firmware:** sets up the west workspace from `west.yml`, installs the
   SDK's ARM toolchain, runs the native_sim tests with twister and builds
   the firmware. The artifact `firmware` holds the `.hex`, `.bin` and
   `.elf` files and a ROM report.
2. **App:** runs `npm test` and packages the app on Linux (AppImage,
   `.deb`), Windows (NSIS installer) and macOS (`.dmg` for arm64 and
   x64).
3. **Release:** for a tag `v*`, creates a GitHub release with the firmware
   and all the installers. The app's version comes from the tag.

```console
git tag v1.0.0
git push origin v1.0.0
```

### Signing

Without signing secrets, CI builds the apps unsigned. That works, but
Windows SmartScreen warns about an "unknown publisher", and macOS
Gatekeeper blocks the app until it's allowed under *System Settings ›
Privacy & Security*. To sign, add these repository secrets (*Settings ›
Secrets and variables › Actions*):

| Secret | Used for |
|---|---|
| `WIN_CERT_PFX` | Windows code signing certificate, `.pfx`, base64 encoded |
| `WIN_CERT_PASSWORD` | its password |
| `MAC_CERT_P12` | Apple "Developer ID Application" certificate, `.p12`, base64 encoded |
| `MAC_CERT_PASSWORD` | its password |
| `APPLE_ID` | Apple ID of the developer account, for notarization |
| `APPLE_APP_SPECIFIC_PASSWORD` | an app-specific password for that Apple ID |
| `APPLE_TEAM_ID` | the developer team ID |

Encode a certificate with `base64 -w0 cert.p12`.

## License

Apache-2.0 (see the SPDX headers in the sources).
