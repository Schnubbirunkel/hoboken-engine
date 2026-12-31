#include "machine.h"
void Vga::setMode(uint8_t m) {
    dirty = true; mode = m & 0x7f; if (!(m & 0x80)) memset(plane, 0, sizeof plane);
    chain4 = true; memset(crtc, 0, sizeof crtc); memset(gc, 0, sizeof gc); seq[2] = 15; seq[4] = 0x0e; gc[8] = 0xff; crtc[9] = 0x41; crtc[0x13] = 40;
    static const uint8_t ega[16][3] = {{0,0,0},{0,0,42},{0,42,0},{0,42,42},{42,0,0},{42,0,42},{42,21,0},{42,42,42},{21,21,21},{21,21,63},{21,63,21},{21,63,63},{63,21,21},{63,21,63},{63,63,21},{63,63,63}};
    memcpy(dac, ega, 48); for (int i = 0; i < 16; i++) memset(dac + 48 + i * 3, i * 63 / 15, 3);
}
uint8_t Vga::read(uint16_t o) {
    if (chain4) return plane[o & 3][o >> 2];
    for (int i = 0; i < 4; i++) latch[i] = plane[i][o];
    if (!(gc[5] & 8)) return latch[gc[4] & 3];
    uint8_t r = 0xff; for (int i = 0; i < 4; i++) if (gc[7] >> i & 1) r &= ~(latch[i] ^ (gc[2] >> i & 1 ? 0xff : 0)); return r;
}
void Vga::write(uint16_t o, uint8_t v) {
    dirty = true;
    if (chain4) { plane[o & 3][o >> 2] = v; return; }
    int wm = gc[5] & 3, rot = gc[3] & 7; uint8_t bm = gc[8]; if (wm == 0 || wm == 3) v = uint8_t(v >> rot | v << (8 - rot)); if (wm == 3) bm &= v;
    for (int i = 0; i < 4; i++) {
        if (!(seq[2] >> i & 1)) continue; uint8_t x;
        if (wm == 1) { plane[i][o] = latch[i]; continue; }
        if (wm == 0) x = gc[1] >> i & 1 ? (gc[0] >> i & 1 ? 0xff : 0) : v; else x = (wm == 2 ? v : gc[0]) >> i & 1 ? 0xff : 0;
        switch (gc[3] >> 3 & 3) { case 1: x &= latch[i]; break; case 2: x |= latch[i]; break; case 3: x ^= latch[i]; break; }
        plane[i][o] = (x & bm) | (latch[i] & ~bm);
    }
}
void Vga::render(uint32_t* px, int w, int h) const {
    uint32_t pal[256]; for (int i = 0; i < 256; i++) { auto c = [&](int k) { uint32_t v = dac[i * 3 + k] & 63; return v << 2 | v >> 4; }; pal[i] = 0xff000000u | c(0) << 16 | c(1) << 8 | c(2); }
    uint32_t start = crtc[0x0c] << 8 | crtc[0x0d]; int pitch = crtc[0x13] * 2; if (!pitch) pitch = 80;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[y * w + x] = pal[plane[x & 3][(start + y * pitch + (x >> 2)) & 0xffff]];
}
