#!/bin/sh
#Prints the C++ compiler command the Makefile should use for the sanitizer build.
#It builds a tiny program with AddressSanitizer and UndefinedBehaviorSanitizer and
#runs it. If that works with the default compiler ($CXX, or c++), that one is used.
#Apple clang 15 on recent macOS builds the program, but its AddressSanitizer runtime
#aborts before main, so on a Mac the script falls back to Homebrew LLVM
#(brew install llvm), pointed at the Xcode SDK so it can find the system headers.

DEFAULT_COMPILER="${CXX:-c++}"
WORK_DIRECTORY=$(mktemp -d)
TEST_SOURCE="$WORK_DIRECTORY/probe.cpp"
TEST_BINARY="$WORK_DIRECTORY/probe"
printf '#include <string>\nint main() { std::string s("probe"); return s.size() == 5 ? 0 : 1; }\n' > "$TEST_SOURCE"

#Returns success if the compiler command given builds a sanitizer binary that runs.
compiler_works() {
    $1 -fsanitize=address,undefined "$TEST_SOURCE" -o "$TEST_BINARY" > /dev/null 2>&1 && ( "$TEST_BINARY"; exit $? ) > /dev/null 2>&1
}

CHOSEN_COMPILER="$DEFAULT_COMPILER"
if ! compiler_works "$DEFAULT_COMPILER"; then
    for HOMEBREW_CLANG in /opt/homebrew/opt/llvm/bin/clang++ /usr/local/opt/llvm/bin/clang++; do
        if [ -x "$HOMEBREW_CLANG" ]; then
            SDK_PATH=$(xcrun --show-sdk-path 2> /dev/null)
            CANDIDATE="$HOMEBREW_CLANG"
            if [ -n "$SDK_PATH" ]; then
                CANDIDATE="$HOMEBREW_CLANG -isysroot $SDK_PATH -Wno-unused-command-line-argument"
            fi
            if compiler_works "$CANDIDATE"; then
                CHOSEN_COMPILER="$CANDIDATE"
                break
            fi
        fi
    done
fi

rm -rf "$WORK_DIRECTORY"
echo "$CHOSEN_COMPILER"
