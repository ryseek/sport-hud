#pragma once
#include "session.hpp"

namespace sport {
// Only log on transitions, plus one progress sample per 30 seconds. Posting
// proves the local renderer is advancing, not that the HUD is still visible.
struct RecoveryLog {
    uint32_t last;
    bool seen;
    Intervention previous, producer;
    unsigned previousMissing;
    bool previousPosted;
    void sample(uint32_t now, Intervention why, Intervention external, int guidance, int gear, int parking,
                int rpm, bool posted, uint32_t guidanceAge) {
        unsigned missing = unsigned(guidance == Missing) | (unsigned(gear == Missing) << 1) |
                           (unsigned(parking == Missing) << 2);
        if (seen && previous == why && producer == external && previousMissing == missing &&
            previousPosted == posted && now - last < 30000)
            return;
        seen = true;
        last = now;
        previous = why;
        producer = external;
        previousMissing = missing;
        previousPosted = posted;
        printf("HUD_STATE t=%u block=%u external=%u guidance=%d gear=%d pdc=%d rpm=%d posted=%d "
               "guidance_age_ms=%u\n",
               now, unsigned(why), unsigned(external), guidance, gear, parking, rpm, int(posted),
               guidanceAge);
    }
};
} // namespace sport
