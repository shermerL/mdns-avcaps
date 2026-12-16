#!/usr/bin/env bash
# Run from the repository root. Extra arguments apply to both compilers.
set -euo pipefail
cc=${CC:-cc}
cxx=${CXX:-c++}
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
flags=(-Wall -Wextra -Wpedantic -Werror "$@")
"$cc" --version
"$cxx" --version

# Execute a binary for the requested ABI before running the same test suite.
"$cc" "${flags[@]}" -std=c99 -DEXPECT_BITS="${EXPECT_BITS:-0}" -x c -o "$build/width" - <<'C'
#include <stdio.h>
int main(void)
{
    unsigned bits = (unsigned)sizeof(void *) * 8;
    printf("Pointer width %u bits\n", bits);
    return EXPECT_BITS && bits != EXPECT_BITS;
}
C
"$build/width"

# Copy the source distribution into a flat directory outside the checkout.
cp c/include/mdns_avcaps.h c/src/mdns_avcaps.c LICENSE-MIT LICENSE-APACHE "$build"
cp c/examples/camera_display.c c/tests/consumers/direct.cpp "$build"
for standard in c99 c11; do
    echo "$standard $*"
    cflags=(-std="$standard" "${flags[@]}")
    (
        cd "$build"
        "$cc" "${cflags[@]}" -c mdns_avcaps.c -o core.o
        "$cc" "${cflags[@]}" camera_display.c core.o -o example
        ./example
        "$cxx" -std=c++11 -fno-exceptions -fno-rtti -nostdinc++ -fshort-enums \
            "${flags[@]}" direct.cpp core.o -o direct
        ./direct
    )
    for test in public_api vectors; do
        "$cc" "${cflags[@]}" -I "$build" "c/tests/c/$test.c" "$build/core.o" -o "$build/$test"
    done
    "$build/public_api"
    "$build/vectors" test-vectors/codec.tsv test-vectors/matching.tsv
done
