#include "mdns_avcaps.hpp"

using namespace mdns_avcaps;

Candidates camera_to(const Capabilities& display)
{
    Capabilities camera;
    const auto status = Builder{}.add_send_video(VideoCodec::H264)
                                 .add_send_audio(AudioCodec::Opus)
                                 .build(camera);
    return status == Status::Ok ? camera.match_receiver(display) : Candidates{};
}
