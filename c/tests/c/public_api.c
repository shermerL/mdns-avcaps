#include "mdns_avcaps.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define CHECK(condition) do {                                                \
    if (!(condition)) {                                                      \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);       \
        exit(EXIT_FAILURE);                                                  \
    }                                                                        \
} while (0)

/* Independent expectations in protocol bit order. */
static const mdns_avcaps_video_codec_t video[] = {
    MDNS_AVCAPS_VIDEO_H264, MDNS_AVCAPS_VIDEO_H265, MDNS_AVCAPS_VIDEO_VP8,
    MDNS_AVCAPS_VIDEO_VP9, MDNS_AVCAPS_VIDEO_AV1
};
static const mdns_avcaps_audio_codec_t audio[] = {
    MDNS_AVCAPS_AUDIO_OPUS, MDNS_AVCAPS_AUDIO_AAC, MDNS_AVCAPS_AUDIO_PCM,
    MDNS_AVCAPS_AUDIO_FLAC, MDNS_AVCAPS_AUDIO_MP3, MDNS_AVCAPS_AUDIO_PCMU,
    MDNS_AVCAPS_AUDIO_PCMA
};
static const mdns_avcaps_source_t sources[] = {
    MDNS_AVCAPS_SOURCE_SCREEN, MDNS_AVCAPS_SOURCE_CAMERA,
    MDNS_AVCAPS_SOURCE_MIC, MDNS_AVCAPS_SOURCE_SYSTEM_AUDIO
};

static uint64_t expected_bits(uint64_t raw)
{
    uint64_t bits = raw & UINT64_C(0x0000007f7f1f1fff);
    if (!(raw & 1)) {
        bits &= ~UINT64_C(0x1f30);
    }
    if (!(raw & 2)) {
        bits &= ~UINT64_C(0x1f0000);
    }
    if (!(raw & 4)) {
        bits &= ~UINT64_C(0x7f0000c0);
    }
    if (!(raw & 8)) {
        bits &= ~UINT64_C(0x7f00000000);
    }
    return bits;
}

static bool bit_set(uint64_t bits, size_t position)
{
    return (bits & (UINT64_C(1) << position)) != 0;
}

static void check_declaration(const mdns_avcaps_t *caps, uint64_t expected)
{
    CHECK(mdns_avcaps_bits(caps) == expected);
    CHECK(mdns_avcaps_is_empty(caps) == (expected == 0));
    CHECK(mdns_avcaps_can_send(caps, MDNS_AVCAPS_MEDIA_VIDEO) == bit_set(expected, 0));
    CHECK(mdns_avcaps_can_recv(caps, MDNS_AVCAPS_MEDIA_VIDEO) == bit_set(expected, 1));
    CHECK(mdns_avcaps_can_send(caps, MDNS_AVCAPS_MEDIA_AUDIO) == bit_set(expected, 2));
    CHECK(mdns_avcaps_can_recv(caps, MDNS_AVCAPS_MEDIA_AUDIO) == bit_set(expected, 3));
    for (size_t i = 0; i < COUNT(sources); ++i) {
        CHECK(mdns_avcaps_has_source(caps, sources[i]) == bit_set(expected, 4 + i));
    }
    for (size_t i = 0; i < COUNT(video); ++i) {
        CHECK(mdns_avcaps_can_send_video(caps, video[i]) == bit_set(expected, 8 + i));
        CHECK(mdns_avcaps_can_recv_video(caps, video[i]) == bit_set(expected, 16 + i));
    }
    for (size_t i = 0; i < COUNT(audio); ++i) {
        CHECK(mdns_avcaps_can_send_audio(caps, audio[i]) == bit_set(expected, 24 + i));
        CHECK(mdns_avcaps_can_recv_audio(caps, audio[i]) == bit_set(expected, 32 + i));
    }

    char hex[17];
    CHECK(snprintf(hex, sizeof(hex), "%016" PRIx64, expected) == 16);
    mdns_avcaps_txt_t txt = mdns_avcaps_to_txt_value(caps);
    CHECK(sizeof(txt.bytes) == 16 && memcmp(txt.bytes, hex, 16) == 0);
    mdns_avcaps_t round_trip;
    CHECK(mdns_avcaps_from_txt_value(txt.bytes, sizeof(txt.bytes), &round_trip) == MDNS_AVCAPS_OK);
    CHECK(mdns_avcaps_bits(&round_trip) == expected);
}

