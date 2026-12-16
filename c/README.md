# Media capabilities in C and C++

Use the [C99 API](include/mdns_avcaps.h) to advertise a device's send and
receive capabilities and find candidate codecs for each direction. The
application provides the DNS-SD service, chooses what to disclose and decides
whether to connect. The library needs no heap, operating system or network.

## Run the example

From the repository root, compile and run the
[camera and display example](examples/camera_display.c).

```sh
cc -std=c99 -I c/include c/src/mdns_avcaps.c c/examples/camera_display.c -o camera_display
./camera_display
```

The camera advertises `caps=0000000001001165`. The display advertises
`caps=000000010003000a`. Their common families are H264 and Opus from
camera to display. Swapping the endpoints gives an empty result. The
example also handles a display that advertises a direction without codecs,
a missing property and a valid zero.

## Add the files to a project

Compile [mdns_avcaps.c](src/mdns_avcaps.c) as C99 or later. Add
`c/include` to the include path or put [mdns_avcaps.h](include/mdns_avcaps.h)
next to the source file. Keep [LICENSE-MIT](../LICENSE-MIT) and
[LICENSE-APACHE](../LICENSE-APACHE) with the files. Choose either license.

The target must have 8-bit bytes and exact-width `uint8_t` and `uint64_t`
types. A 32-bit processor can use compiler-provided 64-bit arithmetic.
Check the generated code and runtime requirements with your target toolchain.

C++ callers can include the same header and link the C object. For example,
run this [C++11 caller](tests/consumers/direct.cpp) from the repository root.

```sh
cc -std=c99 -I c/include -c c/src/mdns_avcaps.c -o mdns_avcaps.o
c++ -std=c++11 -I c/include c/tests/consumers/direct.cpp mdns_avcaps.o -o direct
./direct
```

## Use the C++11 wrapper

Place [mdns_avcaps.hpp](include/mdns_avcaps.hpp) alongside the C header.
Compile the implementation as C, then link the object with the
[C++ example](examples/camera_display.cpp). The wrapper needs no C++
standard library headers, exceptions or RTTI.

```sh
cc -std=c99 -I c/include -c c/src/mdns_avcaps.c -o mdns_avcaps.o
c++ -std=c++11 -I c/include c/examples/camera_display.cpp mdns_avcaps.o -o camera_display_cpp
./camera_display_cpp
```

Use a builder to replace a declaration in one operation. For example, this
function advertises a camera and a microphone with one codec each.

```cpp
#include "mdns_avcaps.hpp"

mdns_avcaps::Status advertise(mdns_avcaps::Capabilities& camera)
{
    using namespace mdns_avcaps;
    return Builder{}
        .add_source(Source::Camera)
        .add_source(Source::Mic)
        .add_send_video(VideoCodec::H264)
        .add_send_audio(AudioCodec::Opus)
        .build(camera);
}
```

Check the returned `Status`. The builder stops at the first error and
`build` leaves the destination unchanged on failure. To extend an existing
declaration, use its individual `add_*` methods and check each result.

`Capabilities::from_txt_value` accepts either a pointer and length or a
`TxtValue`. Both overloads update the output reference only on success.
Apply the same rules for missing or malformed records as in C.

For a given sender and receiver, iterate over
`sender.match_receiver(receiver).video()` and
`sender.match_receiver(receiver).audio()`. Each range and iterator owns
a snapshot, so changing either declaration leaves existing iterations intact.
The order follows the protocol bit table and conveys no preference.

## Exchange a TXT value

1. Start with `mdns_avcaps_t local = {0};`. Call an `mdns_avcaps_add_*`
   function for each claim and check for `MDNS_AVCAPS_OK`. Adding a codec
   or source also sets its required direction. Repeating a claim is safe.
2. Call `mdns_avcaps_to_txt_value(&local)` and pass exactly
   `sizeof(value.bytes)` bytes of the result to the TXT API under the agreed
   key (default `caps`). The 16 ASCII digits have no trailing NUL. Do not
   transmit a C struct or use a string-length function on the result.
3. On a complete record update, select the first occurrence of the key in
   wire order, ignoring ASCII case. Pass only the bytes after the first
   `=` and their length to `mdns_avcaps_from_txt_value`. Check the status
   before reading the output. The parser leaves it unchanged on failure.
4. Track whether the peer's declaration is known. A missing key, bare key,
   empty value or parse error invalidates any previous claim for this update.
   Keep the service discoverable. Sixteen ASCII zeros give a valid, empty
   declaration. A later duplicate cannot replace the first occurrence.

