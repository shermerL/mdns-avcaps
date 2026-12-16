#include "mdns_avcaps.hpp"

using namespace mdns_avcaps;

// Link a complete sender, receiver and traversal path without board startup.
extern "C" int wrapper(const uint8_t* input)
{
    Capabilities camera, display;
    if (Capabilities::from_txt_value(input, MDNS_AVCAPS_TXT_LENGTH, display) != Status::Ok) {
        return 0;
    }
    const auto status = Builder{}.add_source(Source::Camera)
                                 .add_send_video(VideoCodec::H264)
                                 .add_send_audio(AudioCodec::Opus)
                                 .build(camera);
    if (status != Status::Ok || !camera.can_send(Media::Video)) {
        return 0;
    }

    const auto codecs = camera.match_receiver(display);
    int result = camera.to_txt_value().bytes[0];
    for (auto video : codecs.video()) {
        result += static_cast<int>(video);
    }
    for (auto audio : codecs.audio()) {
        result += static_cast<int>(audio);
    }
    return result;
}
