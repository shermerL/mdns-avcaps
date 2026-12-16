#include "mdns_avcaps.h"

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

enum {
    VIDEO_SEND = 1u << 0,
    VIDEO_RECV = 1u << 1,
    AUDIO_SEND = 1u << 2,
    AUDIO_RECV = 1u << 3,
    SCREEN = 1u << 4,
    CAMERA = 1u << 5,
    MIC = 1u << 6,
    SYSTEM_AUDIO = 1u << 7
};

enum {
    VIDEO_SEND_SHIFT = 8,
    VIDEO_RECV_SHIFT = 16,
    AUDIO_SEND_SHIFT = 24,
    AUDIO_RECV_SHIFT = 32
};

#define VIDEO_CODECS UINT64_C(0x1f)
#define AUDIO_CODECS UINT64_C(0x7f)

/* Table order follows the wire format. Identifiers are never shift counts. */
struct member {
    uint8_t id;
    uint8_t mask;
};

static const struct member video_codecs[] = {
    {MDNS_AVCAPS_VIDEO_H264, 1u << 0},
    {MDNS_AVCAPS_VIDEO_H265, 1u << 1},
    {MDNS_AVCAPS_VIDEO_VP8,  1u << 2},
    {MDNS_AVCAPS_VIDEO_VP9,  1u << 3},
    {MDNS_AVCAPS_VIDEO_AV1,  1u << 4}
};

static const struct member audio_codecs[] = {
    {MDNS_AVCAPS_AUDIO_OPUS, 1u << 0},
    {MDNS_AVCAPS_AUDIO_AAC,  1u << 1},
    {MDNS_AVCAPS_AUDIO_PCM,  1u << 2},
    {MDNS_AVCAPS_AUDIO_FLAC, 1u << 3},
    {MDNS_AVCAPS_AUDIO_MP3,  1u << 4},
    {MDNS_AVCAPS_AUDIO_PCMU, 1u << 5},
    {MDNS_AVCAPS_AUDIO_PCMA, 1u << 6}
};

static const struct member sources[] = {
    {MDNS_AVCAPS_SOURCE_SCREEN,       SCREEN},
    {MDNS_AVCAPS_SOURCE_CAMERA,       CAMERA},
    {MDNS_AVCAPS_SOURCE_MIC,          MIC},
    {MDNS_AVCAPS_SOURCE_SYSTEM_AUDIO, SYSTEM_AUDIO}
};

static uint8_t member_mask(const struct member *table, size_t count, uint8_t id)
{
    for (size_t i = 0; i < count; ++i) {
        if (table[i].id == id) {
            return table[i].mask;
        }
    }
    return 0;
}

static uint8_t video_mask(mdns_avcaps_video_codec_t codec)
{
    return member_mask(video_codecs, ARRAY_SIZE(video_codecs), codec);
}

static uint8_t audio_mask(mdns_avcaps_audio_codec_t codec)
{
    return member_mask(audio_codecs, ARRAY_SIZE(audio_codecs), codec);
}

static uint8_t source_mask(mdns_avcaps_source_t source)
{
    return member_mask(sources, ARRAY_SIZE(sources), source);
}

static uint8_t send_direction(mdns_avcaps_media_t media)
{
    switch (media) {
    case MDNS_AVCAPS_MEDIA_VIDEO: return VIDEO_SEND;
    case MDNS_AVCAPS_MEDIA_AUDIO: return AUDIO_SEND;
    default: return 0;
    }
}

static uint8_t recv_direction(mdns_avcaps_media_t media)
{
    switch (media) {
    case MDNS_AVCAPS_MEDIA_VIDEO: return VIDEO_RECV;
    case MDNS_AVCAPS_MEDIA_AUDIO: return AUDIO_RECV;
    default: return 0;
    }
}

static uint64_t normalize(uint64_t bits)
{
    /* Admit dependent bits only for directions the advertiser actually set. */
    uint64_t allowed = VIDEO_SEND | VIDEO_RECV | AUDIO_SEND | AUDIO_RECV;
    if (bits & VIDEO_SEND) {
        allowed |= SCREEN | CAMERA | (VIDEO_CODECS << VIDEO_SEND_SHIFT);
    }
    if (bits & VIDEO_RECV) {
        allowed |= VIDEO_CODECS << VIDEO_RECV_SHIFT;
    }
    if (bits & AUDIO_SEND) {
        allowed |= MIC | SYSTEM_AUDIO | (AUDIO_CODECS << AUDIO_SEND_SHIFT);
    }
    if (bits & AUDIO_RECV) {
        allowed |= AUDIO_CODECS << AUDIO_RECV_SHIFT;
    }
    return bits & allowed;
}

