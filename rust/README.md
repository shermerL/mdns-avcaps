# mdns-avcaps

Build and read audio and video capability declarations for DNS-SD TXT
records. The library uses `core` only and needs no allocator. Your application
supplies the capabilities and handles discovery.

## Advertise a camera

A camera can send H264 or AV1 video and Opus audio. It has a camera and a
microphone. Each builder returns a new declaration and sets the corresponding
direction for the selected codecs or sources.

```rust
use mdns_avcaps::{AudioCodec, Capabilities, Source, TXT_KEY, VideoCodec};

let camera = Capabilities::new()
    .send_video([VideoCodec::H264, VideoCodec::AV1])
    .send_audio([AudioCodec::Opus])
    .sources([Source::Camera, Source::Mic]);

assert_eq!(TXT_KEY, "caps");
assert_eq!(camera.to_txt_value(), *b"0000000001001165");
```

Use the key agreed on by the service. With the default key, the complete
TXT string is `caps=0000000001001165`. The encoder returns only the 16 value
bytes. Preserve other properties and leave any existing entry for this key
untouched.

## Read a display's declaration

Select the first occurrence of the agreed key in wire order, comparing keys
without regard to ASCII case. Pass the bytes after the first `=` to the
decoder. A display can advertise video reception without naming any codecs.

```rust
use mdns_avcaps::{Capabilities, Media, VideoCodec};

let display = Capabilities::from_txt_value(b"000000010003000A")?;
assert!(display.can_recv(Media::Video));
assert!(display.can_recv_video(VideoCodec::H264));
assert!(display.recv_video_codecs().eq([VideoCodec::H264, VideoCodec::H265]));
assert_eq!(display.to_txt_value(), *b"000000010003000a");

let unspecified = Capabilities::from_txt_value(b"0000000000000002")?;
assert!(unspecified.can_recv(Media::Video));
assert_eq!(unspecified.recv_video_codecs().next(), None);
# Ok::<(), mdns_avcaps::ParseError>(())
```

The decoder clears reserved bits and discards codecs and sources whose
direction is missing. Iteration follows bit order and implies no preference.
A declaration alone cannot tell you whether a stream is active or playable.

## Handle missing and invalid values

Keep the service discoverable when the key is absent, bare, empty or invalid.
Treat its capabilities as unknown and discard any stale declaration. A later
duplicate cannot repair the first entry. A valid zero explicitly makes no
positive claims.

```rust
use mdns_avcaps::{Capabilities, ParseError};

assert_eq!(Capabilities::from_txt_value(b""), Err(ParseError::InvalidLength));
assert_eq!(
    Capabilities::from_txt_value(b"000000000000000g"),
    Err(ParseError::InvalidHex),
);
assert!(Capabilities::from_txt_value(b"0000000000000000")?.is_empty());
# Ok::<(), ParseError>(())
```

## Use the library locally

From a Cargo project beside a checkout of this repository, add the following
dependency to your manifest.

```toml
[dependencies]
mdns-avcaps = { path = "../mdns-avcaps/rust" }
```

See the [wire format](https://github.com/shermerL/mdns-avcaps/blob/194e1f182325178520a81e5295bfdc7dc60fa70c/spec/media-capabilities.md)
and the shared [codec](https://github.com/shermerL/mdns-avcaps/blob/194e1f182325178520a81e5295bfdc7dc60fa70c/test-vectors/codec.tsv)
and [matching](https://github.com/shermerL/mdns-avcaps/blob/194e1f182325178520a81e5295bfdc7dc60fa70c/test-vectors/matching.tsv)
vectors for the protocol rules and examples.

## License

Choose either the [MIT License](https://github.com/shermerL/mdns-avcaps/blob/194e1f182325178520a81e5295bfdc7dc60fa70c/LICENSE-MIT)
or the [Apache License, Version 2.0](https://github.com/shermerL/mdns-avcaps/blob/194e1f182325178520a81e5295bfdc7dc60fa70c/LICENSE-APACHE).
