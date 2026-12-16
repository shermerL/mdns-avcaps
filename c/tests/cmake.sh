#!/usr/bin/env bash
# Run from the repository root with CMake, CTest and a single-config generator.
set -euo pipefail
cmake --version
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
work=$(cd "$work" && pwd -P)
src="$work/source"
prefix="$work/installed"
moved="$work/relocated"
consumer="$work/consumer"
mkdir -p "$src" "$consumer/tests"
cp -R c LICENSE-MIT LICENSE-APACHE test-vectors "$src"
cp c/tests/consumers/cmake/{CMakeLists.txt,host.c} "$consumer"
cp -R c/examples "$consumer"
cp -R c/tests/{c,cpp,vector_table.h} "$consumer/tests"
cp -R test-vectors "$work"

run_consumer() {
    local build=$1
    shift
    cmake -S "$consumer" -B "$build" -DCMAKE_BUILD_TYPE=Release "$@"
    cmake --build "$build"
    "$build/camera"
    "$build/vectors" "$work/test-vectors/codec.tsv" "$work/test-vectors/matching.tsv"
}

# Both the default library and opt-in C tests must build without C++.
(
    export CXX="$work/no-cxx-compiler"
    cmake -S "$src/c" -B "$work/default" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_LIBDIR=lib
    grep -Fx MDNS_AVCAPS_INSTALL:BOOL=ON "$work/default/CMakeCache.txt"
    for option in BUILD_TESTS BUILD_EXAMPLES; do
        grep -Fx "MDNS_AVCAPS_$option:BOOL=OFF" "$work/default/CMakeCache.txt"
    done
    cmake --build "$work/default"
    cmake --install "$work/default"

    cmake -S "$src/c" -B "$work/tests" -DMDNS_AVCAPS_BUILD_TESTS=ON \
        -DMDNS_AVCAPS_BUILD_EXAMPLES=ON -DMDNS_AVCAPS_INSTALL=OFF
    cmake --build "$work/tests"
    (cd "$work/tests" && ctest --output-on-failure && ./mdns_avcaps_camera_display)

    run_consumer "$work/subdir" -DTEST_LANGUAGE=C -DTEST_SOURCE_DIR="$src/c"
)

# A cross build must not run target binaries or require board startup code.
(
    if [[ -n "${CROSS_BIN:-}" ]]; then
        export PATH="$CROSS_BIN:$PATH"
    fi
    # Older CMake versions may search only for target-prefixed binutils.
    archiver=$(command -v llvm-ar)
    ranlib=$(command -v llvm-ranlib)
    cmake -S "$src/c" -B "$work/cross" -DCMAKE_SYSTEM_NAME=Generic \
        -DCMAKE_C_COMPILER=clang -DCMAKE_C_COMPILER_TARGET=arm-none-eabi \
        -DCMAKE_AR:FILEPATH="$archiver" -DCMAKE_RANLIB:FILEPATH="$ranlib" \
        -DCMAKE_C_FLAGS="-mcpu=cortex-m0 -mthumb -ffreestanding" \
        -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY
    cmake --build "$work/cross"
    "$archiver" p "$work/cross/libmdns_avcaps.a" > "$work/arm.o"
    file "$work/arm.o" | grep -E 'ELF 32-bit.*ARM'
)

# Check the complete installation before hiding the source and build trees.
(cd "$prefix" && find . ! -type d | LC_ALL=C sort) > "$work/actual"
diff -u - "$work/actual" <<'FILES'
./include/mdns_avcaps.h
./include/mdns_avcaps.hpp
./lib/cmake/mdns_avcaps/mdns_avcapsConfig.cmake
./lib/cmake/mdns_avcaps/mdns_avcapsTargets-release.cmake
./lib/cmake/mdns_avcaps/mdns_avcapsTargets.cmake
./lib/libmdns_avcaps.a
./share/licenses/mdns_avcaps/LICENSE-APACHE
./share/licenses/mdns_avcaps/LICENSE-MIT
FILES
for license in LICENSE-MIT LICENSE-APACHE; do
    cmp "$license" "$prefix/share/licenses/mdns_avcaps/$license"
done
for header in mdns_avcaps.h mdns_avcaps.hpp; do
    cmp "c/include/$header" "$prefix/include/$header"
done
if grep -F "$work" "$prefix"/lib/cmake/mdns_avcaps/*.cmake; then
    echo "Package contains a fixed path" >&2
    exit 1
fi

mv "$prefix" "$moved"
mkdir "$work/hidden"
mv "$src" "$work"/{default,tests,subdir,cross} "$work/hidden/"
for lang in C CXX; do
    run_consumer "$work/installed-$lang" -DTEST_LANGUAGE="$lang" -DTEST_PREFIX="$moved"
done

mv "$moved" "$work/hidden/"
for lang in C CXX; do
    if cmake -S "$consumer" -B "$work/missing-$lang" -DTEST_LANGUAGE="$lang" \
        -DTEST_PREFIX="$moved" > "$work/missing.log" 2>&1; then
        echo "Unexpected package after removing the prefix" >&2
        exit 1
    fi
    grep -F 'mdns_avcapsConfig.cmake' "$work/missing.log"
done
