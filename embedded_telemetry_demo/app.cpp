#include "app.h"
#include "hal.h"
#include <stdio.h>  // for snprintf
#include <string.h> // for strcmp, strncmp, strlen

// --- Config & constants ---

static const uint32_t DEFAULT_BLINK_INTERVAL_MS     = 500;
static const uint32_t MIN_BLINK_INTERVAL_MS         = 50;
static const uint32_t MAX_BLINK_INTERVAL_MS         = 2000;

static const uint32_t TELEMETRY_INTERVAL_MS         = 1000;
static const uint32_t DEBOUNCE_DELAY_MS             = 30;
static const uint32_t LONG_PRESS_THRESHOLD_MS       = 800;

// --- LED / heartbeat state ---
static uint32_t ledBlinkIntervalMs = DEFAULT_BLINK_INTERVAL_MS;
static uint32_t lastBlinkMs = 0;
static bool ledState = false;

// --- Telemetry state ---
static bool telemetryEnabled = true;
static uint32_t lastTelemetryMs = 0;
static uint32_t pressCount = 0;

// --- Button debounce & press type state ---
static bool lastReading = false;
static bool lastStableState = false;
static uint32_t lastDebounceMs = 0;
static uint32_t pressStartMs = 0;
static bool inPress = false;

// --- UART command buffer state ---
static char cmdBuffer[64];
static uint8_t cmdIndex = 0;
// Set while the rest of an overlong line is being thrown away
static bool cmdDiscarding = false;

// Forward declarations
static void handle_button_logic(uint32_t now);
static void handle_telemetry(uint32_t now);
static void handle_uart_commands(void);
static void process_command_line(char *line);
static void send_stats(void);
static void set_blink_interval(uint32_t ms);

void app_init(void) {
    uint32_t now = hal_millis();

    // LED / timing init
    ledBlinkIntervalMs = DEFAULT_BLINK_INTERVAL_MS;
    lastBlinkMs = now;
    lastTelemetryMs = now;

    // Button initial state
    lastReading = hal_button_is_pressed();
    lastStableState = lastReading;
    lastDebounceMs = now;
    pressStartMs = 0;
    inPress = false;

    // Counters
    pressCount = 0;
    telemetryEnabled = true;

    // Command parser
    cmdIndex = 0;
    cmdDiscarding = false;

    // LED off initially
    ledState = false;
    hal_led_set(ledState);

    // Say hello on UART
    hal_uart_write("embedded_telemetry_demo started\r\n");
    hal_uart_write("Commands: STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF\r\n");
}

void app_tick(void) {
    uint32_t now = hal_millis();

    // 1) Heartbeat LED: toggle at configured interval
    if (now - lastBlinkMs >= ledBlinkIntervalMs) {
        ledState = !ledState;
        hal_led_set(ledState);
        lastBlinkMs = now;
    }

    // 2) Handle button debounce and short/long press
    handle_button_logic(now);

    // 3) Periodic telemetry (if enabled)
    handle_telemetry(now);

    // 4) Process any UART commands from host
    handle_uart_commands();
}

// --- Implementation details ---

static void handle_button_logic(uint32_t now) {
    bool reading = hal_button_is_pressed();

    // Debounce input
    if (reading != lastReading) {
        lastDebounceMs = now;
        lastReading = reading;
    }

    if ((now - lastDebounceMs) >= DEBOUNCE_DELAY_MS) {
        if (reading != lastStableState) {
            // Stable transition detected
            lastStableState = reading;

            if (lastStableState) {
                // Transition to pressed
                inPress = true;
                pressStartMs = now;
            } else {
                // Transition to released
                if (inPress) {
                    uint32_t duration = now - pressStartMs;
                    inPress = false;

                    if (duration >= LONG_PRESS_THRESHOLD_MS) {
                        // Long press: toggle telemetry on/off
                        telemetryEnabled = !telemetryEnabled;
                        char buf[64];
                        snprintf(buf, sizeof(buf),
                                 "[BTN] Long press: telemetry %s\r\n",
                                 telemetryEnabled ? "ENABLED" : "DISABLED");
                        hal_uart_write(buf);
                    } else {
                        // Short press: increment press counter
                        pressCount++;
                        char buf[64];
                        snprintf(buf, sizeof(buf),
                                 "[BTN] Short press, count=%lu\r\n",
                                 (unsigned long)pressCount);
                        hal_uart_write(buf);
                    }
                }
            }
        }
    }
}