mdns_avcaps_t mdns_avcaps_from_bits(uint64_t bits)
{
    mdns_avcaps_t caps = {normalize(bits)};
    return caps;
}

uint64_t mdns_avcaps_bits(const mdns_avcaps_t *caps)
{
    return normalize(caps->private_bits);
}

/* The wire alphabet is ASCII regardless of the execution character set. */
enum { ASCII_ZERO = 0x30, ASCII_UPPER_A = 0x41, ASCII_LOWER_A = 0x61 };

mdns_avcaps_txt_t mdns_avcaps_to_txt_value(const mdns_avcaps_t *caps)
{
    mdns_avcaps_txt_t value;
    uint64_t bits = mdns_avcaps_bits(caps);
    for (size_t i = MDNS_AVCAPS_TXT_LENGTH; i > 0; --i) {
        unsigned digit = (unsigned)(bits & 0xf);
        value.bytes[i - 1] = (uint8_t)(digit < 10 ? ASCII_ZERO + digit
                                                 : ASCII_LOWER_A + digit - 10);
        bits >>= 4;
    }
    return value;
}

mdns_avcaps_status_t mdns_avcaps_from_txt_value(
    const uint8_t *data, size_t length, mdns_avcaps_t *out)
{
    if (out == NULL || (data == NULL && length != 0)) {
        return MDNS_AVCAPS_INVALID_ARGUMENT;
    }
    if (length != MDNS_AVCAPS_TXT_LENGTH) {
        return MDNS_AVCAPS_INVALID_LENGTH;
    }

    uint64_t bits = 0;
    for (size_t i = 0; i < length; ++i) {
        unsigned byte = data[i];
        unsigned digit;
        if (byte >= ASCII_ZERO && byte <= ASCII_ZERO + 9) {
            digit = byte - ASCII_ZERO;
        } else if (byte >= ASCII_UPPER_A && byte <= ASCII_UPPER_A + 5) {
            digit = byte - ASCII_UPPER_A + 10;
        } else if (byte >= ASCII_LOWER_A && byte <= ASCII_LOWER_A + 5) {
            digit = byte - ASCII_LOWER_A + 10;
        } else {
            return MDNS_AVCAPS_INVALID_HEX;
        }
        bits = (bits << 4) | digit;
    }
    *out = mdns_avcaps_from_bits(bits);
    return MDNS_AVCAPS_OK;
}

static mdns_avcaps_status_t add_claim(
    mdns_avcaps_t *caps, uint64_t claim, uint8_t required_direction)
{
    if (caps == NULL || claim == 0) {
        return MDNS_AVCAPS_INVALID_ARGUMENT;
    }

    /* Adding the direction first could revive an orphaned codec or source. */
    uint64_t existing = mdns_avcaps_bits(caps);
    caps->private_bits = existing | claim | required_direction;
    return MDNS_AVCAPS_OK;
}

mdns_avcaps_status_t mdns_avcaps_add_send(
    mdns_avcaps_t *caps, mdns_avcaps_media_t media)
{
    return add_claim(caps, send_direction(media), 0);
}

mdns_avcaps_status_t mdns_avcaps_add_recv(
    mdns_avcaps_t *caps, mdns_avcaps_media_t media)
{
    return add_claim(caps, recv_direction(media), 0);
}

mdns_avcaps_status_t mdns_avcaps_add_send_video(
    mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec)
{
    uint64_t mask = video_mask(codec);
    return add_claim(caps, mask << VIDEO_SEND_SHIFT, VIDEO_SEND);
}

mdns_avcaps_status_t mdns_avcaps_add_recv_video(
    mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec)
{
    uint64_t mask = video_mask(codec);
    return add_claim(caps, mask << VIDEO_RECV_SHIFT, VIDEO_RECV);
}

mdns_avcaps_status_t mdns_avcaps_add_send_audio(
    mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec)
{
    uint64_t mask = audio_mask(codec);
    return add_claim(caps, mask << AUDIO_SEND_SHIFT, AUDIO_SEND);
}

