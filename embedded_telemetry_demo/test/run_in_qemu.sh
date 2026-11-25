#!/usr/bin/env bash
#Boots the Arduino Uno build of the sketch in QEMU's arduino-uno machine, an emulated
#ATmega328P running the real firmware with the real Arduino core, types commands into
#its serial port and checks the replies.
#
#QEMU does not emulate the 8 bit Timer0 that millis() counts with, so time stays at
#0 ms in the emulator and no telemetry line or LED change ever comes due. The host
#tests cover the timing. This test covers what only the real AVR build can show: that
#it boots, that the serial port works and that the command parser behaves the same
#when compiled by avr-gcc.
#
#Usage: ./run_in_qemu.sh path/to/embedded_telemetry_demo.ino.elf
#Needs qemu-system-avr (Ubuntu and Debian package qemu-system-misc).
set -uo pipefail

FIRMWARE_FILE="${1:-}"
if [[ -z "$FIRMWARE_FILE" || ! -f "$FIRMWARE_FILE" ]]; then
  echo "Usage: $0 path/to/embedded_telemetry_demo.ino.elf (build it with arduino-cli compile --output-dir)"
  exit 2
fi
command -v qemu-system-avr >/dev/null || { echo "qemu-system-avr is not installed"; exit 2; }

SERIAL_OUTPUT_FILE=$(mktemp)
trap 'rm -f "$SERIAL_OUTPUT_FILE"' EXIT
FILLER=$(printf 'X%.0s' $(seq 64))

#one command a second, so each reply is out before the next line arrives
send_commands() {
  sleep 2
  for COMMAND_LINE in "STATS" "BLINK=250" "BLINK=250abc" "BLINK=49" "${FILLER}RESET" "${FILLER}TELEMETRY=OFF" "STATS" "TELEMETRY=OFF"; do
    printf '%s\n' "$COMMAND_LINE"
    sleep 1
  done
  sleep 1
}

send_commands | timeout 20 qemu-system-avr -machine uno -bios "$FIRMWARE_FILE" \
  -nographic -serial stdio -monitor none >"$SERIAL_OUTPUT_FILE" 2>&1
#strip the carriage returns the firmware sends, so the checks can match whole lines
SERIAL_OUTPUT=$(tr -d '\r' <"$SERIAL_OUTPUT_FILE")

echo "---- serial output ----"
echo "$SERIAL_OUTPUT" | grep -v "terminating on signal"
echo "-----------------------"

PASSED_COUNT=0
FAILED_COUNT=0
expect_line() {
  if echo "$SERIAL_OUTPUT" | grep -qxF -- "$1"; then
    echo "[PASS] $2"
    PASSED_COUNT=$((PASSED_COUNT+1))
  else
    echo "[FAIL] $2 (no line: $1)"
    FAILED_COUNT=$((FAILED_COUNT+1))
  fi
}
expect_no_line() {
  if echo "$SERIAL_OUTPUT" | grep -qF -- "$1"; then
    echo "[FAIL] $2 (found: $1)"
    FAILED_COUNT=$((FAILED_COUNT+1))
  else
    echo "[PASS] $2"
    PASSED_COUNT=$((PASSED_COUNT+1))
  fi
}

expect_line "embedded_telemetry_demo started" "firmware boots and prints the banner"
expect_line "Commands: STATS, RESET, BLINK=<ms>, TELEMETRY=ON/OFF" "banner lists the commands"
expect_line "[STATS] t=0 ms, presses=0, blink=500 ms, telemetry=ON" "STATS answers with the default state"
expect_line "[CMD] Blink interval set to 250 ms" "BLINK=250 is accepted"
expect_line "[ERR] BLINK value must be digits" "BLINK=250abc is rejected"
expect_line "[ERR] BLINK out of range (50..2000)" "BLINK=49 is out of range"
TOO_LONG_COUNT=$(echo "$SERIAL_OUTPUT" | grep -cxF "[ERR] Command too long, discarded")
if [[ "$TOO_LONG_COUNT" == 2 ]]; then
  echo "[PASS] each overlong line gets exactly one error"
  PASSED_COUNT=$((PASSED_COUNT+1))
else
  echo "[FAIL] expected 2 overlong line errors, got $TOO_LONG_COUNT"
  FAILED_COUNT=$((FAILED_COUNT+1))
fi
expect_no_line "[CMD] Press count reset to 0" "RESET hidden after 64 filler characters does not run"
expect_line "[STATS] t=0 ms, presses=0, blink=250 ms, telemetry=ON" "TELEMETRY=OFF hidden after filler does not run"
expect_line "[CMD] Telemetry disabled" "a normal TELEMETRY=OFF still works"

echo "Summary: $PASSED_COUNT passed, $FAILED_COUNT failed"
[[ $FAILED_COUNT -eq 0 ]]
