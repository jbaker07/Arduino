// Host tests for app.cpp. Each test starts the app on the stub HAL, moves the fake clock
// forward one millisecond per app_tick(), and checks what the app wrote to the serial port
// and did with the LED.
//
// Build and run: make -C embedded_telemetry_demo/test

#include <stdio.h>
#include <string>

#include "../app.h"
#include "hal_stub.h"

static int checksRun = 0;
static int checksFailed = 0;

static void check(bool ok, const char *what, const std::string &detail = "") {
    checksRun++;
    if (ok) {
        printf("[PASS] %s\n", what);
    } else {
        checksFailed++;
        printf("[FAIL] %s\n", what);
        if (!detail.empty()) {
            printf("       output was: %s\n", detail.c_str());
        }
    }
}

static bool contains(const std::string &text, const std::string &part) {
    return text.find(part) != std::string::npos;
}

static int count_of(const std::string &text, const std::string &part) {
    int found = 0;
    size_t pos = text.find(part);
    while (pos != std::string::npos) {
        found++;
        pos = text.find(part, pos + part.size());
    }
    return found;
}

// Start the app at start_ms and throw away the boot banner
static void boot(uint32_t start_ms = 0) {
    stub_reset(start_ms);
    app_init();
    stub_take_output();
}

// Advance the clock by ms, calling app_tick() once per millisecond like a fast loop()
static void run_for(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        stub_set_millis(stub_millis() + 1);
        app_tick();
    }
}

// Type a line into the serial port and let the app read it on one loop() pass,
// without moving the clock
static std::string command(const std::string &line) {
    stub_take_output();
    stub_send(line);
    app_tick();
    return stub_take_output();
}

// Hold the button for held_ms, then release it and wait for the debounce to settle
static std::string press_button(uint32_t held_ms) {
    stub_set_button(true);
    run_for(held_ms);
    stub_set_button(false);
    run_for(50);
    return stub_take_output();
}

static void test_boot_banner(void) {
    stub_reset(0);
    app_init();
    std::string out = stub_take_output();
    check(out == "embedded_telemetry_demo started\r\n"
                 "Commands: STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF\r\n",
          "boot prints the banner and the command list", out);
    check(!stub_led(), "LED starts off");
}

static void test_telemetry_once_per_second(void) {
    boot();
    run_for(999);
    check(stub_take_output().empty(), "no telemetry before the first second");
    run_for(1);
    std::string out = stub_take_output();
    check(out == "t=1000 ms, presses=0, blink=500 ms, telemetry=ON\r\n",
          "telemetry line at t=1000 matches the README", out);
    run_for(2000);
    out = stub_take_output();
    check(count_of(out, "telemetry=ON") == 2 && contains(out, "t=2000 ms") && contains(out, "t=3000 ms"),
          "one telemetry line per second after that", out);
}

static void test_heartbeat_led(void) {
    boot();
    run_for(2000);
    check(stub_led_changes() == 4, "LED toggles every 500 ms by default (4 changes in 2 s)");
    command("BLINK=250\n");
    int before = stub_led_changes();
    run_for(1000);
    check(stub_led_changes() - before == 4, "LED toggles every 250 ms after BLINK=250 (4 changes in 1 s)");
}

static void test_short_press(void) {
    boot();
    std::string out = press_button(200);
    check(contains(out, "[BTN] Short press, count=1"), "200 ms press is a short press", out);
    out = press_button(100);
    check(contains(out, "[BTN] Short press, count=2"), "second short press counts to 2", out);
}

static void test_debounce(void) {
    boot();
    // 20 ms of contact bounce, flipping every 4 ms, never stable for 30 ms
    for (int i = 0; i < 5; i++) {
        stub_set_button(i % 2 == 0);
        run_for(4);
    }
    stub_set_button(false);
    run_for(100);
    std::string out = stub_take_output();
    check(!contains(out, "[BTN]"), "bounce shorter than 30 ms is ignored", out);

    // bounce on the way in, then a real 300 ms press
    for (int i = 0; i < 5; i++) {
        stub_set_button(i % 2 == 0);
        run_for(3);
    }
    out = press_button(300);
    check(count_of(out, "[BTN] Short press") == 1, "a bouncy press still counts once", out);
}

static void test_long_press_toggles_telemetry(void) {
    boot();
    std::string out = press_button(900);
    check(contains(out, "[BTN] Long press: telemetry DISABLED"), "900 ms press turns telemetry off", out);
    stub_take_output();
    run_for(3000);
    out = stub_take_output();
    check(!contains(out, "telemetry="), "no telemetry lines while it is off", out);
    out = press_button(800);
    check(contains(out, "[BTN] Long press: telemetry ENABLED"), "an 800 ms press counts as long and turns it back on", out);
    out = command("STATS\n");
    check(contains(out, "presses=0"), "long presses do not change the press counter", out);
}

