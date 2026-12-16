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
cp c/include/mdns_avcaps.hpp c/examples/camera_display.c c/examples/camera_display.cpp "$build"
cp c/tests/consumers/{direct,wrapper,camera}.cpp "$build"
cppflags=(-std=c++11 -fno-exceptions -fno-rtti -nostdinc++ -fshort-enums "${flags[@]}")

# Compile a valid call first so a missing header cannot pass the negative test.
check_video_call() {
    "$cxx" "${cppflags[@]}" -I "$build" -x c++ -fsyntax-only - <<CPP
#include "mdns_avcaps.hpp"
using namespace mdns_avcaps;
void check() { Capabilities{}.add_send_video($1); }
CPP
}
check_video_call VideoCodec::H264
if check_video_call AudioCodec::Opus 2>"$build/error"; then
    echo "Audio codec accepted as video" >&2
    exit 1
fi

for standard in c99 c11; do
    echo "$standard $*"
    cflags=(-std="$standard" "${flags[@]}")
    (
        cd "$build"
        "$cc" "${cflags[@]}" -c mdns_avcaps.c -o core.o
        "$cc" "${cflags[@]}" camera_display.c core.o -o example
        ./example
        "$cxx" "${cppflags[@]}" direct.cpp core.o -o direct
        ./direct
        "$cxx" "${cppflags[@]}" camera_display.cpp core.o -o example_cpp
        ./example_cpp
        "$cxx" "${cppflags[@]}" wrapper.cpp camera.cpp core.o -o wrapper
        ./wrapper
    )
    for test in public_api vectors; do
        "$cc" "${cflags[@]}" -I "$build" "c/tests/c/$test.c" "$build/core.o" -o "$build/$test"
        "$cxx" "${cppflags[@]}" -I "$build" "c/tests/cpp/$test.cpp" "$build/core.o" -o "$build/$test-cpp"
    done
    "$build/public_api"
    "$build/vectors" test-vectors/codec.tsv test-vectors/matching.tsv
    "$build/public_api-cpp"
    "$build/vectors-cpp" test-vectors/codec.tsv test-vectors/matching.tsv
done
