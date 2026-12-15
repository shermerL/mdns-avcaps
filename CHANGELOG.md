# Changelog

## 0.1.0-rc.1

The first release candidate for the Rust library implements the
[DNS-SD media capability format](spec/media-capabilities.md).

- Build and query declarations for audio and video directions, sources,
  five video codec families and seven audio codec families.
- Encode a declaration as 16 lowercase ASCII hexadecimal digits. Decode
  either case, distinguish length and character errors, and discard
  reserved bits and claims that lack their required direction.
- Find common video and audio codecs with `match_receiver`. Swap the
  sender and receiver to check the reverse direction.

The library requires Rust 1.85 or later and uses only `core`, with no heap
allocation or third-party dependencies. Applications handle service
discovery, permissions and codec negotiation. A common codec alone does
not guarantee playback.
