#include "mdns_avcaps.h"

/* Force a reference to the static archive from a shared-library host. */
uint64_t normalize_claim(uint64_t bits)
{
    mdns_avcaps_t value = mdns_avcaps_from_bits(bits);
    return mdns_avcaps_bits(&value);
}
