# embedded_telemetry_demo

Small embedded telemetry demo built on Arduino using a simple HAL/app architecture.

This project is intentionally structured to look like a “real” firmware mini-project, not just a single `.ino` file. It demonstrates:

- A basic Hardware Abstraction Layer (HAL)
- A clean separation between hardware access and application logic
- Non-blocking timing using `millis()`
- Debounced button input with **short vs long press** behavior
- Periodic, structured telemetry over UART
- A simple **serial command protocol** for runtime configuration

---

## Features

### 1. Heartbeat LED

- Onboard LED (Arduino `LED_BUILTIN`, usually pin 13).
- Toggles at a configurable interval (default **500 ms**).
- Blink interval can be changed at runtime via serial command:
  - `BLINK=<ms>` (e.g., `BLINK=250`).

### 2. Button with Short vs Long Press

- Momentary push button on digital pin **2** (with internal pull-up).
- **Short press**:
  - Counts as a “press event”.
  - Increments a `pressCount` counter.
  - Prints a line like:
    ```text
    [BTN] Short press, count=3
    ```
- **Long press** (press and hold for ≥ 800 ms):
  - Toggles telemetry output **ON/OFF**.
  - Prints a line like:
    ```text
    [BTN] Long press: telemetry DISABLED
    ```

Debouncing is handled in software using a simple time-based filter.

### 3. Periodic Telemetry

Once per second (when enabled), the firmware sends a telemetry line over UART with:

- Uptime in milliseconds
- Total press count
- Current LED blink interval
- Telemetry on/off state

Example:

```text
t=5021 ms, presses=3, blink=500 ms, telemetry=ON
