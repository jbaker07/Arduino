#include "hal.h"
#include "app.h"

void setup() {
  hal_init();
  app_init();
}

void loop() {
  app_tick();
}
