#include <Arduino.h>
#include "hal.h"

// Pin assignments
static const int LED_PIN = LED_BUILTIN;  // onboard LED (usually pin 13)
static const int BUTTON_PIN = 2;         // external button on D2 to GND

void hal_init(void) {
  pinMode(LED_PIN, OUTPUT);

  // Use internal pull-up, button connects to GND.
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Serial.begin(115200);
  // Optional: wait for Serial if you want
  // while (!Serial) { ; }
}

uint32_t hal_millis(void) {
  return millis();
}

void hal_led_set(bool on) {
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

// Active-low button: pressed = LOW, not pressed = HIGH
bool hal_button_is_pressed(void) {
  return digitalRead(BUTTON_PIN) == LOW;
}

void hal_uart_write(const char *s) {
  Serial.print(s);
}

// New: UART input

bool hal_uart_available(void) {
  return Serial.available() > 0;
}

char hal_uart_read_char(void) {
  int v = Serial.read();
  if (v < 0) {
    return '\0';
  }
  return (char)v;
}
