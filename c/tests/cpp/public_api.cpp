#include "mdns_avcaps.hpp"
#include "mdns_avcaps.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace mdns_avcaps;

#define CHECK(condition) do {                                                \
    if (!(condition)) {                                                      \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);       \
        exit(EXIT_FAILURE);                                                  \
    }                                                                        \
} while (0)

static_assert(sizeof(Status) == 1, "Status must be one byte");
static_assert(sizeof(Media) == 1, "Media must be one byte");
static_assert(sizeof(Source) == 1, "Source must be one byte");
static_assert(sizeof(VideoCodec) == 1, "VideoCodec must be one byte");
static_assert(sizeof(AudioCodec) == 1, "AudioCodec must be one byte");
static_assert(sizeof(TxtValue::bytes) == 16, "TXT values have 16 bytes");

static void check_parse(const TxtValue& txt, Status status, uint64_t expected)
{
    Capabilities bytes = Capabilities::from_bits(9);
    Capabilities value = bytes;
    CHECK(Capabilities::from_txt_value(txt.bytes, sizeof(txt.bytes), bytes) == status);
    CHECK(Capabilities::from_txt_value(txt, value) == status);
    CHECK(bytes.bits() == expected);
    CHECK(value.bits() == expected);
}

static void test_conversions()
{
    // Only video reception and its H264 claim survive normalization.
    const uint64_t raw = UINT64_C(0x8000000000010112);
    const Capabilities caps = Capabilities::from_bits(raw);
    const mdns_avcaps_t native = mdns_avcaps_from_bits(raw);
    CHECK(caps.bits() == 0x10002);
    CHECK(caps.bits() == mdns_avcaps_bits(&native));
    const TxtValue encoded = caps.to_txt_value();
    const TxtValue reference = mdns_avcaps_to_txt_value(&native);
    CHECK(memcmp(encoded.bytes, reference.bytes, sizeof(encoded.bytes)) == 0);
    check_parse(encoded, Status::Ok, caps.bits());

    TxtValue txt;
    memcpy(txt.bytes, "000000010003000A", sizeof(txt.bytes));
    check_parse(txt, Status::Ok, UINT64_C(0x10003000a));
    Capabilities out;
    CHECK(Capabilities::from_txt_value(txt, out) == Status::Ok);
    txt.bytes[0] = 0;
    CHECK(memcmp(out.to_txt_value().bytes, "000000010003000a", 16) == 0);
    check_parse(txt, Status::InvalidHex, 9);
    check_parse(Capabilities{}.to_txt_value(), Status::Ok, 0);

    CHECK(Capabilities::from_txt_value(nullptr, 1, out) == Status::InvalidArgument);
    CHECK(Capabilities::from_txt_value(nullptr, 0, out) == Status::InvalidLength);
    CHECK(Capabilities::from_txt_value(txt.bytes, 15, out) == Status::InvalidLength);
    CHECK(out.bits() == UINT64_C(0x10003000a));
}

