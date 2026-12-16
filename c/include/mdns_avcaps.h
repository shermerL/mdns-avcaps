/**
 * @file mdns_avcaps.h
 * @brief Build, read and match media capabilities in a DNS-SD TXT value.
 *
 * Directions are relative to the advertiser. An omitted capability is
 * unspecified. The application chooses what to advertise, manages discovery
 * and checks stream availability, permissions and codec parameters.
 *
 * Requires 8-bit bytes and the exact-width types uint8_t and uint64_t.
 * The caller owns all objects and buffers. Functions borrow pointers only
 * for the call and allocate no heap storage. Pass valid, non-null pointers
 * unless a null case is documented. Initialize declarations before reading
 * or updating them. Output-only parameters need writable storage.
 */
#ifndef MDNS_AVCAPS_H
#define MDNS_AVCAPS_H

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

#if CHAR_BIT != 8
#error "mdns-avcaps requires 8-bit bytes"
#endif
#if !defined(UINT8_MAX) || !defined(UINT64_MAX)
#error "mdns-avcaps requires exact-width uint8_t and uint64_t types"
#endif

/** Number of bytes in the encoded value, with leading zeros. */
#define MDNS_AVCAPS_TXT_LENGTH 16

/** Result of adding a claim or parsing a TXT value. */
typedef uint8_t mdns_avcaps_status_t;
enum {
    MDNS_AVCAPS_OK               = 0x00, /**< Operation succeeded. */
    MDNS_AVCAPS_INVALID_ARGUMENT = 0x01, /**< Null pointer or bad identifier. */
    MDNS_AVCAPS_INVALID_LENGTH   = 0x02, /**< Expected exactly 16 bytes. */
    MDNS_AVCAPS_INVALID_HEX      = 0x03  /**< Invalid ASCII hex digit. */
};

/*
 * Pass one named identifier at a time. These values are independent of
 * protocol bit positions. Never combine them with bitwise OR. Validate
 * wider integers before converting to these byte-sized types.
 */

/** Media type for a direction claim, even when no codec is known. */
typedef uint8_t mdns_avcaps_media_t;
enum {
    MDNS_AVCAPS_MEDIA_VIDEO = 0x10,
    MDNS_AVCAPS_MEDIA_AUDIO = 0x11
};

/** A source the advertiser can offer for sending. */
typedef uint8_t mdns_avcaps_source_t;
enum {
    MDNS_AVCAPS_SOURCE_SCREEN       = 0x20, /**< Screen or individual window. */
    MDNS_AVCAPS_SOURCE_CAMERA       = 0x21,
    MDNS_AVCAPS_SOURCE_MIC          = 0x22,
    MDNS_AVCAPS_SOURCE_SYSTEM_AUDIO = 0x23  /**< System or app playback. */
};

/** Video codec family, independent of profile and level. */
typedef uint8_t mdns_avcaps_video_codec_t;
enum {
    MDNS_AVCAPS_VIDEO_H264 = 0x30,
    MDNS_AVCAPS_VIDEO_H265 = 0x31,
    MDNS_AVCAPS_VIDEO_VP8  = 0x32,
    MDNS_AVCAPS_VIDEO_VP9  = 0x33,
    MDNS_AVCAPS_VIDEO_AV1  = 0x34
};

/** Audio codec family, independent of sample rate and channel layout. */
typedef uint8_t mdns_avcaps_audio_codec_t;
enum {
    MDNS_AVCAPS_AUDIO_OPUS = 0x40,
    MDNS_AVCAPS_AUDIO_AAC  = 0x41,
    MDNS_AVCAPS_AUDIO_PCM  = 0x42,
    MDNS_AVCAPS_AUDIO_FLAC = 0x43,
    MDNS_AVCAPS_AUDIO_MP3  = 0x44,
    MDNS_AVCAPS_AUDIO_PCMU = 0x45,
    MDNS_AVCAPS_AUDIO_PCMA = 0x46
};

/**
 * A capability declaration. Start with mdns_avcaps_t caps = {0} for an
 * empty declaration. Copy by assignment. Use the functions below to access
 * the value. The library reserves all private_ fields in this header.
 * Use the TXT conversion functions to exchange values across systems.
 * The in-memory layout is specific to the target ABI.
 */
