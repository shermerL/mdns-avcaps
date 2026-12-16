#include "mdns_avcaps.hpp"

#include <stdio.h>
#include <stdlib.h>

using namespace mdns_avcaps;

// The application tracks whether the latest complete record had a valid
// declaration. Keep the service visible even when its capabilities are unknown.
struct Peer {
    Capabilities caps;
    bool known = false;

    void update(const uint8_t* data, size_t length) {
        known = data != nullptr &&
                Capabilities::from_txt_value(data, length, caps) == Status::Ok;
        if (!known) {
            caps = Capabilities{};
        }
    }
};

int main()
{
    Capabilities camera;
    const Status status = Builder{}
        .add_source(Source::Camera)
        .add_source(Source::Mic)
        .add_send_video(VideoCodec::H264)
        .add_send_video(VideoCodec::AV1)
        .add_send_audio(AudioCodec::Opus)
        .build(camera);
    if (status != Status::Ok) {
        return EXIT_FAILURE;
    }

    const TxtValue value = camera.to_txt_value();
    printf("Camera caps=");
    for (uint8_t digit : value.bytes) {
        putchar(digit);
    }
    putchar('\n');

    // Pass only the value of the first matching TXT key, without a terminator.
    Peer display;
    static const uint8_t advertised[] = "000000010003000a";
    display.update(advertised, sizeof(advertised) - 1);
    if (!display.known) {
        return EXIT_FAILURE;
    }

    const Candidates forward = camera.match_receiver(display.caps);
    const Candidates reverse = display.caps.match_receiver(camera);
    if (!forward.has_video(VideoCodec::H264) || forward.has_video(VideoCodec::AV1) ||
        !forward.has_audio(AudioCodec::Opus) || !reverse.is_empty()) {
        return EXIT_FAILURE;
    }
    puts("Camera to display candidates are H264 and Opus.");
    puts("Display to camera has no common advertised codecs.");

    static const uint8_t direction_only[] = "0000000000000002";
    display.update(direction_only, sizeof(direction_only) - 1);
    if (!display.known || !display.caps.can_recv(Media::Video) ||
        !camera.match_receiver(display.caps).is_empty()) {
        return EXIT_FAILURE;
    }
    puts("The display now advertises video reception without naming a codec.");

    static const uint8_t malformed[] = "000000010003000x";
    display.update(malformed, sizeof(malformed) - 1);
    if (display.known || !display.caps.is_empty()) {
        return EXIT_FAILURE;
    }

    static const uint8_t zero[] = "0000000000000000";
    display.update(zero, sizeof(zero) - 1);
    if (!display.known || !display.caps.is_empty()) {
        return EXIT_FAILURE;
    }
    display.update(nullptr, 0);
    if (display.known) {
        return EXIT_FAILURE;
    }
    puts("Missing or invalid values leave capabilities unknown. A valid zero makes no claims.");
    return EXIT_SUCCESS;
}