static void test_updates()
{
    Capabilities caps;
    CHECK(caps.is_empty());
    CHECK(caps.add_send_video(VideoCodec::H264) == Status::Ok);
    const Capabilities copy = caps;
    const Source unknown = static_cast<Source>(0xff);
    CHECK(caps.add_source(unknown) == Status::InvalidArgument);
    CHECK(caps.bits() == 0x101);
    CHECK(caps.add_send_audio(AudioCodec::Opus) == Status::Ok);
    CHECK(caps.add_send_audio(AudioCodec::Opus) == Status::Ok);
    CHECK(caps.bits() == 0x01000105);
    CHECK(copy.bits() == 0x101);
    CHECK(caps.can_send(Media::Video) && caps.can_send(Media::Audio));
    CHECK(!caps.can_recv(Media::Video) && !caps.can_recv(Media::Audio));
    CHECK(caps.can_send_video(VideoCodec::H264));
    CHECK(caps.can_send_audio(AudioCodec::Opus));
    CHECK(!caps.has_source(Source::Camera));

    CHECK(caps.add_recv_video(VideoCodec::VP8) == Status::Ok);
    CHECK(caps.add_recv_audio(AudioCodec::AAC) == Status::Ok);
    CHECK(caps.add_source(Source::Camera) == Status::Ok);
    CHECK(caps.can_recv_video(VideoCodec::VP8));
    CHECK(caps.can_recv_audio(AudioCodec::AAC));
    CHECK(caps.has_source(Source::Camera));
    CHECK(!caps.can_recv_video(VideoCodec::H264));
    CHECK(!caps.can_recv_audio(AudioCodec::Opus));

    // An explicit cast can still produce an identifier of the wrong category.
    const Media media = static_cast<Media>(0);
    const VideoCodec video = static_cast<VideoCodec>(AudioCodec::Opus);
    const AudioCodec audio = static_cast<AudioCodec>(VideoCodec::H264);
    const uint64_t before = caps.bits();
    CHECK(caps.add_send(media) == Status::InvalidArgument);
    CHECK(caps.add_recv(media) == Status::InvalidArgument);
    CHECK(caps.add_send_video(video) == Status::InvalidArgument);
    CHECK(caps.add_recv_video(video) == Status::InvalidArgument);
    CHECK(caps.add_send_audio(audio) == Status::InvalidArgument);
    CHECK(caps.add_recv_audio(audio) == Status::InvalidArgument);
    CHECK(caps.bits() == before);
    CHECK(!caps.can_send(media) && !caps.can_recv(media));
    CHECK(!caps.can_send_video(video) && !caps.can_recv_video(video));
    CHECK(!caps.can_send_audio(audio) && !caps.can_recv_audio(audio));
    CHECK(!caps.has_source(unknown));
}

static void test_builder()
{
    Capabilities out;
    CHECK(out.add_recv(Media::Audio) == Status::Ok);
    Builder failed;
    failed.add_send_video(VideoCodec::H264)
          .add_source(static_cast<Source>(0xff))
          .add_send_audio(AudioCodec::Opus);
    CHECK(failed.build(out) == Status::InvalidArgument);
    CHECK(out.bits() == 8);
    CHECK(failed.add_recv(Media::Video).build(out) == Status::InvalidArgument);
    CHECK(out.bits() == 8);

    Builder screen;
    screen.add_source(Source::Screen);
    Builder with_audio = screen;
    with_audio.add_source(Source::SystemAudio);
    for (int i = 0; i < 2; ++i) {
        CHECK(screen.build(out) == Status::Ok);
        CHECK(out.bits() == 0x11);
        CHECK(with_audio.build(out) == Status::Ok);
        CHECK(out.bits() == 0x95);
    }

    CHECK(Builder{}.add_send(Media::Video).add_recv(Media::Audio).build(out) == Status::Ok);
    CHECK(out.bits() == 9);
    CHECK(Builder{}.build(out) == Status::Ok);
    CHECK(out.is_empty());
}

template<class Item, size_t N>
static void check_index(bool (*at)(size_t, Item&), const Item (&expected)[N])
{
    Item item{};
    for (size_t i = 0; i < N; ++i) {
        CHECK(at(i, item));
        CHECK(item == expected[i]);
    }
    CHECK(!at(N, item));
    CHECK(item == expected[N - 1]);
    CHECK(!at(SIZE_MAX, item));
    CHECK(item == expected[N - 1]);
}

template<class Range, class Item, size_t N>
static void check_range(const Range& range, const Item (&expected)[N])
{
    size_t i = 0;
    for (auto item : range) {
        CHECK(i < N);
        CHECK(item == expected[i]);
        ++i;
    }
    CHECK(i == N);
}

template<class Range>
static void check_empty(const Range& range)
{
    CHECK(range.begin() == range.end());
}