Call `mdns_avcaps_match_receiver(&sender, &receiver)` once per direction.
Use `mdns_avcaps_candidates_has_video` and `mdns_avcaps_candidates_has_audio`
to test individual families. To enumerate in protocol order, start at index
zero and call `mdns_avcaps_video_codec_at` or `mdns_avcaps_audio_codec_at`
until it returns false, filtering by membership.

A source does not bind a codec to a particular input. An empty set leaves the
application free to try a connection. A match still requires permissions,
an available stream and agreement on codec parameters. See the
[wire format and matching rules](../spec/media-capabilities.md).

## Build with CMake

The [CMake project](CMakeLists.txt) in this directory requires CMake 3.16
or later. By default it builds a single static library using only a C
compiler. Both C and C++ consumers link `mdns_avcaps::mdns_avcaps`.
The build uses local sources and does not download dependencies.

### Use a checkout

If the checkout lives at `vendor/mdns-avcaps` in your project, add the
following after defining your application target `app`. Enable C in your
project so CMake can compile the core. A mixed C and C++ application can
use `project(my_app LANGUAGES C CXX)`.

```cmake
add_subdirectory(vendor/mdns-avcaps/c)
target_link_libraries(app PRIVATE mdns_avcaps::mdns_avcaps)
```

The target stays static when the parent sets `BUILD_SHARED_LIBS`. If a
shared library needs position-independent code, set
`set_property(TARGET mdns_avcaps PROPERTY POSITION_INDEPENDENT_CODE ON)`
after `add_subdirectory`. The application sets its own compiler options.
For a C++ target using the wrapper, request at least C++11 with
`target_compile_features(app PRIVATE cxx_std_11)`.

### Install and use the library

From the repository root, build and install into a local prefix. Keep the
two license files at the root of the checkout.

```sh
cmake -S c -B build/native -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/install"
cmake --build build/native --config Release
cmake --install build/native --config Release
```

The installation includes the static archive, both headers, CMake package
files and both licenses. Move the whole prefix together. Keep the install
subdirectories relative to the prefix. Use a separate installation for
each target ABI.

In a separate C or C++ project, define `app` and use the installed package
instead of adding the source directory. A C++-only consumer needs no C
compiler for the installed archive.

```cmake
find_package(mdns_avcaps CONFIG REQUIRED)
target_link_libraries(app PRIVATE mdns_avcaps::mdns_avcaps)
```

Configure that project with `-DCMAKE_PREFIX_PATH=/path/to/install` pointing
to the current location of the prefix.

### Options

| Option | Standalone | Subdirectory | Effect when enabled |
| --- | --- | --- | --- |
| `MDNS_AVCAPS_INSTALL` | ON | OFF | Generate installation rules |
| `MDNS_AVCAPS_BUILD_TESTS` | OFF | OFF | Build C tests using the repository fixtures |
| `MDNS_AVCAPS_BUILD_EXAMPLES` | OFF | OFF | Build the C camera and display example |

To run the C tests from a checkout, use a separate host build directory.

```sh
cmake -S c -B build/tests -DMDNS_AVCAPS_BUILD_TESTS=ON -DMDNS_AVCAPS_BUILD_EXAMPLES=ON
cmake --build build/tests --config Release
(cd build/tests && ctest -C Release --output-on-failure)
```

For a cross build, supply your toolchain with `-DCMAKE_TOOLCHAIN_FILE=...`
and leave examples and tests off. The library build does not run target
binaries.

## Check a toolchain

Run `bash c/tests/host.sh` from the repository root with `CC` and `CXX` set
to compatible compilers. This runs the C99 and C11 tests, both
examples, a direct C++ caller and the C++11 wrapper tests. Both languages
read the shared vector tables. Extra flags such as `-m32` apply to both
compilers and require matching system libraries.

With Clang, LLD and LLVM tools on the path, `bash c/tests/link.sh` checks
freestanding Cortex-M0, Cortex-M4 and RV32IMAC links for C and C++.
It reports section sizes and compiler estimates for individual stack frames. These probes omit
board startup and do not measure total stack use or execution on hardware.

On Linux, `bash c/tests/cmake.sh` verifies a C-only build, a shared-library
host, an ARM cross build and separate C and C++ consumers of a relocated
installation. Use a single-configuration generator with CMake, CTest, a
host C/C++ toolchain, Clang with ARM support, `llvm-ar`, `llvm-ranlib` and
the `file` utility.
Set `CROSS_BIN` to a separate LLVM bin directory if needed for the ARM build.
