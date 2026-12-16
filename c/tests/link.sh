#!/usr/bin/env bash
# Run from the repository root with Clang, LLD and LLVM tools on PATH.
set -euo pipefail
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
clang --version
ld.lld --version

check_target() {
    local target=$1
    shift
    echo "$target $*"
    local flags=("$@" -Oz -ffreestanding -fstack-usage -fno-unwind-tables
                 -fno-asynchronous-unwind-tables -Wall -Wextra -Wpedantic -Werror
                 -ffunction-sections -fdata-sections -I c/include)
    clang -std=c99 "${flags[@]}" -c c/src/mdns_avcaps.c -o "$build/core.o"
    clang -std=c99 "${flags[@]}" -c c/tests/consumers/probe.c -o "$build/probe.o"
    clang++ -std=c++11 -fno-exceptions -fno-rtti -nostdinc++ "${flags[@]}" \
        -c c/tests/consumers/probe.cpp -o "$build/wrapper.o"
    cat "$build/core.su" "$build/probe.su" "$build/wrapper.su"

    # Keep the whole C API for both full measurements.
    for entry in baseline codec claims matching wrapper; do
        local image="$build/$target-$entry.elf"
        local gc=--gc-sections probe=probe.o
        case "$entry" in
            matching) gc=--no-gc-sections ;;
            wrapper) gc=--no-gc-sections; probe=wrapper.o ;;
        esac
        ld.lld --fatal-warnings "$gc" -e "$entry" "$build/$probe" "$build/core.o" -o "$image"
        llvm-nm --undefined-only "$image" > "$build/undefined"
        cat "$build/undefined"
        test ! -s "$build/undefined"
        llvm-size -A "$image"
    done
}

check_target cortex-m0 --target=arm-none-eabi -mcpu=cortex-m0 -mthumb
check_target cortex-m4 --target=arm-none-eabi -mcpu=cortex-m4 -mthumb
check_target rv32imac --target=riscv32-none-elf -march=rv32imac -mabi=ilp32