static void test_enumeration()
{
    const VideoCodec video[] = {
        VideoCodec::H264, VideoCodec::H265, VideoCodec::VP8,
        VideoCodec::VP9, VideoCodec::AV1
    };
    const AudioCodec audio[] = {
        AudioCodec::Opus, AudioCodec::AAC, AudioCodec::PCM, AudioCodec::FLAC,
        AudioCodec::MP3, AudioCodec::PCMU, AudioCodec::PCMA
    };
    const Source sources[] = {
        Source::Screen, Source::Camera, Source::Mic, Source::SystemAudio
    };
    check_index(video_codec_at, video);
    check_index(audio_codec_at, audio);
    check_index(source_at, sources);

    constexpr Capabilities empty;
    constexpr Candidates none;
    CHECK(empty.is_empty() && none.is_empty());
    check_empty(empty.send_video_codecs());
    check_empty(empty.recv_video_codecs());
    check_empty(empty.send_audio_codecs());
    check_empty(empty.recv_audio_codecs());
    check_empty(empty.sources());
    check_empty(none.video());
    check_empty(none.audio());

    const Capabilities full = Capabilities::from_bits(UINT64_MAX);
    check_range(full.send_video_codecs(), video);
    check_range(full.recv_video_codecs(), video);
    check_range(full.send_audio_codecs(), audio);
    check_range(full.recv_audio_codecs(), audio);
    check_range(full.sources(), sources);
    check_range(full.match_receiver(full).video(), video);
    check_range(full.match_receiver(full).audio(), audio);
}

static void test_snapshots()
{
    Capabilities device;
    const Status status = Builder{}
        .add_send_video(VideoCodec::AV1).add_send_video(VideoCodec::H264)
        .add_recv_video(VideoCodec::VP8)
        .add_send_audio(AudioCodec::PCMA).add_send_audio(AudioCodec::Opus)
        .add_recv_audio(AudioCodec::AAC)
        .add_source(Source::SystemAudio).add_source(Source::Screen)
        .build(device);
    CHECK(status == Status::Ok);
    const VideoCodec sent_video[] = {VideoCodec::H264, VideoCodec::AV1};
    const AudioCodec sent_audio[] = {AudioCodec::Opus, AudioCodec::PCMA};
    const VideoCodec received_video[] = {VideoCodec::VP8};
    const AudioCodec received_audio[] = {AudioCodec::AAC};
    const Source offered[] = {Source::Screen, Source::SystemAudio};

    const Capabilities peer = Capabilities::from_bits(UINT64_MAX);
    Candidates match = device.match_receiver(peer);
    const Candidates copy = match;
    CHECK(!match.is_empty());
    CHECK(match.has_video(VideoCodec::AV1) && !match.has_video(VideoCodec::VP8));
    CHECK(match.has_audio(AudioCodec::PCMA) && !match.has_audio(AudioCodec::AAC));
    CHECK(!match.has_video(static_cast<VideoCodec>(0xff)));
    CHECK(!match.has_audio(static_cast<AudioCodec>(0xff)));
    check_range(peer.match_receiver(device).video(), received_video);
    check_range(peer.match_receiver(device).audio(), received_audio);

    size_t count = 0;
    for (auto codec : device.match_receiver(peer).audio()) {
        CHECK(count < 2 && codec == sent_audio[count]);
        ++count;
    }
    CHECK(count == 2);

    const auto send_video = device.send_video_codecs();
    const auto recv_video = device.recv_video_codecs();
    const auto send_audio = device.send_audio_codecs();
    const auto recv_audio = device.recv_audio_codecs();
    const auto sources = device.sources();
    const auto video = match.video();
    const auto audio = match.audio();
    auto it = device.match_receiver(peer).video().begin();
    device = Capabilities{};
    match = Candidates{};
    CHECK(device.match_receiver(peer).is_empty());
    check_range(send_video, sent_video);
    check_range(recv_video, received_video);
    check_range(send_audio, sent_audio);
    check_range(recv_audio, received_audio);
    check_range(sources, offered);
    check_range(video, sent_video);
    check_range(audio, sent_audio);
    check_range(copy.video(), sent_video);
    check_range(copy.audio(), sent_audio);

    // Both the temporary match and its range have already been destroyed.
    auto first = it;
    CHECK(*it == VideoCodec::H264);
    ++it;
    CHECK(*it == VideoCodec::AV1);
    CHECK(*first == VideoCodec::H264 && first != it);
    ++first;
    CHECK(first == it);
}

int main()
{
    test_conversions();
    test_updates();
    test_builder();
    test_enumeration();
    test_snapshots();
    puts("C++ API checks passed");
    return EXIT_SUCCESS;
}