static void check_external(uint64_t raw)
{
    uint64_t expected = expected_bits(raw);
    mdns_avcaps_t caps = mdns_avcaps_from_bits(raw);
    check_declaration(&caps, expected);

    char hex[17];
    CHECK(snprintf(hex, sizeof(hex), "%016" PRIX64, raw) == 16);
    CHECK(mdns_avcaps_from_txt_value((const uint8_t *)hex, 16, &caps) == MDNS_AVCAPS_OK);
    check_declaration(&caps, expected);
}

static void test_bits(void)
{
    for (unsigned i = 0; i < 64; ++i) {
        uint64_t bit = UINT64_C(1) << i;
        check_external(bit);
        check_external(bit | 0xf);
    }
    /* Cross all 16 direction sets with all 16 source sets, with and
     * without the upper codec and reserved fields populated. */
    for (unsigned low = 0; low < 256; ++low) {
        check_external(low);
        check_external(UINT64_C(0xffffffffffffff00) | low);
    }
    check_external(0x10112);
}

static void test_txt_arguments(void)
{
    mdns_avcaps_t out = mdns_avcaps_from_bits(2);
    const uint8_t bad[17] = {0xff};
    CHECK(mdns_avcaps_from_txt_value(NULL, 0, NULL) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(mdns_avcaps_from_txt_value(bad, 15, NULL) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(mdns_avcaps_from_txt_value(bad, 16, NULL) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(mdns_avcaps_from_txt_value(NULL, 16, &out) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(mdns_avcaps_from_txt_value(NULL, 1, &out) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(mdns_avcaps_from_txt_value(NULL, 0, &out) == MDNS_AVCAPS_INVALID_LENGTH);
    const size_t lengths[] = {0, 8, 15, 17};
    for (size_t i = 0; i < COUNT(lengths); ++i) {
        CHECK(mdns_avcaps_from_txt_value(bad, lengths[i], &out) == MDNS_AVCAPS_INVALID_LENGTH);
        CHECK(mdns_avcaps_bits(&out) == 2);
    }

    union {
        uint64_t alignment;
        uint8_t bytes[17];
    } storage;
    uint8_t *unaligned = storage.bytes + 1;
    memcpy(unaligned, "000000010003000A", 16);
    CHECK(mdns_avcaps_from_txt_value(unaligned, 16, &out) == MDNS_AVCAPS_OK);
    memset(unaligned, '0', 16);
    check_declaration(&out, UINT64_C(0x10003000a));
    CHECK(mdns_avcaps_from_txt_value(unaligned, 16, &out) == MDNS_AVCAPS_OK);
    check_declaration(&out, 0);
}

static void test_byte_substitutions(void)
{
    static const char digits[] = "0123456789abcdefABCDEF";
    static const char inputs[][17] = {"0000000000000000", "FfFfFfFfFfFfFfFf"};
    unsigned valid = 0, invalid = 0;
    for (size_t base = 0; base < COUNT(inputs); ++base) {
        for (size_t pos = 0; pos < 16; ++pos) {
            uint8_t data[16];
            memcpy(data, inputs[base], sizeof(data));
            for (unsigned byte = 0; byte <= 255; ++byte) {
                data[pos] = (uint8_t)byte;
                mdns_avcaps_t caps = mdns_avcaps_from_bits(2);
                mdns_avcaps_status_t status = mdns_avcaps_from_txt_value(data, 16, &caps);
                const char *match = memchr(digits, (int)byte, sizeof(digits) - 1);
                if (match == NULL) {
                    CHECK(status == MDNS_AVCAPS_INVALID_HEX);
                    CHECK(mdns_avcaps_bits(&caps) == 2);
                    ++invalid;
                    continue;
                }

                unsigned digit = (unsigned)(match - digits);
                if (digit >= 16) {
                    digit = 10 + (digit - 16); /* The second spelling of A through F. */
                }
                unsigned shift = 4u * (15u - (unsigned)pos);
                uint64_t raw = base == 0 ? 0 : UINT64_MAX;
                raw = (raw & ~(UINT64_C(0xf) << shift)) | ((uint64_t)digit << shift);
                CHECK(status == MDNS_AVCAPS_OK);
                check_declaration(&caps, expected_bits(raw));
                ++valid;
            }
        }
    }
    CHECK(valid == 704 && invalid == 7488);
    printf("%u byte substitutions, %u valid and %u invalid hex\n", valid + invalid, valid, invalid);
}

typedef mdns_avcaps_status_t (*add_fn)(mdns_avcaps_t *, uint8_t);
typedef bool (*query_fn)(const mdns_avcaps_t *, uint8_t);

static void check_add(add_fn add, uint8_t id, uint64_t expected)
{
    mdns_avcaps_t empty = {0};
    mdns_avcaps_t caps = empty;
    CHECK(add(NULL, id) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(add(&caps, id) == MDNS_AVCAPS_OK);
    check_declaration(&caps, expected);
    CHECK(add(&caps, id) == MDNS_AVCAPS_OK);
    check_declaration(&caps, expected);
    CHECK(mdns_avcaps_is_empty(&empty));
}

static void test_claims(void)
{
    check_add(mdns_avcaps_add_send, MDNS_AVCAPS_MEDIA_VIDEO, 1);
    check_add(mdns_avcaps_add_recv, MDNS_AVCAPS_MEDIA_VIDEO, 2);
    check_add(mdns_avcaps_add_send, MDNS_AVCAPS_MEDIA_AUDIO, 4);
    check_add(mdns_avcaps_add_recv, MDNS_AVCAPS_MEDIA_AUDIO, 8);
    const uint64_t source_bits[] = {0x11, 0x21, 0x44, 0x84};
    for (size_t i = 0; i < COUNT(sources); ++i) {
        check_add(mdns_avcaps_add_source, sources[i], source_bits[i]);
    }
    for (size_t i = 0; i < COUNT(video); ++i) {
        check_add(mdns_avcaps_add_send_video, video[i], 1 | (UINT64_C(1) << (8 + i)));
        check_add(mdns_avcaps_add_recv_video, video[i], 2 | (UINT64_C(1) << (16 + i)));
    }
    for (size_t i = 0; i < COUNT(audio); ++i) {
        check_add(mdns_avcaps_add_send_audio, audio[i], 4 | (UINT64_C(1) << (24 + i)));
        check_add(mdns_avcaps_add_recv_audio, audio[i], 8 | (UINT64_C(1) << (32 + i)));
    }
    mdns_avcaps_t local = {0};
    CHECK(mdns_avcaps_add_source(&local, MDNS_AVCAPS_SOURCE_SCREEN) == MDNS_AVCAPS_OK);
    CHECK(mdns_avcaps_add_source(&local, MDNS_AVCAPS_SOURCE_SYSTEM_AUDIO) == MDNS_AVCAPS_OK);
    check_declaration(&local, 0x95);
    check_external(0x90);
}

static void check_invalid(add_fn add, query_fn query, uint8_t id)
{
    /* Include reserved bits to detect any write on the failure path. */
    mdns_avcaps_t caps = {UINT64_MAX};
    CHECK(add(&caps, id) == MDNS_AVCAPS_INVALID_ARGUMENT);
    CHECK(!query(&caps, id));
    CHECK(caps.private_bits == UINT64_MAX);
}

static void test_identifiers(void)
{
    CHECK(MDNS_AVCAPS_OK == 0 && MDNS_AVCAPS_INVALID_ARGUMENT == 1);
    CHECK(MDNS_AVCAPS_INVALID_LENGTH == 2 && MDNS_AVCAPS_INVALID_HEX == 3);
    CHECK(MDNS_AVCAPS_MEDIA_VIDEO == 0x10 && MDNS_AVCAPS_MEDIA_AUDIO == 0x11);
    mdns_avcaps_t all = mdns_avcaps_from_bits(UINT64_MAX);
    mdns_avcaps_candidates_t candidates = mdns_avcaps_match_receiver(&all, &all);
    for (unsigned i = 0; i <= 255; ++i) {
        uint8_t id = (uint8_t)i;
        if (i < 0x10 || i > 0x11) {
            check_invalid(mdns_avcaps_add_send, mdns_avcaps_can_send, id);
            check_invalid(mdns_avcaps_add_recv, mdns_avcaps_can_recv, id);
        }
        if (i < 0x20 || i > 0x23) {
            check_invalid(mdns_avcaps_add_source, mdns_avcaps_has_source, id);
        }
        if (i < 0x30 || i > 0x34) {
            check_invalid(mdns_avcaps_add_send_video, mdns_avcaps_can_send_video, id);
            check_invalid(mdns_avcaps_add_recv_video, mdns_avcaps_can_recv_video, id);
        }
        if (i < 0x40 || i > 0x46) {
            check_invalid(mdns_avcaps_add_send_audio, mdns_avcaps_can_send_audio, id);
            check_invalid(mdns_avcaps_add_recv_audio, mdns_avcaps_can_recv_audio, id);
        }
        CHECK(mdns_avcaps_candidates_has_video(candidates, id) == (i >= 0x30 && i <= 0x34));
        CHECK(mdns_avcaps_candidates_has_audio(candidates, id) == (i >= 0x40 && i <= 0x46));
    }
}

static void check_order(bool (*at)(size_t, uint8_t *), const uint8_t *ids,
                        size_t count, unsigned first_id)
{
    uint8_t front = 0, back = 0;
    for (size_t i = 0; i < count; ++i) {
        size_t j = count - 1 - i;
        CHECK(at(i, &front) && at(j, &back));
        CHECK(front == ids[i] && front == first_id + i);
        CHECK(back == ids[j]);
    }
    uint8_t saved = front;
    CHECK(!at(count, &front) && front == saved);
    CHECK(!at(SIZE_MAX, &front) && front == saved);
}

static void test_defensive_normalization(void)
{
    /* Both input paths store a normalized declaration before any query. */
    mdns_avcaps_t parsed = mdns_avcaps_from_bits(UINT64_MAX);
    CHECK(parsed.private_bits == UINT64_C(0x0000007f7f1f1fff));
    const uint8_t mixed[] = "8000000000010112";
    CHECK(mdns_avcaps_from_txt_value(mixed, sizeof(mixed) - 1, &parsed) == MDNS_AVCAPS_OK);
    CHECK(parsed.private_bits == UINT64_C(0x10002));

    /* Inject raw bits to exercise the internal storage boundary. */
    mdns_avcaps_t caps = {0x100};
    CHECK(mdns_avcaps_add_send(&caps, MDNS_AVCAPS_MEDIA_VIDEO) == MDNS_AVCAPS_OK);
    check_declaration(&caps, 1);

    const uint64_t raw = UINT64_C(0x80000001010101f0);
    mdns_avcaps_t dirty = {raw};
    mdns_avcaps_t all = mdns_avcaps_from_bits(UINT64_MAX);
    check_declaration(&dirty, 0);
    CHECK(mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&dirty, &all)));
    CHECK(mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&all, &dirty)));
    CHECK(dirty.private_bits == raw);
    const uint8_t bad[16] = {0};
    CHECK(mdns_avcaps_from_txt_value(bad, 16, &dirty) == MDNS_AVCAPS_INVALID_HEX);
    CHECK(dirty.private_bits == raw);

    caps = dirty;
    CHECK(mdns_avcaps_add_source(&caps, MDNS_AVCAPS_SOURCE_CAMERA) == MDNS_AVCAPS_OK);
    CHECK(caps.private_bits == 0x21);
    caps = dirty;
    CHECK(mdns_avcaps_add_recv_video(&caps, MDNS_AVCAPS_VIDEO_AV1) == MDNS_AVCAPS_OK);
    CHECK(caps.private_bits == UINT64_C(0x100002));
    caps = dirty;
    CHECK(mdns_avcaps_add_send_audio(&caps, MDNS_AVCAPS_AUDIO_AAC) == MDNS_AVCAPS_OK);
    CHECK(caps.private_bits == UINT64_C(0x2000004));
    caps = dirty;
    CHECK(mdns_avcaps_add_recv(&caps, MDNS_AVCAPS_MEDIA_AUDIO) == MDNS_AVCAPS_OK);
    CHECK(caps.private_bits == 8);
}

static void test_matching(void)
{
    mdns_avcaps_candidates_t empty = {0};
    CHECK(mdns_avcaps_candidates_is_empty(empty));
    mdns_avcaps_t camera = mdns_avcaps_from_bits(UINT64_C(0x1001165));
    mdns_avcaps_t display = mdns_avcaps_from_bits(UINT64_C(0x10003000a));
    mdns_avcaps_candidates_t forward = mdns_avcaps_match_receiver(&camera, &display);
    CHECK(!mdns_avcaps_candidates_is_empty(forward));
    CHECK(mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&display, &camera)));
    CHECK(mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&camera, &camera)));
    camera = mdns_avcaps_from_bits(UINT64_C(0x1001105));
    mdns_avcaps_candidates_t no_sources = mdns_avcaps_match_receiver(&camera, &display);
    display = mdns_avcaps_from_bits(2);
    CHECK(mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&camera, &display)));
    for (size_t i = 0; i < COUNT(video); ++i) {
        CHECK(mdns_avcaps_candidates_has_video(forward, video[i]) == (i == 0));
        CHECK(mdns_avcaps_candidates_has_video(no_sources, video[i]) == (i == 0));
    }
    for (size_t i = 0; i < COUNT(audio); ++i) {
        CHECK(mdns_avcaps_candidates_has_audio(forward, audio[i]) == (i == 0));
        CHECK(mdns_avcaps_candidates_has_audio(no_sources, audio[i]) == (i == 0));
    }

    mdns_avcaps_t a = mdns_avcaps_from_bits(UINT64_C(0x100000109));
    mdns_avcaps_t b = mdns_avcaps_from_bits(UINT64_C(0x1010006));
    mdns_avcaps_candidates_t ab = mdns_avcaps_match_receiver(&a, &b);
    mdns_avcaps_candidates_t ba = mdns_avcaps_match_receiver(&b, &a);
    CHECK(!mdns_avcaps_candidates_is_empty(ab) && !mdns_avcaps_candidates_is_empty(ba));
    CHECK(mdns_avcaps_candidates_has_video(ab, MDNS_AVCAPS_VIDEO_H264));
    CHECK(!mdns_avcaps_candidates_has_audio(ab, MDNS_AVCAPS_AUDIO_OPUS));
    CHECK(!mdns_avcaps_candidates_has_video(ba, MDNS_AVCAPS_VIDEO_H264));
    CHECK(mdns_avcaps_candidates_has_audio(ba, MDNS_AVCAPS_AUDIO_OPUS));
}

int main(void)
{
    test_bits();
    test_txt_arguments();
    test_byte_substitutions();
    test_claims();
    test_identifiers();
    check_order(mdns_avcaps_video_codec_at, video, COUNT(video), 0x30);
    check_order(mdns_avcaps_audio_codec_at, audio, COUNT(audio), 0x40);
    check_order(mdns_avcaps_source_at, sources, COUNT(sources), 0x20);
    test_defensive_normalization();
    test_matching();
    puts("C API checks passed");
    return EXIT_SUCCESS;
}
