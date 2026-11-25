# Host build of the telemetry demo. app.cpp is compiled unchanged against hal_stub.cpp,
# a fake clock, LED, button and serial port, and test_app.cpp checks its behavior.
#
#   make            build and run the tests
#   make sanitize   the same with AddressSanitizer and UndefinedBehaviorSanitizer. The
#                   compiler comes from pick_compiler.sh, which falls back to Homebrew
#                   LLVM on a Mac where Apple clang's AddressSanitizer does not run.
#   make clean      remove the build folder

CXX ?= c++
WARNINGS = -Wall -Wextra -Werror
CXXFLAGS ?= -std=c++11 -O1 -g
BUILD = build
SOURCES = ../app.cpp hal_stub.cpp test_app.cpp
HEADERS = ../app.h ../hal.h hal_stub.h
# Recursive (=), so pick_compiler.sh only runs when the sanitizer build needs it
SANITIZE_CXX = $(shell CXX="$(CXX)" sh ./pick_compiler.sh)

.PHONY: test sanitize clean

test: $(BUILD)/host_test
	./$(BUILD)/host_test

sanitize: $(BUILD)/host_test_sanitized
	./$(BUILD)/host_test_sanitized

$(BUILD)/host_test: $(SOURCES) $(HEADERS)
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $(WARNINGS) -o $@ $(SOURCES)

$(BUILD)/host_test_sanitized: $(SOURCES) $(HEADERS) pick_compiler.sh
	mkdir -p $(BUILD)
	$(SANITIZE_CXX) $(CXXFLAGS) $(WARNINGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -o $@ $(SOURCES)

clean:
	rm -rf $(BUILD)
