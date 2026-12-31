#pragma once
#include <cstdint>
#include <vector>
// EPX/Scale2x edge smoothing, applied n times (factor 2^n).
inline void epx(const std::vector<uint32_t>& in, int w, int h, std::vector<uint32_t>& out) {
    out.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        auto at = [&](int a, int b) { a = a < 0 ? 0 : a >= w ? w - 1 : a; b = b < 0 ? 0 : b >= h ? h - 1 : b; return in[size_t(b) * w + a]; };
        uint32_t p = at(x, y), a = at(x, y - 1), b = at(x + 1, y), c = at(x - 1, y), d = at(x, y + 1), *o = &out[size_t(y) * 2 * w * 2 + x * 2];
        bool on = a != d && c != b;
        o[0] = on && c == a ? a : p; o[1] = on && a == b ? b : p; o[w * 2] = on && d == c ? c : p; o[w * 2 + 1] = on && b == d ? d : p;
    }
}
