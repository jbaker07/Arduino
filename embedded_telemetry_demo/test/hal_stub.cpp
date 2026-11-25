// HAL for the host build: a fake clock, LED, button and serial port in memory.

#include "../hal.h"
#include "hal_stub.h"

static uint32_t fakeMillis = 0;
static bool ledOn = false;
static int ledChanges = 0;
static bool buttonPressed = false;
static std::string uartOutput;
static std::string uartInput;
static size_t uartInputPos = 0;

void stub_reset(uint32_t start_ms) {
    fakeMillis = start_ms;
    ledOn = false;
    ledChanges = 0;
    buttonPressed = false;
    uartOutput.clear();
    uartInput.clear();
    uartInputPos = 0;
}

void stub_set_millis(uint32_t ms) { fakeMillis = ms; }
uint32_t stub_millis(void) { return fakeMillis; }
void stub_set_button(bool pressed) { buttonPressed = pressed; }
void stub_send(const std::string &text) { uartInput += text; }
bool stub_led(void) { return ledOn; }
int stub_led_changes(void) { return ledChanges; }

std::string stub_take_output(void) {
    std::string out = uartOutput;
    uartOutput.clear();
    return out;
}

void hal_init(void) {}

uint32_t hal_millis(void) { return fakeMillis; }

void hal_led_set(bool on) {
    if (on != ledOn) {
        ledChanges++;
    }
    ledOn = on;
}

bool hal_button_is_pressed(void) { return buttonPressed; }

void hal_uart_write(const char *s) { uartOutput += s; }

bool hal_uart_available(void) { return uartInputPos < uartInput.size(); }

char hal_uart_read_char(void) {
    if (uartInputPos >= uartInput.size()) {
        return '\0';
    }
    return uartInput[uartInputPos++];
}
