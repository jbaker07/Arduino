#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include <stdbool.h>

// Initialize hardware: pins, serial, etc.
void hal_init(void);

// Milliseconds since boot (wraps around eventually)
uint32_t hal_millis(void);

// Control heartbeat LED
void hal_led_set(bool on);

// Read the raw button state (true when pressed). app.cpp does the debouncing.
bool hal_button_is_pressed(void);

// Write a string over UART/serial
void hal_uart_write(const char *s);

// UART input helpers
bool hal_uart_available(void);
char hal_uart_read_char(void);

#endif // HAL_H
