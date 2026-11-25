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

Commands are plain text lines ending in `\n`, `\r` or both. Commands are case sensitive. Spaces and tabs before and after the command are ignored, and empty lines are skipped.

A line longer than 63 characters is discarded with one `[ERR] Command too long, discarded`, and everything up to the end of that line is dropped. None of it runs, so a command hidden after 63 characters of filler (for example 64 `X` characters followed by `RESET`) does nothing.

| Command | Effect | Reply |
|---------|--------|-------|
| `STATS` | Prints a one-off status line | `[STATS] t=2270 ms, presses=1, blink=250 ms, telemetry=ON` |
| `RESET` | Sets the press counter to 0 | `[CMD] Press count reset to 0` |
| `BLINK=<ms>` | Sets the LED interval (50 to 2000 ms) | `[CMD] Blink interval set to 250 ms` |
| `TELEMETRY=ON` | Turns periodic telemetry on | `[CMD] Telemetry enabled` |
| `TELEMETRY=OFF` | Turns periodic telemetry off | `[CMD] Telemetry disabled` |

Invalid input gets an `[ERR]` line:

| Input | Reply |
|-------|-------|
| `BLINK=` with anything but digits, such as `BLINK=250abc`, `BLINK=-5` or `BLINK=` | `[ERR] BLINK value must be digits` |
| `BLINK=` with a number outside 50 to 2000, including very long numbers | `[ERR] BLINK out of range (50..2000)` |
| `TELEMETRY=` with anything but `ON` or `OFF` | `[ERR] TELEMETRY must be ON or OFF` |
| Anything else | `[ERR] Unknown command. Use STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF` |

The BLINK value is parsed by hand instead of with `strtoul`, which would read `250abc` as 250, `-5` as a very large number and an empty value as 0.

## Hardware

- An Arduino-compatible board with `LED_BUILTIN`
- One momentary push button from D2 to GND (no external resistor needed)

## Build and run

1. Open `embedded_telemetry_demo/embedded_telemetry_demo.ino` in the Arduino IDE. The IDE compiles the `.cpp` files in the same folder with it. The `test` folder is not part of the sketch build.
2. Select the board and port, then upload.
3. Open the Serial Monitor at **115200 baud** with line ending set to Newline.

Or build from the command line with [arduino-cli](https://arduino.github.io/arduino-cli/). From the repository root:

```bash
arduino-cli core update-index
arduino-cli core install arduino:avr arduino:mbed_nano
arduino-cli compile --fqbn arduino:avr:uno --warnings all embedded_telemetry_demo
arduino-cli compile --fqbn arduino:mbed_nano:nano33ble --warnings all embedded_telemetry_demo
```

Both boards build with no warnings from the sketch's own files (arduino-cli 1.6.0, arduino:avr 1.8.8, arduino:mbed_nano 4.6.0), on macOS and on Linux x86_64:

| Board | Flash | RAM |
|-------|-------|-----|
| Arduino Uno (`arduino:avr:uno`) | 5,628 bytes (17%) | 884 bytes (43%) |
| Arduino Nano 33 BLE (`arduino:mbed_nano:nano33ble`) | 87,312 bytes on macOS, 87,256 on Linux (8%) | 44,656 bytes (17%) |

On the Uno every string literal is copied into its 2 KB of RAM at startup, so the reply strings are kept short.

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
| `test/hal_stub.h`, `test/hal_stub.cpp` | HAL implementation for the host: a fake clock, LED, button and serial port in memory |
| `test/test_app.cpp` | Host tests for `app.cpp` |
| `test/Makefile` | Builds and runs the host tests |
| `test/pick_compiler.sh` | Picks a compiler whose AddressSanitizer works, for `make sanitize` |
| `test/run_in_qemu.sh` | Boots the Uno build in QEMU and checks its serial replies |

## Host tests

Because `app.cpp` only talks to `hal.h`, it compiles unchanged on a laptop against `test/hal_stub.cpp`. The tests move a fake clock forward one millisecond per `app_tick()`, press and release a fake button, type into a fake serial port and check what comes back. They cover:

- the boot banner, and the telemetry line at t=1000 ms matching the format above, then one line per second
- the heartbeat LED at 500 ms and after `BLINK=250`
- short and long presses, the 800 ms threshold, and contact bounce shorter than 30 ms being ignored
- a long press turning telemetry off and on
- every command and every error reply in the tables above, including the BLINK limits 50 and 2000
- CR, LF and CRLF line endings, a command that arrives in two reads, and spaces around a command
- an overlong line being dropped whole, including a `RESET` or `TELEMETRY=OFF` hidden after 64 filler characters
- `millis()` wrapping from 4294967295 to 0, which happens after about 49.7 days, with telemetry and the LED keeping their rhythm

```bash
make -C embedded_telemetry_demo/test            # build and run
make -C embedded_telemetry_demo/test sanitize   # the same with AddressSanitizer and UndefinedBehaviorSanitizer
```

```text
[PASS] boot prints the banner and the command list
[PASS] LED starts off
...
[PASS] RESET hidden after 64 filler characters does not run
...
Summary: 49 checks, 0 failed
```

The build uses `-Wall -Wextra -Werror`. For the sanitizer build, `test/pick_compiler.sh` compiles and runs a tiny program with AddressSanitizer and uses the default compiler if that works. Apple clang 15 on recent macOS builds that program, but its AddressSanitizer runtime aborts before `main`, so on a Mac the script falls back to Homebrew LLVM (`brew install llvm`) pointed at the Xcode SDK. On Linux it uses g++.

## Running the real firmware in QEMU

QEMU has an `arduino-uno` machine, an emulated ATmega328P. `test/run_in_qemu.sh` boots the Uno build in it, types commands into the emulated serial port and checks the replies, including the overlong line cases above. It needs `qemu-system-avr` (the `qemu-system-misc` package on Ubuntu and Debian).

```bash
arduino-cli compile --fqbn arduino:avr:uno --output-dir build/uno embedded_telemetry_demo
./embedded_telemetry_demo/test/run_in_qemu.sh build/uno/embedded_telemetry_demo.ino.elf
```

```text
---- serial output ----
embedded_telemetry_demo started
Commands: STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF
[STATS] t=0 ms, presses=0, blink=500 ms, telemetry=ON
[CMD] Blink interval set to 250 ms
[ERR] BLINK value must be digits
[ERR] BLINK out of range (50..2000)
[ERR] Command too long, discarded
[ERR] Command too long, discarded
[STATS] t=0 ms, presses=0, blink=250 ms, telemetry=ON
[CMD] Telemetry disabled
-----------------------
...
Summary: 10 passed, 0 failed
```

QEMU does not emulate the 8 bit Timer0 that `millis()` counts with, so time stays at 0 ms in the emulator and no telemetry line or LED change ever comes due. The host tests cover the timing. The emulator covers what only the real AVR build can show: that it boots, that the serial port works, and that the parser compiled by avr-gcc behaves like the host build.

## Continuous integration

`.github/workflows/build.yml` at the repository root compiles the sketch for both boards with `arduino/setup-arduino-cli` and the cores from Arduino's index, runs the host tests plain and with sanitizers, and boots the Uno build in QEMU, on every push and pull request.
