#include "app.h"
#include "hal.h"
#include <stdio.h>  // for snprintf
#include <stdlib.h> // for strtoul
#include <string.h> // for strcmp, strncmp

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
            if (cmdIndex > 0) {
                cmdBuffer[cmdIndex] = '\0';  // null-terminate
                process_command_line(cmdBuffer);
                cmdIndex = 0;
            }
        } else {
            if (cmdIndex < sizeof(cmdBuffer) - 1) {
                cmdBuffer[cmdIndex++] = c;
            } else {
                // Buffer overflow; reset and warn
                cmdIndex = 0;
                hal_uart_write("[ERR] Command too long, discarded\r\n");
            }
        }
    }
}

static void process_command_line(char *line) {
    // Trim leading spaces
    while (*line == ' ' || *line == '\t') {
        line++;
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
        uint32_t value = (uint32_t)strtoul(line + 6, NULL, 10);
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
