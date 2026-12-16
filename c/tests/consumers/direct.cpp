// The implementation is compiled separately as C. No C++ library is needed.
#include "mdns_avcaps.h"
#include "mdns_avcaps.h"

static_assert(sizeof(mdns_avcaps_status_t) == 1, "status must be one byte");
static_assert(sizeof(mdns_avcaps_audio_codec_t) == 1, "codec must be one byte");

int main()
{
    mdns_avcaps_t camera = mdns_avcaps_from_bits(0);
    if (mdns_avcaps_add_send_video(&camera, MDNS_AVCAPS_VIDEO_H264) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_audio(&camera, MDNS_AVCAPS_AUDIO_OPUS) != MDNS_AVCAPS_OK) {
        return 1;
    }

    const mdns_avcaps_txt_t txt = mdns_avcaps_to_txt_value(&camera);
    mdns_avcaps_t peer;
    if (mdns_avcaps_from_txt_value(txt.bytes, sizeof txt.bytes, &peer) != MDNS_AVCAPS_OK ||
        mdns_avcaps_bits(&peer) != 0x01000105u) {
        return 1;
    }

    const mdns_avcaps_t display = mdns_avcaps_from_bits(UINT64_C(0x10003000a));
    const auto forward = mdns_avcaps_match_receiver(&peer, &display);
    const auto reverse = mdns_avcaps_match_receiver(&display, &peer);
    if (!mdns_avcaps_candidates_has_video(forward, MDNS_AVCAPS_VIDEO_H264) ||
        !mdns_avcaps_candidates_has_audio(forward, MDNS_AVCAPS_AUDIO_OPUS) ||
        !mdns_avcaps_candidates_is_empty(reverse)) {
        return 1;
    }
    return 0;
}
