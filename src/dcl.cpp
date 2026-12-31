#include "dcl.h"
namespace {
struct Huff { uint16_t count[14] = {}; uint16_t sym[256] = {}; };
// Tables are run-length packed: low nibble = code length, high nibble = repeat-1.
Huff build(const uint8_t* rep, int n) {
    Huff h; uint8_t len[256]; int k = 0;
    for (int i = 0; i < n; i++) for (int r = (rep[i] >> 4) + 1; r--;) len[k++] = rep[i] & 15;
    for (int i = 0; i < k; i++) h.count[len[i]]++;
    uint16_t off[15] = {};
    for (int i = 1; i < 14; i++) off[i + 1 < 15 ? i + 1 : 14] = off[i] + h.count[i];
    for (int i = 0; i < k; i++) if (len[i]) h.sym[off[len[i]]++] = i;
    return h;
}
const uint8_t litRep[] = {11,124,8,7,28,7,188,13,76,4,10,8,12,10,12,10,8,23,8,9,7,6,7,8,7,6,55,8,23,24,12,11,7,9,11,12,6,7,22,5,7,24,6,11,9,6,7,22,7,11,38,7,9,8,25,11,8,11,9,12,8,12,5,38,5,38,5,11,7,5,6,21,6,10,53,8,7,24,10,27,44,253,253,253,252,252,252,13,12,45,12,45,12,61,12,45,44,173};
const uint8_t lenRep[] = {2,35,36,53,38,23};
const uint8_t dstRep[] = {2,20,53,230,247,151,248};
const int base[16] = {3,2,4,5,6,7,8,9,10,12,16,24,40,72,136,264};
const int extra[16] = {0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8};
struct Bits {
    const uint8_t* p; size_t n, i = 0; uint32_t buf = 0; int cnt = 0; bool bad = false;
    int get(int k) {
        while (cnt < k) { if (i >= n) { bad = true; return 0; } buf |= uint32_t(p[i++]) << cnt; cnt += 8; }
        int v = buf & ((1u << k) - 1); buf >>= k; cnt -= k; return v;
    }
    int sym(const Huff& h) {
        int code = 0, first = 0, idx = 0;
        for (int l = 1; l < 14; l++) {
            code |= get(1) ^ 1; if (bad) return 0;
            int c = h.count[l];
            if (code < first + c) return h.sym[idx + code - first];
            idx += c; first = (first + c) << 1; code <<= 1;
        }
        bad = true; return 0;
    }
};
}
bool dclExplode(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t* used) {
    static const Huff lit = build(litRep, sizeof litRep), len = build(lenRep, sizeof lenRep), dst = build(dstRep, sizeof dstRep);
    out.clear();
    Bits b{in, n};
    int mode = b.get(8), dict = b.get(8);
    if (b.bad || mode > 1 || dict < 4 || dict > 6) return false;
    while (!b.bad) {
        if (b.get(1)) {
            int s = b.sym(len), l = base[s] + b.get(extra[s]);
            if (l == 519) { if (used) *used = b.i; return !b.bad; }
            int k = l == 2 ? 2 : dict;
            size_t d = size_t(b.sym(dst)) << k; d += b.get(k) + 1;
            if (b.bad || d > out.size()) return false;
            for (size_t from = out.size() - d; l--;) out.push_back(out[from++]);
        } else out.push_back(uint8_t(mode ? b.sym(lit) : b.get(8)));
        if (out.size() > (64u << 20)) return false;
    }
    return false;
}