static void handle_telemetry(uint32_t now) {
    if (!telemetryEnabled) {
        return;
    }

    if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
        lastTelemetryMs = now;

        char buf[96];
        snprintf(buf, sizeof(buf),
                 "t=%lu ms, presses=%lu, blink=%lu ms, telemetry=%s\r\n",
                 (unsigned long)now,
                 (unsigned long)pressCount,
                 (unsigned long)ledBlinkIntervalMs,
                 telemetryEnabled ? "ON" : "OFF");

        hal_uart_write(buf);
    }
}

static void handle_uart_commands(void) {
    while (hal_uart_available()) {
        char c = hal_uart_read_char();

        // Newline or carriage return terminates the command
        if (c == '\n' || c == '\r') {
            if (cmdDiscarding) {
                // End of the overlong line. The next line starts clean.
                cmdDiscarding = false;
            } else if (cmdIndex > 0) {
                cmdBuffer[cmdIndex] = '\0';  // null-terminate
                process_command_line(cmdBuffer);
            }
            cmdIndex = 0;
        } else if (cmdDiscarding) {
            // Still inside a line that was too long. Drop the rest of it, so its
            // tail is never run as a command of its own.
        } else if (cmdIndex < sizeof(cmdBuffer) - 1) {
            cmdBuffer[cmdIndex++] = c;
        } else {
            // Buffer full. Warn once and ignore everything up to the end of the line.
            cmdIndex = 0;
            cmdDiscarding = true;
            hal_uart_write("[ERR] Command too long, discarded\r\n");
        }
    }
}

static void process_command_line(char *line) {
    // Trim leading spaces
    while (*line == ' ' || *line == '\t') {
        line++;
    }

    // Trim trailing spaces, which some serial terminals add
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == ' ' || line[len - 1] == '\t')) {
        line[--len] = '\0';
    }

    if (*line == '\0') {
        return; // empty line
    }

    if (strcmp(line, "STATS") == 0) {
        send_stats();
    } else if (strcmp(line, "RESET") == 0) {
        pressCount = 0;
        hal_uart_write("[CMD] Press count reset to 0\r\n");
    } else if (strncmp(line, "BLINK=", 6) == 0) {
        // Digits only. strtoul would read "250abc" as 250, "-5" as a huge number
        // and "" as 0, so the value is parsed by hand. It stops growing past
        // 100000, which is already out of range, so a long run of digits cannot overflow.
        const char *digits = line + 6;
        bool valid = (*digits != '\0');
        uint32_t value = 0;
        for (const char *p = digits; *p != '\0'; p++) {
            if (*p < '0' || *p > '9') {
                valid = false;
                break;
            }
            if (value <= 100000UL) {
                value = value * 10 + (uint32_t)(*p - '0');
            }
        }
        if (!valid) {
            // Kept short on purpose: on AVR every string literal is copied into the 2 KB of RAM
            hal_uart_write("[ERR] BLINK value must be digits\r\n");
            return;
        }
        set_blink_interval(value);
    } else if (strncmp(line, "TELEMETRY=", 10) == 0) {
        if (strcmp(line + 10, "ON") == 0) {
            telemetryEnabled = true;
            hal_uart_write("[CMD] Telemetry enabled\r\n");
        } else if (strcmp(line + 10, "OFF") == 0) {
            telemetryEnabled = false;
            hal_uart_write("[CMD] Telemetry disabled\r\n");
        } else {
            hal_uart_write("[ERR] TELEMETRY must be ON or OFF\r\n");
        }
    } else {
        hal_uart_write("[ERR] Unknown command. Use STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF\r\n");
    }
}

static void send_stats(void) {
    uint32_t now = hal_millis();
    char buf[128];
    snprintf(buf, sizeof(buf),
             "[STATS] t=%lu ms, presses=%lu, blink=%lu ms, telemetry=%s\r\n",
             (unsigned long)now,
             (unsigned long)pressCount,
             (unsigned long)ledBlinkIntervalMs,
             telemetryEnabled ? "ON" : "OFF");
    hal_uart_write(buf);
}

static void set_blink_interval(uint32_t ms) {
    if (ms < MIN_BLINK_INTERVAL_MS || ms > MAX_BLINK_INTERVAL_MS) {
        char buf[96];
        snprintf(buf, sizeof(buf),
                 "[ERR] BLINK out of range (%lu..%lu)\r\n",
                 (unsigned long)MIN_BLINK_INTERVAL_MS,
                 (unsigned long)MAX_BLINK_INTERVAL_MS);
        hal_uart_write(buf);
        return;
    }

    ledBlinkIntervalMs = ms;

    char buf[96];
    snprintf(buf, sizeof(buf),
             "[CMD] Blink interval set to %lu ms\r\n",
             (unsigned long)ledBlinkIntervalMs);
    hal_uart_write(buf);
}
