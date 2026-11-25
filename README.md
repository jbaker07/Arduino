# Arduino

Arduino C++ firmware projects.

| Project | Description |
|---------|-------------|
| [embedded_telemetry_demo](embedded_telemetry_demo/) | Heartbeat LED, debounced button with short and long press, one-second UART telemetry and a serial command parser, built on a small hardware abstraction layer |

Each project builds with arduino-cli and has host tests that run on a laptop. The GitHub Actions workflow in `.github/workflows/build.yml` compiles `embedded_telemetry_demo` for the Arduino Uno and the Nano 33 BLE, runs its host tests and boots the Uno build in QEMU. See the project README for the commands.
