#include "mdns_avcaps.hpp"
#include "mdns_avcaps.hpp"

using namespace mdns_avcaps;

// Exercise the same header and value types across two translation units.
Candidates camera_to(const Capabilities& display);

int main()
{
    const auto display = Capabilities::from_bits(UINT64_C(0x10003000a));
    const auto codecs = camera_to(display);
    return codecs.has_video(VideoCodec::H264) && codecs.has_audio(AudioCodec::Opus) ? 0 : 1;
}