mdns_avcaps_status_t mdns_avcaps_add_recv_audio(
    mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec)
{
    uint64_t mask = audio_mask(codec);
    return add_claim(caps, mask << AUDIO_RECV_SHIFT, AUDIO_RECV);
}

mdns_avcaps_status_t mdns_avcaps_add_source(
    mdns_avcaps_t *caps, mdns_avcaps_source_t source)
{
    uint8_t mask = source_mask(source);
    uint8_t direction = (mask & (SCREEN | CAMERA)) ? VIDEO_SEND : AUDIO_SEND;
    return add_claim(caps, mask, direction);
}

bool mdns_avcaps_is_empty(const mdns_avcaps_t *caps)
{
    return mdns_avcaps_bits(caps) == 0;
}

bool mdns_avcaps_can_send(const mdns_avcaps_t *caps, mdns_avcaps_media_t media)
{
    return (mdns_avcaps_bits(caps) & send_direction(media)) != 0;
}

bool mdns_avcaps_can_recv(const mdns_avcaps_t *caps, mdns_avcaps_media_t media)
{
    return (mdns_avcaps_bits(caps) & recv_direction(media)) != 0;
}

bool mdns_avcaps_can_send_video(
    const mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec)
{
    return ((mdns_avcaps_bits(caps) >> VIDEO_SEND_SHIFT) & video_mask(codec)) != 0;
}

bool mdns_avcaps_can_recv_video(
    const mdns_avcaps_t *caps, mdns_avcaps_video_codec_t codec)
{
    return ((mdns_avcaps_bits(caps) >> VIDEO_RECV_SHIFT) & video_mask(codec)) != 0;
}

bool mdns_avcaps_can_send_audio(
    const mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec)
{
    return ((mdns_avcaps_bits(caps) >> AUDIO_SEND_SHIFT) & audio_mask(codec)) != 0;
}

bool mdns_avcaps_can_recv_audio(
    const mdns_avcaps_t *caps, mdns_avcaps_audio_codec_t codec)
{
    return ((mdns_avcaps_bits(caps) >> AUDIO_RECV_SHIFT) & audio_mask(codec)) != 0;
}

bool mdns_avcaps_has_source(const mdns_avcaps_t *caps, mdns_avcaps_source_t source)
{
    return (mdns_avcaps_bits(caps) & source_mask(source)) != 0;
}

mdns_avcaps_candidates_t mdns_avcaps_match_receiver(
    const mdns_avcaps_t *sender, const mdns_avcaps_t *receiver)
{
    uint64_t send = mdns_avcaps_bits(sender);
    uint64_t recv = mdns_avcaps_bits(receiver);
    mdns_avcaps_candidates_t result;
    result.private_video = (uint8_t)((send >> VIDEO_SEND_SHIFT) &
                                     (recv >> VIDEO_RECV_SHIFT) & VIDEO_CODECS);
    result.private_audio = (uint8_t)((send >> AUDIO_SEND_SHIFT) &
                                     (recv >> AUDIO_RECV_SHIFT) & AUDIO_CODECS);
    return result;
}

bool mdns_avcaps_candidates_is_empty(mdns_avcaps_candidates_t candidates)
{
    return candidates.private_video == 0 && candidates.private_audio == 0;
}

bool mdns_avcaps_candidates_has_video(
    mdns_avcaps_candidates_t candidates, mdns_avcaps_video_codec_t codec)
{
    return (candidates.private_video & video_mask(codec)) != 0;
}

bool mdns_avcaps_candidates_has_audio(
    mdns_avcaps_candidates_t candidates, mdns_avcaps_audio_codec_t codec)
{
    return (candidates.private_audio & audio_mask(codec)) != 0;
}

bool mdns_avcaps_video_codec_at(size_t index, mdns_avcaps_video_codec_t *out)
{
    if (index >= ARRAY_SIZE(video_codecs)) {
        return false;
    }
    *out = video_codecs[index].id;
    return true;
}

bool mdns_avcaps_audio_codec_at(size_t index, mdns_avcaps_audio_codec_t *out)
{
    if (index >= ARRAY_SIZE(audio_codecs)) {
        return false;
    }
    *out = audio_codecs[index].id;
    return true;
}

bool mdns_avcaps_source_at(size_t index, mdns_avcaps_source_t *out)
{
    if (index >= ARRAY_SIZE(sources)) {
        return false;
    }
    *out = sources[index].id;
    return true;
}
