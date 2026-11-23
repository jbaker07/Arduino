# embedded_telemetry_demo

Arduino firmware that blinks a heartbeat LED, reads a debounced push button with short and long press actions, streams telemetry over UART once per second, and accepts text commands over the same serial link to change its behavior at runtime.

The application logic in `app.cpp` talks only to the small hardware abstraction layer in `hal.h`. `hal_arduino.cpp` is the only file that calls the Arduino API, so the logic can be compiled and exercised off target with a stub HAL.

## Behavior

### Heartbeat LED

- Uses `LED_BUILTIN` (pin 13 on most AVR boards).
- Toggles every 500 ms by default.
- `BLINK=<ms>` changes the interval at runtime. Values from 50 to 2000 ms are accepted.
- Timing uses `millis()` comparisons, so the main loop never blocks.

### Button

- Momentary push button between digital pin 2 and GND, using the internal pull-up.
- Software debounce: a new state counts only after the input has been stable for 30 ms.
- Press length is measured on release.
- **Short press** (under 800 ms) increments the press counter:

  ```text
  [BTN] Short press, count=1
  ```

- **Long press** (800 ms or longer) toggles periodic telemetry on or off:

  ```text
  [BTN] Long press: telemetry DISABLED
  ```

### Telemetry

While telemetry is on, the board sends one line per second with uptime, press count, blink interval and telemetry state:

```text
t=1000 ms, presses=0, blink=500 ms, telemetry=ON
```

### Serial commands

Commands are plain text lines ending in `\n` or `\r`. A line longer than 63 characters is discarded with `[ERR] Command too long, discarded`.

| Command | Effect | Reply |
|---------|--------|-------|
| `STATS` | Prints a one-off status line | `[STATS] t=2270 ms, presses=1, blink=250 ms, telemetry=ON` |
| `RESET` | Sets the press counter to 0 | `[CMD] Press count reset to 0` |
| `BLINK=<ms>` | Sets the LED interval (50 to 2000 ms) | `[CMD] Blink interval set to 250 ms` |
| `TELEMETRY=ON` | Turns periodic telemetry on | `[CMD] Telemetry enabled` |
| `TELEMETRY=OFF` | Turns periodic telemetry off | `[CMD] Telemetry disabled` |

Invalid input gets an `[ERR]` line, for example `[ERR] BLINK out of range (50..2000)` or `[ERR] Unknown command. Use STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF`.

## Hardware

- An Arduino-compatible board with `LED_BUILTIN`
- One momentary push button from D2 to GND (no external resistor needed)

## Build and run

1. Open `embedded_telemetry_demo/embedded_telemetry_demo.ino` in the Arduino IDE. The IDE compiles the `.cpp` files in the same folder with it.
2. Select the board and port, then upload.
3. Open the Serial Monitor at **115200 baud** with line ending set to Newline.

On boot the firmware prints:

```text
embedded_telemetry_demo started
Commands: STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF
```

## Layout

| File | Purpose |
|------|---------|
| `embedded_telemetry_demo.ino` | `setup()` and `loop()`, which call into the HAL and the app |
| `app.h`, `app.cpp` | LED timing, button debounce and press classification, telemetry, command parser |
| `hal.h` | HAL interface: time, LED, button, UART |
| `hal_arduino.cpp` | HAL implementation on the Arduino API |
