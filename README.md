# Taptic Time — Pebble Watchapp (All 7 Platforms)

![Taptic Time Banner](store/banner-720x320.png)

🦯 **Taptic Time** is a free, open-source native C Pebble watchapp made with care for **blind, visually impaired, low-vision, and disabled users** — and anyone who wants to feel the time discreetly in the dark, in a quiet room, or with gloves on.

Inspired by my original Fitbit clockface ([czandor/Taptic-Time-Clockface-Fitbit](https://github.com/czandor/Taptic-Time-Clockface-Fitbit)), rebuilt from scratch for **all 7 Pebble hardware generations**:
- **Pebble Time 2** (`emery`, 200×228 color, heart rate + speaker)
- **Pebble Round 2** (`gabbro`, 260×260 round color, battery + speaker)
- **Core 2 Duo** (`flint`, 144×168 monochrome, battery + speaker)
- **Pebble 2 HR** (`diorite`, 144×168 monochrome, heart rate)
- **Pebble Time / Time Steel** (`basalt`, 144×168 color, battery)
- **Pebble Time Round** (`chalk`, 180×180 round color, battery)
- **Pebble Classic / Steel** (`aplite`, 144×168 monochrome, battery)

**Download latest release:** [TapticTime-1.0.0.pbw](https://github.com/czandor/Taptic-Time-Watchapp-Pebble/releases/latest) (also in `dist/TapticTime-1.0.0.pbw` with `dist/SHA256SUMS.txt`)

## Live Demo (APNG)

![Taptic Time Demo](store/taptic-time-demo.png)

## Why a Watchapp?

On Pebble, physical buttons (`UP`, `DOWN`, `SELECT`) are reserved for watchapps. Physical buttons can be trusted blindly with 100% certainty — no fragile touchscreen guesses or accidental sleeve taps — and a Pebble watchapp stays open indefinitely just like a watchface until you press `BACK`.

- **Quick Launch friendly:** Bind **Taptic Time** to a Quick Launch button shortcut so you can open it blindly from anywhere.
- **Launch micro-buzz & long-press safety:** Opening the app gives a gentle micro-buzz. Long-pressing **any** button (`UP`, `DOWN`, or `SELECT`) while already inside cleanly cancels anything active and replays that exact same launch buzz, so your Quick Launch gesture always behaves identically.

## Controls

- **UP:** Immediately reads out the current time (hours `12:`, pause, minutes `:26`). Follows your watch's 12h/24h setting automatically.
- **DOWN:**
  - *Heart Rate watches (`emery`, `diorite`):* Starts a live heart rate measurement (double nudge + blinking heart, 20s battery-safe timeout with a long-ending triple buzz). As soon as a fresh reading locks in, the sensor returns to factory sampling and immediately dictates your BPM over a giant pulsing heart. Press `DOWN` again while measuring to stop immediately and read your last stored BPM instead.
  - *Battery watches (`gabbro`, `flint`, `basalt`, `chalk`, `aplite`):* Immediately reads out your battery percentage with a large flashing battery icon (red ≤15%, yellow <70%, green ≥70%; halftone shade pulse on monochrome).
- **SELECT (speaker watches: `emery`, `gabbro`, `flint`):** Toggles one-shot **Speaker Beep Mode** (yellow speaker icon next to the middle button). Plays the next readout as clear musical chimes, then automatically returns to silent vibration.
- **BACK:** Cancels an ongoing readout or live HR measurement while staying in the app; exits the app when idle.

## Tactile & Audio Encoding

- **Single pulse** = `1` *(high note in beep mode)*
- **Double pulse** = `10` *(mid note in beep mode)*
- **Triple pulse** = `100` *(low note in beep mode — fast even for 100+ BPM or 100% battery)*

Examples:
- **12:26** → `double, single, single` · *pause* · `double, double, single, single, single, single, single, single`
- **78 BPM** → `7× double` · `8× single`
- **125 BPM** → `triple` · `2× double` · `5× single`
- **100%** → `triple`

## Screenshots

| Pebble Time 2 (`emery`) | Hour Zoom (`12:`) | Minute Zoom (`:26`) | Heart Rate (`78`) | Beep Mode (`SELECT`) |
| :---: | :---: | :---: | :---: | :---: |
| ![Emery Main](store/emery-01-main.png) | ![Emery Hour](store/emery-02-zoom-hour.png) | ![Emery Minute](store/emery-03-zoom-minute.png) | ![Emery HR](store/emery-04-zoom-hr.png) | ![Emery Beep](store/emery-05-beep-mode.png) |

| Pebble Round 2 (`gabbro`) | Round 2 Battery (`80`) | Core 2 Duo (`flint`) | Pebble 2 HR (`diorite`) | Pebble Time (`basalt`) | Pebble Time Round (`chalk`) | Pebble Steel (`aplite`) |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| ![Gabbro Main](store/gabbro-01-main.png) | ![Gabbro Bat](store/gabbro-04-zoom-battery.png) | ![Flint Main](store/flint-01-main.png) | ![Diorite HR](store/diorite-04-zoom-hr.png) | ![Basalt Bat](store/basalt-04-zoom-battery.png) | ![Chalk Main](store/chalk-01-main.png) | ![Aplite Bat](store/aplite-04-zoom-battery.png) |

## Building

Requires Pebble SDK 4.44+ (Rebble / Core Devices toolchain):

```bash
pebble build
pebble install --emulator emery
```

## Support

Taptic Time is completely free forever — no ads, no tracking, no accounts. If it helps you or someone you care about, you can support my work here:

[☕ Donate via PayPal](https://czandor.hu/paypal/taptic)