static void test_commands(void) {
    boot();
    press_button(100);
    command("BLINK=250\n");
    stub_set_millis(2270);
    app_tick();
    std::string out = command("STATS\n");
    check(out == "[STATS] t=2270 ms, presses=1, blink=250 ms, telemetry=ON\r\n", "STATS line matches the README example", out);

    out = command("RESET\n");
    check(out == "[CMD] Press count reset to 0\r\n", "RESET replies", out);
    out = command("STATS\n");
    check(contains(out, "presses=0"), "RESET clears the press counter", out);

    out = command("BLINK=250\n");
    check(out == "[CMD] Blink interval set to 250 ms\r\n", "BLINK=250 is accepted", out);
    out = command("BLINK=50\n");
    check(contains(out, "set to 50 ms"), "BLINK=50 (lower limit) is accepted", out);
    out = command("BLINK=2000\n");
    check(contains(out, "set to 2000 ms"), "BLINK=2000 (upper limit) is accepted", out);
    out = command("BLINK=49\n");
    check(out == "[ERR] BLINK out of range (50..2000)\r\n", "BLINK=49 is out of range", out);
    out = command("BLINK=2001\n");
    check(contains(out, "out of range"), "BLINK=2001 is out of range", out);
    out = command("BLINK=99999999999999999999\n");
    check(contains(out, "out of range"), "a huge BLINK value is out of range, not wrapped around", out);

    const char *bad_values[] = {"BLINK=250abc\n", "BLINK=\n", "BLINK=-5\n", "BLINK= 250\n", "BLINK=2.5\n"};
    for (int i = 0; i < 5; i++) {
        std::string value = bad_values[i];
        out = command(value);
        value.erase(value.size() - 1);  // drop the newline for the check name
        check(contains(out, "[ERR] BLINK value must be digits\r\n"), ("\"" + value + "\" is rejected").c_str(), out);
    }
    out = command("STATS\n");
    check(contains(out, "blink=2000 ms"), "rejected BLINK values leave the interval alone", out);

    out = command("TELEMETRY=OFF\n");
    check(out == "[CMD] Telemetry disabled\r\n", "TELEMETRY=OFF", out);
    out = command("TELEMETRY=ON\n");
    check(out == "[CMD] Telemetry enabled\r\n", "TELEMETRY=ON", out);
    out = command("TELEMETRY=MAYBE\n");
    check(out == "[ERR] TELEMETRY must be ON or OFF\r\n", "TELEMETRY with another value is rejected", out);

    out = command("REBOOT\n");
    check(out == "[ERR] Unknown command. Use STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF\r\n", "unknown command", out);
    out = command("stats\n");
    check(contains(out, "Unknown command"), "commands are case sensitive", out);
}

static void test_line_endings_and_spaces(void) {
    boot();
    std::string out = command("STATS\r\n");
    check(count_of(out, "[STATS]") == 1, "CRLF line ending runs the command once", out);
    out = command("STATS\r");
    check(count_of(out, "[STATS]") == 1, "CR alone ends a line", out);
    out = command("\n\r\n\n");
    check(out.empty(), "empty lines are ignored", out);
    out = command("  \tSTATS \t \n");
    check(count_of(out, "[STATS]") == 1, "leading and trailing spaces are trimmed", out);
    stub_send("BLI");
    run_for(1);
    out = command("NK=300\n");
    check(contains(out, "set to 300 ms"), "a command split across two reads is put back together", out);
}

static void test_overlong_line_is_dropped_whole(void) {
    boot();
    std::string out = command(std::string(63, 'A') + "\n");
    check(contains(out, "Unknown command") && !contains(out, "too long"), "a 63 character line still fits", out);

    out = command(std::string(200, 'A') + "\n");
    check(count_of(out, "[ERR] Command too long, discarded") == 1, "a 200 character line gives one error", out);
    check(!contains(out, "Unknown command"), "nothing from the dropped line runs as a command", out);

    // The tail of an overlong line must not run. Before the fix, 63 filler characters
    // followed by RESET reset the counter even though the line was reported as discarded.
    press_button(100);
    press_button(100);
    stub_take_output();
    out = command(std::string(64, 'X') + "RESET\n");
    check(contains(out, "too long") && !contains(out, "reset to 0"), "RESET hidden after 64 filler characters does not run", out);
    out = command("STATS\n");
    check(contains(out, "presses=2"), "press counter is untouched", out);

    out = command(std::string(64, 'X') + "TELEMETRY=OFF\n");
    check(!contains(out, "Telemetry disabled"), "TELEMETRY=OFF hidden after filler does not run", out);
    out = command("STATS\n");
    check(contains(out, "[STATS]") && contains(out, "telemetry=ON"), "the next normal line works", out);
}

static void test_millis_wraparound(void) {
    // millis() wraps from 4294967295 to 0 after about 49.7 days
    boot(0xFFFFFC00UL);
    run_for(3000);
    std::string out = stub_take_output();
    check(count_of(out, "telemetry=ON") == 3, "telemetry keeps a one second rhythm across the wrap", out);
    check(stub_led_changes() == 6, "LED keeps a 500 ms rhythm across the wrap");
}

int main(void) {
    test_boot_banner();
    test_telemetry_once_per_second();
    test_heartbeat_led();
    test_short_press();
    test_debounce();
    test_long_press_toggles_telemetry();
    test_commands();
    test_line_endings_and_spaces();
    test_overlong_line_is_dropped_whole();
    test_millis_wraparound();
    printf("Summary: %d checks, %d failed\n", checksRun, checksFailed);
    return checksFailed == 0 ? 0 : 1;
}
