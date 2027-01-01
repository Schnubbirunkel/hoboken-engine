#pragma once
#include <cstdint>
// Turns held directions (1 up, 2 down, 4 left, 8 right) into the game's movement keys. Two directions together are a diagonal,
// so the first key waits a moment for a second one. Both functions return the scan code to type, or 0.
struct Steps {
    int wait, first, repeat;                             // ms: for a second direction, until the first repetition, between repetitions
    int dir = 0; uint64_t at = 0; bool sent = true, longer = false;
    Steps(int w, int f, int r) : wait(w), first(f), repeat(r) {}
    static uint8_t key(int d) { static const uint8_t k[16] = {0, 0x48, 0x50, 0, 0x4B, 0x47, 0x4F, 0, 0x4D, 0x49, 0x51, 0, 0, 0, 0, 0}; return k[d & 15]; }
    uint8_t change(int d, uint64_t now) {
        if (d == dir) return 0; uint8_t out = 0;
        if ((d & dir) == d) { if (!sent) out = key(dir); sent = longer = true; at = now + 150; } // released: nobody lets go of two keys at exactly the same time
        else if (!dir) { sent = longer = false; at = now + uint64_t(wait); } else { longer = sent; sent = false; at = now; }
        dir = d; return out;
    }
    uint8_t tick(uint64_t now, bool ready = true) { // ready = the game has taken the previous key
        if (!dir || now < at || (sent && !ready)) return 0;
        at = now + uint64_t(sent || longer ? repeat : first); sent = true; return key(dir);
    }
};
