#include "mdns_avcaps.h"

/* Entry points for link and size checks only. No board startup code. */
int baseline(void)
{
    return 0;
}

int codec(const uint8_t *input)
{
    mdns_avcaps_t caps;
    if (mdns_avcaps_from_txt_value(input, MDNS_AVCAPS_TXT_LENGTH, &caps) != MDNS_AVCAPS_OK) {
        return 0;
    }
    mdns_avcaps_txt_t value = mdns_avcaps_to_txt_value(&caps);
    return value.bytes[0];
}

int claims(const uint8_t *input, mdns_avcaps_t *caps)
{
    if (!codec(input)) {
        return 0;
    }
    *caps = mdns_avcaps_from_bits(0);
    if (mdns_avcaps_add_source(caps, MDNS_AVCAPS_SOURCE_CAMERA) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_video(caps, MDNS_AVCAPS_VIDEO_H264) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_audio(caps, MDNS_AVCAPS_AUDIO_OPUS) != MDNS_AVCAPS_OK) {
        return 0;
    }
    return mdns_avcaps_can_send(caps, MDNS_AVCAPS_MEDIA_VIDEO);
}

int matching(const uint8_t *input, const mdns_avcaps_t *peer)
{
    mdns_avcaps_t camera;
    if (!claims(input, &camera)) {
        return 0;
    }
    return !mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&camera, peer));
}
