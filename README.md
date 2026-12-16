# mdns-avcaps

Which codecs could a camera use to stream to a nearby display? If both
devices use the same DNS-SD service convention, they can advertise their
audio and video capabilities in one optional TXT property.

| Device | TXT property | What the device advertises |
| --- | --- | --- |
| Camera A | `caps=0000000001001165` | Can send H264 or AV1 video and opus audio. Offers a camera and a microphone. |
| Display B | `caps=000000010003000a` | Can receive H264 or H265 video and opus audio. |

Count bits from the right, starting at zero. Use the
[bit assignments](spec/media-capabilities.md#bit-assignments) to check each value.

- A sets bits 0 and 2 to send video and audio, 5 and 6 for its sources,
  8 and 12 for H264 and AV1, and 24 for opus.
- B sets bits 1 and 3 to receive video and audio, 16 and 17 for H264 and
  H265, and 32 for opus.

For **A to B**, the common families are **H264** and **opus**. For **B to A**,
both sets are empty because B lists no send codecs.

Now change only B's property to `caps=0000000000000002`. Bit 1 says B
can receive video, but B names no codec. All four sets are now empty.

The application can still try to connect. Even when a family matches,
the peers need to agree on details such as the H264 profile and confirm
permission to stream.

## Check an implementation

Read the [wire format and matching rules](spec/media-capabilities.md).
Use [codec.tsv](test-vectors/codec.tsv) to test parsing and re-encoding,
then [matching.tsv](test-vectors/matching.tsv) to check both directions.
The `camera-display` and `camera-direction-only` rows reproduce both
examples above.

## Implementations

### C

The [C99 implementation](c/README.md) provides a
[header](c/include/mdns_avcaps.h) and a [C source file](c/src/mdns_avcaps.c).
C and C++ callers can build, parse and match the same declarations.
Run the [C example](c/README.md#run-the-example) with a C compiler.
For C and C++ projects using [CMake](c/README.md#build-with-cmake), link
the static target `mdns_avcaps::mdns_avcaps` from a checkout or installation.

### C++

The [C++11 header](c/include/mdns_avcaps.hpp) adds scoped enums, a builder
and range-based iteration. Link the same C object as above.
See the [C++ example and build commands](c/README.md#use-the-c11-wrapper).

### Rust

The [Rust library](rust/README.md) builds declarations, encodes and parses
TXT values, and finds common codecs in each direction. You can also query
individual directions, codecs and sources. It uses only Rust's `core` library.

See the [local setup instructions](rust/README.md#use-the-library-locally)
and the [changelog](CHANGELOG.md) for the first release candidate.

Run the [camera and display example](rust/examples/camera_display.rs) from
the repository root to see both directions and the effect of omitting codecs.

```sh
cargo run --locked -p mdns-avcaps --example camera_display
```

## License

Choose either the [MIT License](LICENSE-MIT) or the
[Apache License, Version 2.0](LICENSE-APACHE).
