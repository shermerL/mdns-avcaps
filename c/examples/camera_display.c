#include "mdns_avcaps.h"

#include <stdio.h>
#include <stdlib.h>

/* The application tracks whether the latest discovery update had a valid
 * value. A successful parse of sixteen ASCII zeros is still a known value. */
struct peer {
    mdns_avcaps_t caps;
    bool known;
};

static void update_peer(struct peer *peer, const uint8_t *data, size_t length)
{
    if (data == NULL ||
        mdns_avcaps_from_txt_value(data, length, &peer->caps) != MDNS_AVCAPS_OK) {
        /* A missing or malformed update invalidates the old declaration. */
        peer->known = false;
        peer->caps = (mdns_avcaps_t){0};
        return;
    }
    peer->known = true;
}

int main(void)
{
    mdns_avcaps_t camera = {0};
    if (mdns_avcaps_add_source(&camera, MDNS_AVCAPS_SOURCE_CAMERA) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_source(&camera, MDNS_AVCAPS_SOURCE_MIC) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_video(&camera, MDNS_AVCAPS_VIDEO_H264) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_video(&camera, MDNS_AVCAPS_VIDEO_AV1) != MDNS_AVCAPS_OK ||
        mdns_avcaps_add_send_audio(&camera, MDNS_AVCAPS_AUDIO_OPUS) != MDNS_AVCAPS_OK) {
        return EXIT_FAILURE;
    }

    mdns_avcaps_txt_t value = mdns_avcaps_to_txt_value(&camera);
    printf("Camera caps=%.*s\n", MDNS_AVCAPS_TXT_LENGTH, (const char *)value.bytes);

    struct peer display = {0};
    static const uint8_t advertised[] = "000000010003000a";
    update_peer(&display, advertised, sizeof(advertised) - 1);
    if (!display.known) {
        return EXIT_FAILURE;
    }

    mdns_avcaps_candidates_t forward = mdns_avcaps_match_receiver(&camera, &display.caps);
    mdns_avcaps_candidates_t reverse = mdns_avcaps_match_receiver(&display.caps, &camera);
    if (!mdns_avcaps_candidates_has_video(forward, MDNS_AVCAPS_VIDEO_H264) ||
        !mdns_avcaps_candidates_has_audio(forward, MDNS_AVCAPS_AUDIO_OPUS) ||
        !mdns_avcaps_candidates_is_empty(reverse)) {
        return EXIT_FAILURE;
    }
    puts("Camera to display candidates are H264 and Opus.");
    puts("Display to camera has no common advertised codecs.");

    static const uint8_t direction_only[] = "0000000000000002";
    update_peer(&display, direction_only, sizeof(direction_only) - 1);
    if (!display.known || !mdns_avcaps_can_recv(&display.caps, MDNS_AVCAPS_MEDIA_VIDEO) ||
        !mdns_avcaps_candidates_is_empty(mdns_avcaps_match_receiver(&camera, &display.caps))) {
        return EXIT_FAILURE;
    }
    puts("The display now advertises video reception without naming a codec.");

    static const uint8_t malformed[] = "000000010003000x";
    update_peer(&display, malformed, sizeof(malformed) - 1);
    if (display.known) {
        return EXIT_FAILURE;
    }

    static const uint8_t zero[] = "0000000000000000";
    update_peer(&display, zero, sizeof(zero) - 1);
    if (!display.known || !mdns_avcaps_is_empty(&display.caps)) {
        return EXIT_FAILURE;
    }
    update_peer(&display, NULL, 0);
    if (display.known) {
        return EXIT_FAILURE;
    }
    puts("Missing or invalid values leave capabilities unknown. A valid zero makes no claims.");
    return EXIT_SUCCESS;
}
