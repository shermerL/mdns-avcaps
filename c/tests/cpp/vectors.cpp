#include "mdns_avcaps.hpp"
#include "../vector_table.h"

using namespace mdns_avcaps;

// Protocol bit order, independent of the wrapper's enumeration functions.
static const VideoCodec videos[] = {
    VideoCodec::H264, VideoCodec::H265, VideoCodec::VP8, VideoCodec::VP9, VideoCodec::AV1
};
static const AudioCodec audios[] = {
    AudioCodec::Opus, AudioCodec::AAC, AudioCodec::PCM, AudioCodec::FLAC,
    AudioCodec::MP3, AudioCodec::PCMU, AudioCodec::PCMA
};
static const Source sources[] = {
    Source::Screen, Source::Camera, Source::Mic, Source::SystemAudio
};

template<class Range, class Item, size_t N>
static void check_range(Range range, const Item (&items)[N], uint64_t bits)
{
    auto it = range.begin();
    for (size_t i = 0; i < N; ++i) {
        if (bits & (UINT64_C(1) << i)) {
            CHECK(it != range.end() && *it == items[i]);
            ++it;
        }
    }
    CHECK(it == range.end());
}

static size_t valid, bad_length, bad_hex;

static void check_codec(char **fields)
{
    const char *hex = fields[1], *status = fields[2], *expected = fields[3];
    uint8_t bytes[256];
    size_t length = strlen(hex) / 2;
    CHECK(length <= sizeof bytes && length * 2 == strlen(hex));
    for (size_t i = 0; i < length; ++i) {
        bytes[i] = static_cast<uint8_t>(digit(hex[2 * i]) * 16 + digit(hex[2 * i + 1]));
    }

    auto value = Capabilities::from_bits(1);
    Status result = Capabilities::from_txt_value(bytes, length, value);
    if (length == 16) {
        TxtValue txt;
        memcpy(txt.bytes, bytes, sizeof txt.bytes);
        auto copy = Capabilities::from_bits(1);
        CHECK(Capabilities::from_txt_value(txt, copy) == result);
        CHECK(copy.bits() == value.bits());
    }
    if (strcmp(status, "invalid") == 0) {
        CHECK(strcmp(expected, "-") == 0 && value.bits() == 1);
        if (length != 16) {
            CHECK(result == Status::InvalidLength);
            ++bad_length;
        } else {
            CHECK(result == Status::InvalidHex);
            ++bad_hex;
        }
        return;
    }

    CHECK(strcmp(status, "ok") == 0 && result == Status::Ok);
    CHECK(length == 16 && strlen(expected) == 16);
    uint64_t bits = 0;
    for (size_t i = 0; i < 16; ++i) {
        bits = bits * 16 + digit(expected[i]);
    }
    CHECK(value.bits() == bits);
    CHECK(memcmp(value.to_txt_value().bytes, expected, 16) == 0);
    check_range(value.sources(), sources, bits >> 4);
    check_range(value.send_video_codecs(), videos, bits >> 8);
    check_range(value.recv_video_codecs(), videos, bits >> 16);
    check_range(value.send_audio_codecs(), audios, bits >> 24);
    check_range(value.recv_audio_codecs(), audios, bits >> 32);
    ++valid;
}

template<class Range, class Item, size_t N>
static void check_labels(Range range, const Item (&items)[N],
                         const char *const (&names)[N], const char *list)
{
    const bool empty = strcmp(list, "-") == 0;
    size_t i = 0;
    for (Item item : range) {
        while (i < N && item != items[i]) {
            ++i;
        }
        CHECK(i < N);
        list = take_label(list, names[i]);
        ++i;
    }
    CHECK(empty || !list);
}

static void check_direction(Candidates candidates, const char *video, const char *audio)
{
    static const char *const video_names[] = {"H264", "H265", "VP8", "VP9", "AV1"};
    static const char *const audio_names[] = {"opus", "AAC", "PCM", "FLAC", "MP3", "PCMU", "PCMA"};
    CHECK(candidates.is_empty() == (strcmp(video, "-") == 0 && strcmp(audio, "-") == 0));
    check_labels(candidates.video(), videos, video_names, video);
    check_labels(candidates.audio(), audios, audio_names, audio);
}

static Capabilities parse(const char *input)
{
    Capabilities value;
    CHECK(Capabilities::from_txt_value(reinterpret_cast<const uint8_t *>(input),
                                       strlen(input), value) == Status::Ok);
    return value;
}

static void check_matching(char **fields)
{
    auto a = parse(fields[1]);
    auto b = parse(fields[2]);
    check_direction(a.match_receiver(b), fields[3], fields[4]);
    check_direction(b.match_receiver(a), fields[5], fields[6]);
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
