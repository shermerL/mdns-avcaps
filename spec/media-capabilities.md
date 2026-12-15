# Media capabilities in DNS-SD TXT records

This optional property describes what the advertiser can send and receive.
After normalization, a set bit makes a positive claim. A clear bit leaves
that capability unspecified. Claims do not imply an active stream,
permission to use a source, or the ability to run several operations at once.

## Selecting the TXT property

Only interpret this property for a service whose protocol adopts this
mapping. The default key is `caps`. A service can agree on another key
instead. Compare only the agreed key, ignoring ASCII case.

When adding the property, preserve all existing TXT items, including
identity and version fields. If the key is already in use, leave the
record unchanged. Never append a duplicate or overwrite another meaning.

On receipt, inspect TXT strings in wire order. Split each at the first
`=` and use the **first occurrence** of the key, even if bare, empty or
malformed. Pass only the value bytes to the decoder. If the discovery API
has already collapsed duplicates, only its exposed result can be checked.

Keep the service available even if the property is absent, bare, empty
or malformed. In these cases the capabilities are unknown. A valid zero
is a successful decode with no positive claims.

| Operation | TXT strings in wire order | Result |
| --- | --- | --- |
| Add `caps` | `id=7`, `CAPS=other` | Keep both strings unchanged. |
| Read `media` | `caps=other`, `MEDIA=0000000000000002` | Receive video, no codec specified. |
| Read `caps` | `CaPs=bad`, `caps=0000000000010002` | Unknown. The second string cannot repair the first. |
| Read `caps` | `caps=0000000000000002`, `CAPS=0000000000010002` | Receive video, no H264 claim. |
| Read `caps` | `id=7` | Unknown (absent). |
| Read `caps` | `caps` | Unknown (bare key). |
| Read `caps` | `caps=` | Unknown (empty value). |
| Read `caps` | `caps=0000000000000000` | Valid zero. |

## Value encoding

Encode an unsigned 64-bit integer as exactly **16 lowercase ASCII hex
digits**, most significant digit first. Keep leading zeros. Bit 0 is the
least significant bit of the rightmost digit. The value excludes the key,
`=`, length byte and any terminator.

Accept exactly 16 bytes, each matching ASCII `[0-9a-fA-F]`. Reject all other
inputs, including signs, `0x`, whitespace, embedded NULs and raw eight-byte
integers. Never trim, pad or guess the encoding. For example,
`000000010003000A` sets bits 1, 3, 16, 17 and 32 and re-encodes as
`000000010003000a`.

The TXT string `caps=000000010003000a` has 21 content bytes. Its length
byte (`0x15`) brings the total to 22 bytes. For a custom key of *n* bytes,
the content length is *n* + 1 + 16 and cannot exceed 255 bytes.

## Bit assignments

All directions are relative to the advertiser. Sources describe only
what it can send.

| Bit | Meaning |
| ---: | --- |
| 0 | Send video |
| 1 | Receive video |
| 2 | Send audio |
| 3 | Receive audio |
| 4 | Screen, including a window |
| 5 | Camera |
| 6 | Microphone |
| 7 | System audio, including playback from a single application |

| Medium | Codec family | Send bit | Receive bit |
| --- | --- | ---: | ---: |
| Video | H264 | 8 | 16 |
| Video | H265 | 9 | 17 |
| Video | VP8 | 10 | 18 |
| Video | VP9 | 11 | 19 |
| Video | AV1 | 12 | 20 |
| Audio | opus | 24 | 32 |
| Audio | AAC | 25 | 33 |
| Audio | PCM | 26 | 34 |
| Audio | FLAC | 27 | 35 |
| Audio | MP3 | 28 | 36 |
| Audio | PCMU | 29 | 37 |
| Audio | PCMA | 30 | 38 |

Bits 13–15, 21–23, 31, 39 and 40–63 are reserved. The mask for the 32
assigned bits is `0000007f7f1f1fff`. Ignore reserved bits on receipt and
write them as zero on every encoding. Never reuse assigned
bits. An incompatible layout requires a separate agreement. If a service
also advertises an unknown format, read only the supported format.

## Constructing and normalizing declarations

**Local construction.** Set the direction bit for every selected codec
in the corresponding medium and direction. Screen or camera sets video
send. Microphone or system audio sets audio send. Sources imply no codec,
and codecs and directions imply no source. Selecting only screen and
system audio sets bits 0, 2, 4 and 7, yielding `0000000000000095`.

**Received values.** After validating the syntax, clear reserved bits,
then apply each row independently. Apply the same rules to an externally
supplied integer. Never infer a missing direction on input.

| If this bit is clear | Clear these bits |
| --- | --- |
| 0 (send video) | 4, 5, 8–12 |
| 1 (receive video) | 16–20 |
| 2 (send audio) | 6, 7, 24–30 |
| 3 (receive audio) | 32–38 |

Keep every declared direction, even if it has no codecs. For example,
`0000000000010112` lacks bit 0, so discard the screen and H264 send bits.
The H264 receive declaration survives as `0000000000010002`. With the
same missing direction, `0000000000000110` normalizes to a valid zero.

## Finding candidates

Normalize both declarations. For each medium, intersect A's send families
with B's receive families. If A lacks the send bit or B lacks the receive
bit, the set for that medium is empty. Equivalently, use unsigned right
shifts and bitwise AND to compute these masks for A to B.

```text
video = (A >>  8) & (B >> 16) & 0x1f
audio = (A >> 24) & (B >> 32) & 0x7f
```

Within each mask, bit 0 represents the first family for that medium in
the table, bit 1 the second, and so on. Swap A and B to compute the
reverse direction independently. Sources never filter candidates or
bind a particular codec to a source.

For the [camera and display](../README.md), the video mask is
`0x11 & 0x03 = 0x01` (H264) and the audio mask is `0x01 & 0x01 = 0x01`
(opus). Removing the camera and microphone bits gives A the value
`0000000001001105` and leaves both results unchanged.

An empty set means no common family was advertised. It does not prevent
a connection. The application decides preferences and negotiates the
actual configuration, including codec parameters.

## Using the test vectors

Both files use UTF-8, a header row, tab separators and LF line endings.
Preserve empty fields. Each `case` names one test within its file.

- [codec.tsv](../test-vectors/codec.tsv) tests the value decoder. Decode
  each pair of hex digits in `input_hex` to one byte before parsing.
  A 16-byte value occupies 32 digits here. An empty field means zero
  bytes and `00` represents a NUL byte. For `status` = `ok`,
  compare the normalized integer with `expected` interpreted in base 16,
  then compare the encoded bytes with the ASCII text of `expected`.
  For `invalid`, expect a decoding failure and `-` in `expected`.
- [matching.tsv](../test-vectors/matching.tsv) supplies `a` and `b` as
  literal value text. Decode and normalize both. Check `a_to_b_video`,
  `a_to_b_audio`, `b_to_a_video` and `b_to_a_audio` as separate sets.
  Names are comma-separated in ascending bit order for comparison only.
  A dash (`-`) denotes the empty set.
