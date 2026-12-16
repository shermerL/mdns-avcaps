# Media capabilities in C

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

## Check a toolchain

Run `bash c/tests/host.sh` from the repository root with `CC` and `CXX` set
to compatible compilers. This runs C99 and C11 tests, both shared vector
tables, the example and a C++11 caller. Extra flags such as `-m32` apply
to both compilers and require matching system libraries.

With Clang, LLD and LLVM tools on the path, `bash c/tests/link.sh` checks
freestanding Cortex-M0, Cortex-M4 and RV32IMAC links. It reports section
sizes and compiler estimates for individual stack frames. These probes omit
board startup and do not measure total stack use or execution on hardware.
