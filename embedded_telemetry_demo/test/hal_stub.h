#ifndef HAL_STUB_H
#define HAL_STUB_H

// Test controls for the host build. hal_stub.cpp implements hal.h with these fakes
// instead of the Arduino API, so app.cpp runs unchanged on a laptop.

#include <stdint.h>
#include <string>

void stub_reset(uint32_t start_ms);
void stub_set_millis(uint32_t ms);
uint32_t stub_millis(void);
void stub_set_button(bool pressed);
void stub_send(const std::string &text);   // queue bytes as if typed into the serial monitor
std::string stub_take_output(void);        // everything the app wrote since the last call
bool stub_led(void);
int stub_led_changes(void);                // how many times the LED changed state

#endif // HAL_STUB_H
