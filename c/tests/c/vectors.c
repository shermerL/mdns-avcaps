#include "mdns_avcaps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Read the same fixtures as the other implementations, including empty fields. */
static const char *file_name;
static size_t line_number;

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s:%zu: %s\n", file_name, line_number, #expr); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void run_table(const char *path, const char *header, size_t columns,
                      size_t rows, void (*check_row)(char **))
{
    char line[512], names[64][64], *fields[7];
    size_t count = 0;
    file_name = path;
    line_number = 0;
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    CHECK(rows <= 64 && columns <= 7);
    while (fgets(line, sizeof line, file)) {
        ++line_number;
        size_t end = strcspn(line, "\r\n");
        CHECK(strcmp(line + end, "\n") == 0 || strcmp(line + end, "\r\n") == 0);
        line[end] = '\0';
        if (line_number == 1) {
            CHECK(strcmp(line, header) == 0);
            continue;
        }

        CHECK(count < rows);
        fields[0] = line;
        for (size_t i = 1; i < columns; ++i) {
            char *tab = strchr(fields[i - 1], '\t');
            CHECK(tab != NULL);
            *tab = '\0';
            fields[i] = tab + 1;
        }
        CHECK(strchr(fields[columns - 1], '\t') == NULL);
        CHECK(fields[0][0] && strlen(fields[0]) < sizeof names[0]);
        for (size_t i = 0; i < count; ++i) {
            CHECK(strcmp(fields[0], names[i]) != 0);
        }
        strcpy(names[count++], fields[0]);
        check_row(fields);
    }
    CHECK(!ferror(file) && count == rows);
    CHECK(fclose(file) == 0);
    printf("%s: %zu cases passed\n", path, count);
}

static unsigned digit(char c)
{
    const char *digits = "0123456789abcdef";
    const char *p = strchr(digits, c);
    CHECK(p && *p);
    return (unsigned)(p - digits);
}

static size_t valid, bad_length, bad_hex;

static void check_codec(char **fields)
{
    const char *hex = fields[1], *status = fields[2], *expected = fields[3];
    uint8_t bytes[256];
    size_t len = strlen(hex) / 2;
    CHECK(len <= sizeof bytes && len * 2 == strlen(hex));
    bool all_hex = true;
    for (size_t i = 0; i < len; ++i) {
        uint8_t c = (uint8_t)(digit(hex[i * 2]) * 16 + digit(hex[i * 2 + 1]));
        bytes[i] = c;
        if (!c || !strchr("0123456789abcdefABCDEF", c)) {
            all_hex = false;
        }
    }

    mdns_avcaps_t value = mdns_avcaps_from_bits(1);
    mdns_avcaps_status_t result = mdns_avcaps_from_txt_value(bytes, len, &value);
    if (strcmp(status, "invalid") == 0) {
        CHECK(strcmp(expected, "-") == 0 && mdns_avcaps_bits(&value) == 1);
        if (len != 16) {
            CHECK(result == MDNS_AVCAPS_INVALID_LENGTH);
            ++bad_length;
        } else {
            CHECK(!all_hex && result == MDNS_AVCAPS_INVALID_HEX);
            ++bad_hex;
        }
        return;
    }

    CHECK(strcmp(status, "ok") == 0 && result == MDNS_AVCAPS_OK);
    CHECK(len == 16 && all_hex && strlen(expected) == 16);
    uint64_t bits = 0;
    for (size_t i = 0; i < 16; ++i) {
        bits = bits * 16 + digit(expected[i]);
    }
    CHECK(mdns_avcaps_bits(&value) == bits);
    mdns_avcaps_txt_t encoded = mdns_avcaps_to_txt_value(&value);
    CHECK(memcmp(encoded.bytes, expected, 16) == 0);
    mdns_avcaps_t parsed;
    CHECK(mdns_avcaps_from_txt_value(encoded.bytes, 16, &parsed) == MDNS_AVCAPS_OK);
    CHECK(mdns_avcaps_bits(&parsed) == bits);
    ++valid;
}

/* A consumed list ends at NULL. A dash stands for an empty list. */
static const char *take_label(const char *list, const char *label)
{
    size_t length = strlen(label);
    CHECK(list && strncmp(list, label, length) == 0);
    if (!list[length]) {
        return NULL;
    }
    CHECK(list[length] == ',' && list[length + 1]);
    return list + length + 1;
}

static void check_direction(mdns_avcaps_candidates_t candidates,
                            const char *video, const char *audio)
{
    /* Map identifiers to protocol labels independently of enumeration order. */
    static const char *const labels[256] = {
        [MDNS_AVCAPS_VIDEO_H264] = "H264", [MDNS_AVCAPS_VIDEO_H265] = "H265",
        [MDNS_AVCAPS_VIDEO_VP8] = "VP8",   [MDNS_AVCAPS_VIDEO_VP9] = "VP9",
        [MDNS_AVCAPS_VIDEO_AV1] = "AV1",
        [MDNS_AVCAPS_AUDIO_OPUS] = "opus", [MDNS_AVCAPS_AUDIO_AAC] = "AAC",
        [MDNS_AVCAPS_AUDIO_PCM] = "PCM",   [MDNS_AVCAPS_AUDIO_FLAC] = "FLAC",
        [MDNS_AVCAPS_AUDIO_MP3] = "MP3",   [MDNS_AVCAPS_AUDIO_PCMU] = "PCMU",
        [MDNS_AVCAPS_AUDIO_PCMA] = "PCMA"
    };
    bool no_video = strcmp(video, "-") == 0;
    bool no_audio = strcmp(audio, "-") == 0;
    CHECK(mdns_avcaps_candidates_is_empty(candidates) == (no_video && no_audio));
    mdns_avcaps_video_codec_t v;
    mdns_avcaps_audio_codec_t a;
    for (size_t i = 0; mdns_avcaps_video_codec_at(i, &v); ++i) {
        CHECK(i < 5 && labels[v]);
        if (mdns_avcaps_candidates_has_video(candidates, v)) {
            video = take_label(video, labels[v]);
        }
    }
    for (size_t i = 0; mdns_avcaps_audio_codec_at(i, &a); ++i) {
        CHECK(i < 7 && labels[a]);
        if (mdns_avcaps_candidates_has_audio(candidates, a)) {
            audio = take_label(audio, labels[a]);
        }
    }
    CHECK(no_video || !video);
    CHECK(no_audio || !audio);
}

static void check_matching(char **fields)
{
    mdns_avcaps_t a, b;
    CHECK(mdns_avcaps_from_txt_value((const uint8_t *)fields[1], strlen(fields[1]), &a)
          == MDNS_AVCAPS_OK);
    CHECK(mdns_avcaps_from_txt_value((const uint8_t *)fields[2], strlen(fields[2]), &b)
          == MDNS_AVCAPS_OK);
    check_direction(mdns_avcaps_match_receiver(&a, &b), fields[3], fields[4]);
    check_direction(mdns_avcaps_match_receiver(&b, &a), fields[5], fields[6]);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s codec.tsv matching.tsv\n", argv[0]);
        return EXIT_FAILURE;
    }
    run_table(argv[1], "case\tinput_hex\tstatus\texpected", 4, 47, check_codec);
    CHECK(valid == 29 && bad_length == 8 && bad_hex == 10);
    run_table(argv[2], "case\ta\tb\ta_to_b_video\ta_to_b_audio\tb_to_a_video\tb_to_a_audio",
              7, 41, check_matching);
    return EXIT_SUCCESS;
}