typedef struct {
    uint64_t private_bits;
} mdns_avcaps_t;

/**
 * Common codec families in one direction. Zero initialization gives an
 * empty set. Copies remain valid independently of both declarations.
 */
typedef struct {
    uint8_t private_video;
    uint8_t private_audio;
} mdns_avcaps_candidates_t;

/**
 * The caller may read or copy bytes directly. Use sizeof(value.bytes) when
 * passing the encoded value to a TXT API. There is no trailing NUL byte.
 * The empty declaration encodes as 16 ASCII '0' digits. A zero-filled
 * byte buffer is not a valid encoding.
 */
typedef struct {
    uint8_t bytes[MDNS_AVCAPS_TXT_LENGTH];
} mdns_avcaps_txt_t;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @name Integer and TXT conversions
 * @{
 */

/**
 * Normalize an external integer. Discard reserved bits and any codec or
 * source whose required direction is absent. Preserve directions without
 * codecs. Never infer a missing direction from external input.
 */
mdns_avcaps_t mdns_avcaps_from_bits(uint64_t bits);

/** Return the normalized integer. Bit 0 is the least significant bit. */
uint64_t mdns_avcaps_bits(const mdns_avcaps_t *caps);

/**
 * Encode a normalized declaration as 16 lowercase ASCII hexadecimal digits,
 * most significant first. The returned bytes exclude the length byte,
 * key, '=' and terminator. The host manages the TXT record and key.
 */
mdns_avcaps_txt_t mdns_avcaps_to_txt_value(const mdns_avcaps_t *caps);

/**
 * Decode only the value bytes after the first '=' in the selected TXT item.
 * The host selects the first occurrence of the agreed key (default "caps")
 * in wire order, ignoring ASCII case. A later duplicate cannot repair it.
 * On a complete update, a missing, bare, empty or malformed property makes
 * the peer's capabilities unknown. Discard any stale claim in the host
 * and keep the service available.
 *
 * @param data Input buffer readable for length bytes. May be NULL for zero
 *             length. The caller can reuse the buffer after this call.
 * @param length Input length in bytes, excluding any string terminator.
 * @param[out] out Writable declaration. Only success changes *out.
 *
 * Check the status before using *out. The first applicable result wins.
 * @retval MDNS_AVCAPS_INVALID_ARGUMENT out is NULL, or data is NULL with
 *         nonzero length.
 * @retval MDNS_AVCAPS_INVALID_LENGTH length differs from 16, including zero.
 * @retval MDNS_AVCAPS_INVALID_HEX A byte falls outside ASCII 0-9, A-F, a-f.
 * @retval MDNS_AVCAPS_OK Normalized using the rules of mdns_avcaps_from_bits().
 *         A valid zero yields an empty declaration.
 */
mdns_avcaps_status_t mdns_avcaps_from_txt_value(
    const uint8_t *data, size_t length, mdns_avcaps_t *out);

/** @} */

/**
 * @name Add local claims
 *
 * Each operation updates an initialized declaration in place. It normalizes
 * existing claims first so that adding a direction cannot revive a discarded
 * codec or source. Adding the same claim again succeeds.
 *
 * Return MDNS_AVCAPS_OK on success. A null caps pointer or an identifier
 * outside the specified category returns MDNS_AVCAPS_INVALID_ARGUMENT and
 * leaves any existing declaration unchanged. To withdraw claims, build a
 * fresh declaration and replace the old one after all additions succeed.
 * @{
 */

/** Declare sending this medium without adding a codec or source. */
mdns_avcaps_status_t mdns_avcaps_add_send(
    mdns_avcaps_t *caps, mdns_avcaps_media_t media);

/** Declare receiving this medium without adding a codec. */
mdns_avcaps_status_t mdns_avcaps_add_recv(
    mdns_avcaps_t *caps, mdns_avcaps_media_t media);

/** Add a video codec and declare video sending. */
mdns_avcaps_status_t mdns_avcaps_add_send_video(
    mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec);

/** Add a video codec and declare video reception. */
mdns_avcaps_status_t mdns_avcaps_add_recv_video(
    mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec);

/** Add an audio codec and declare audio sending. */
mdns_avcaps_status_t mdns_avcaps_add_send_audio(
    mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec);

/** Add an audio codec and declare audio reception. */
mdns_avcaps_status_t mdns_avcaps_add_recv_audio(
    mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec);

/**
 * Add a source. Screen and camera imply video sending. Microphone and
 * system audio imply audio sending. A source alone implies no codec.
 */
mdns_avcaps_status_t mdns_avcaps_add_source(
    mdns_avcaps_t *caps, mdns_avcaps_source_t source);

/** @} */

/**
 * @name Inspect a declaration
 *
 * Read an initialized declaration after normalization. Membership queries
 * return false for unknown identifiers and for claims the advertiser omitted.
 * @{
 */

/** True when no claims remain. A direction alone counts as a claim. */
bool mdns_avcaps_is_empty(const mdns_avcaps_t *caps);

/** True if sending this medium is declared, even without named codecs. */
bool mdns_avcaps_can_send(
    const mdns_avcaps_t *caps, mdns_avcaps_media_t media);

/** True if receiving this medium is declared, even without named codecs. */
bool mdns_avcaps_can_recv(
    const mdns_avcaps_t *caps, mdns_avcaps_media_t media);

/** True if this video codec is declared for sending. */
bool mdns_avcaps_can_send_video(
    const mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec);

/** True if this video codec is declared for receiving. */
bool mdns_avcaps_can_recv_video(
    const mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec);

/** True if this audio codec is declared for sending. */
bool mdns_avcaps_can_send_audio(
    const mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec);

/** True if this audio codec is declared for receiving. */
bool mdns_avcaps_can_recv_audio(
    const mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec);

/** True if the advertiser offers this source for sending. */
bool mdns_avcaps_has_source(
    const mdns_avcaps_t *caps, mdns_avcaps_source_t source);

/** @} */

/**
 * @name Match two declarations
 * @{
 */

/**
 * Intersect the sender's declared send codecs with the receiver's declared
 * receive codecs separately for video and audio. Both declarations are
 * normalized first. Sources never filter the result. A direction without
 * codecs contributes no candidates. Swap arguments for the reverse direction.
 *
 * An empty set still permits a connection attempt. The application selects
 * a codec and negotiates the actual media configuration.
 */
mdns_avcaps_candidates_t mdns_avcaps_match_receiver(
    const mdns_avcaps_t *sender, const mdns_avcaps_t *receiver);

/** True if neither video nor audio has a common codec. */
bool mdns_avcaps_candidates_is_empty(mdns_avcaps_candidates_t candidates);

/** True for a common video codec. Unknown identifiers return false. */
bool mdns_avcaps_candidates_has_video(
    mdns_avcaps_candidates_t candidates, mdns_avcaps_video_codec_t codec);

/** True for a common audio codec. Unknown identifiers return false. */
bool mdns_avcaps_candidates_has_audio(
    mdns_avcaps_candidates_t candidates, mdns_avcaps_audio_codec_t codec);

/** @} */

/**
 * @name Enumerate identifiers known to this library
 *
 * Start at index zero and stop at the first false result. Pass a non-null
 * pointer to writable storage. For a valid index, the function writes one
 * identifier and returns true. An out-of-range index returns false and
 * leaves the output unchanged.
 *
 * Indices follow protocol bit order and express no preference. Never persist
 * an index or derive an identifier from it. Each loop keeps its own index.
 * Use the membership queries to filter the list for a declaration or match.
 *
 * Count the video codec families declared for sending by a device.
 * @code{.c}
 * size_t count = 0;
 * mdns_avcaps_video_codec_t codec;
 * for (size_t i = 0; mdns_avcaps_video_codec_at(i, &codec); ++i) {
 *     if (mdns_avcaps_can_send_video(&device, codec)) {
 *         ++count;
 *     }
 * }
 * @endcode
 * @{
 */

/** Look up a video codec family by its zero-based position. */
bool mdns_avcaps_video_codec_at(
    size_t index, mdns_avcaps_video_codec_t *out);

/** Look up an audio codec family by its zero-based position. */
bool mdns_avcaps_audio_codec_at(
    size_t index, mdns_avcaps_audio_codec_t *out);

/** Look up a source by its zero-based position. */
bool mdns_avcaps_source_at(
    size_t index, mdns_avcaps_source_t *out);

/** @} */

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MDNS_AVCAPS_H */
