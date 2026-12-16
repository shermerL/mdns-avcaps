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
    local flags=("$@" -std=c99 -Oz -ffreestanding -fstack-usage -fno-unwind-tables
                 -fno-asynchronous-unwind-tables -Wall -Wextra -Wpedantic -Werror
                 -ffunction-sections -fdata-sections -I c/include)
    clang "${flags[@]}" -c c/src/mdns_avcaps.c -o "$build/core.o"
    clang "${flags[@]}" -c c/tests/consumers/probe.c -o "$build/probe.o"
    cat "$build/core.su" "$build/probe.su"

    # Keep the whole API for the last measurement, even unused entry points.
    for entry in baseline codec claims matching; do
        local image="$build/$target-$entry.elf"
        local gc=--gc-sections
        if [[ $entry == matching ]]; then gc=--no-gc-sections; fi
        ld.lld --fatal-warnings "$gc" -e "$entry" "$build/probe.o" "$build/core.o" -o "$image"
        llvm-nm --undefined-only "$image" > "$build/undefined"
        cat "$build/undefined"
        test ! -s "$build/undefined"
        llvm-size -A "$image"
    done
}

check_target cortex-m0 --target=arm-none-eabi -mcpu=cortex-m0 -mthumb
check_target cortex-m4 --target=arm-none-eabi -mcpu=cortex-m4 -mthumb
check_target rv32imac --target=riscv32-none-elf -march=rv32imac -mabi=ilp32
