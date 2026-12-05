# pulsegen companion

A desktop app for the pulsegen firmware, over the board's USB serial port
(the same shell as `scripts/seqtool.py`):

- **Device:** mode, pulse and PWM settings, sequence and repeat, level,
  arm and invert, start and stop. It polls four times a second, so changes
  made on the front panel show up here too.
- **Sequences on the device:** the stored one and the built-ins, read back
  and drawn. You can play one, export its values, save its image, or make
  an editable copy.
- **Sequences from files:** number lists (as seqtool reads them) or `.pseq`
  images. Set the type, time base, carrier and sample rate and see the
  result and whether the device can play it, then upload it.

The plot shows one pass. Scroll to zoom, drag to pan, double-click to fit.
Zoomed far enough into a table, it draws the PWM carrier itself.

## Run

```
cd electron
npm install
npm start
```

Click **Connect…** and choose the board's port (a CP2102, `/dev/ttyUSB0`
on Linux). On Linux your user needs access to it (the `dialout` group on
most distributions).

On Ubuntu 24.04 and later, Electron may stop with "The SUID sandbox helper
binary was found, but is not configured correctly". Give the helper the
rights it needs, once after each `npm install`:

```
sudo chown root:root node_modules/electron/dist/chrome-sandbox
sudo chmod 4755 node_modules/electron/dist/chrome-sandbox
```

## Files

A number list is plain text: numbers separated by spaces, commas or line
breaks, `#` starts a comment.

- pulse list: high and low pairs, in ticks of the time base
- table: one duty value per sample, 0 to 2^bits (2^bits is 100 %)

**Export values** writes a list with a header comment that records the
parameters, so it opens again with the same settings.

## Firmware protocol

The app uses these shell commands. Each command answers with one `ok …`
or `error <errno> <text>` line.

- `dev get | set <key> <value> | start | stop | echo <0|1>`: settings and
  output, answered with the state as JSON (`src/remote_shell.c`)
- `seq list | read <index> <offset> | erase | write <offset> <base64> | commit`:
  sequences (`src/seq_shell.c`). The image format is in `src/seq_image.h`.

The app turns the shell echo off while it is connected and back on when
it disconnects.

## Layout and tests

- `main.cjs`: the window and the serial port chooser
- `preload.cjs`: the bridge for the port chooser
- `app/`: the page
  - `lib/image.js`: image format and CRC
  - `lib/prepare.js`: the device's playability checks
  - `lib/shell.js`, `lib/device.js`: protocol
  - `lib/plot.js`: waveform view

`npm test` runs the library tests in node. They check the image encoder
against images from `seqtool.py` and one served by the device, the
playability checks against the device's answers, and the protocol against
a fake shell.
