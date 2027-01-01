#include "cpu.h"
static inline uint32_t mask(int z) { return z == 4 ? 0xffffffffu : (1u << (8 * z)) - 1; }
static inline uint32_t top(int z) { return 1u << (8 * z - 1); }
static inline int32_t sx(uint32_t v, int z) { return z == 1 ? int8_t(v) : z == 2 ? int16_t(v) : int32_t(v); }
static const struct Parity { uint8_t t[256]; Parity() { for (int i = 0; i < 256; i++) { int p = i ^ i >> 4; t[i] = (0x6996 >> (p & 15)) & 1 ? 0 : PF; } } } kPar;
uint32_t Cpu::rdSlow(uint16_t sg, uint32_t o, int z) { uint32_t v = 0; if (watch) for (int i = 0; i < z; i++) { uint32_t a = lin(sg, o + i); if (made[a] != round) needs[a] = round; }
    for (int i = 0; i < z; i++) v |= uint32_t(rb(lin(sg, o + i))) << (8 * i); return v; }
void Cpu::wrSlow(uint16_t sg, uint32_t o, uint32_t v, int z) {
    if (guarded) { for (int i = 0; i < z; i++) if (needs[lin(sg, o + i)] == round) disturbed = true; for (int i = 0; i < z; i++) wb(lin(sg, o + i), v >> (8 * i)); return; }
    if (watch) for (int i = 0; i < z; i++) made[lin(sg, o + i)] = round;
    // The overlay manager counts how often each part of the program is used; that alone does not keep a loop from being a waiting one.
    auto usage = [&] { const uint8_t* c = &mem[lin(s[CS], ip - 8)]; static const uint8_t st[] = {0x26, 0x89, 0x1E, 6, 0}; return o == 6 && z == 2 && !memcmp(c + 3, st, 5) && (c[0] == 0x43 || (c[1] == 0x8E && c[2] == 0xC2)); };
    if (watch && !usage()) for (int i = 0; i < z; i++) { uint32_t a = lin(sg, o + i); if ((a >> 16) == 0xA || log.size() > 4000) spoilt = true; else log.push_back({a, mem[a]}); }
    for (int i = 0; i < z; i++) wb(lin(sg, o + i), v >> (8 * i)); }
HOT void Cpu::szp(uint32_t v, int z) { v &= mask(z); fl = (fl & ~uint32_t(ZF | SF | PF)) | (v ? 0 : ZF) | (v >> (8 * z - 1)) << 7 | kPar.t[v & 255]; }
HOT void Cpu::modrm() {
    uint8_t m = fetch(1); mod = m >> 6; reg = (m >> 3) & 7; rm = m & 7; if (mod == 3) return;
    int sg = DS;
    if (a32) {
        int bs = rm; uint32_t o = 0;
        if (rm == 4) { uint8_t q = fetch(1); int ix = (q >> 3) & 7; bs = q & 7; if (ix != 4) o = r[ix] << (q >> 6); }
        if (bs == 5 && mod == 0) o += fetch(4); else { o += r[bs]; if (bs == 4 || bs == 5) sg = SS; }
        if (mod == 1) o += int8_t(fetch(1)); else if (mod == 2) o += fetch(4);
        eo = o;
    } else {
        uint16_t o = 0;
        switch (rm) {
        case 0: o = w(BX) + w(SI); break; case 1: o = w(BX) + w(DI); break;
        case 2: o = w(BP) + w(SI); sg = SS; break; case 3: o = w(BP) + w(DI); sg = SS; break;
        case 4: o = w(SI); break; case 5: o = w(DI); break;
        case 6: if (mod) { o = w(BP); sg = SS; } else o = fetch(2); break;
        case 7: o = w(BX); break;
        }
        if (mod == 1) o += int8_t(fetch(1)); else if (mod == 2) o += fetch(2);
        eo = o;
    }
    es_ = s[segov >= 0 ? segov : sg];
}
template <int K, int Z> HOT uint32_t Cpu::aluT(uint32_t a, uint32_t b) { // K: add or adc sbb and sub xor cmp
    constexpr uint32_t m = Z == 4 ? 0xffffffffu : (1u << (8 * (Z & 3))) - 1; constexpr int hi = 8 * Z - 1; a &= m; b &= m; uint32_t res, x;
    if (K == 0 || K == 2) { uint64_t q = uint64_t(a) + b + (K == 2 ? fl & CF : 0); res = uint32_t(q) & m; x = uint32_t(q >> (8 * Z)) & 1; x |= ((a ^ res) & (b ^ res)) >> hi << 11 | ((a ^ b ^ res) & 16); }
    else if (K == 3 || K == 5 || K == 7) { uint64_t q = uint64_t(a) - b - (K == 3 ? fl & CF : 0); res = uint32_t(q) & m; x = uint32_t(q >> 63); x |= ((a ^ b) & (a ^ res)) >> hi << 11 | ((a ^ b ^ res) & 16); }
    else { res = K == 1 ? a | b : K == 4 ? a & b : a ^ b; x = 0; }
    fl = (fl & ~uint32_t(CF | OF | AF | ZF | SF | PF)) | x | (res ? 0 : ZF) | res >> hi << 7 | kPar.t[res & 255]; return res;
}
uint32_t Cpu::alu(int op, uint32_t a, uint32_t b, int z) {
#define K(n) case n: return z == 2 ? aluT<n, 2>(a, b) : z == 1 ? aluT<n, 1>(a, b) : aluT<n, 4>(a, b);
    switch (op) { K(0) K(1) K(2) K(3) K(4) K(5) K(6) default: K(7) }
#undef K
}
template <int Z> HOT uint32_t Cpu::incdecT(uint32_t v, bool d) { uint32_t c = fl & CF; v = d ? aluT<5, Z>(v, 1) : aluT<0, Z>(v, 1); fl = (fl & ~uint32_t(CF)) | c; return v; }
uint32_t Cpu::incdec(uint32_t v, bool d, int z) { return z == 2 ? incdecT<2>(v, d) : z == 1 ? incdecT<1>(v, d) : incdecT<4>(v, d); }
template <int K, int OZ> HOT void Cpu::aluOp(int form) {
    uint32_t v;
    switch (form) {
    case 0: modrm(); v = aluT<K, 1>(gete(1), getr(reg, 1)); if (K != 7) sete(v, 1); break;
    case 1: modrm(); v = aluT<K, OZ>(gete(OZ), getr(reg, OZ)); if (K != 7) sete(v, OZ); break;
    case 2: modrm(); v = aluT<K, 1>(getr(reg, 1), gete(1)); if (K != 7) setr(reg, v, 1); break;
    case 3: modrm(); v = aluT<K, OZ>(getr(reg, OZ), gete(OZ)); if (K != 7) setr(reg, v, OZ); break;
    case 4: v = aluT<K, 1>(b(0), fetch(1)); if (K != 7) b(0) = uint8_t(v); break;
    default: v = aluT<K, OZ>(getr(AX, OZ), fetch(OZ)); if (K != 7) setr(AX, v, OZ); break;
    }
}
uint32_t Cpu::shift(int op, uint32_t v, int n, int z) {
    n &= 31; if (!n) return v; uint32_t m = mask(z), t = top(z); v &= m; uint32_t o = v;
    if (op >= 4) { // plain shifts need no loop
        bool cf; if (op == 5) { o = v >> (n - 1); cf = o & 1; v = o >> 1; } else if (op == 7) { int32_t q = sx(v, z) >> (n - 1); o = uint32_t(q) & m; cf = q & 1; v = uint32_t(q >> 1) & m; } else { uint64_t q = uint64_t(v) << n; cf = q >> (8 * z) & 1; o = uint32_t(q >> 1) & m; v = uint32_t(q) & m; }
        f(CF, cf); f(OF, (o ^ v) & t); szp(v, z); return v;
    }
    for (int i = 0; i < n; i++) {
        uint32_t c = fl & CF, hi = v & t ? 1 : 0, lo = v & 1; o = v;
        switch (op) {
        case 0: v = (v << 1) | hi; f(CF, hi); break; case 1: v = (v >> 1) | (lo ? t : 0); f(CF, lo); break;
        case 2: v = (v << 1) | c; f(CF, hi); break;  case 3: v = (v >> 1) | (c ? t : 0); f(CF, lo); break;
        case 4: case 6: v <<= 1; f(CF, hi); break;   case 5: v >>= 1; f(CF, lo); break;
        case 7: v = (v >> 1) | (hi ? t : 0); f(CF, lo); break;
        }
        v &= m;
    }
    f(OF, (o ^ v) & t); if (op >= 4) szp(v, z); return v;
}
HOT bool Cpu::cond(int c) {
    bool q = false;
    switch (c >> 1) {
    case 0: q = fl & OF; break; case 1: q = fl & CF; break; case 2: q = fl & ZF; break; case 3: q = fl & (CF | ZF); break;
    case 4: q = fl & SF; break; case 5: q = fl & PF; break; case 6: q = !(fl & SF) != !(fl & OF); break;
    case 7: q = (fl & ZF) || (!(fl & SF) != !(fl & OF)); break;
    }
    return q != bool(c & 1);
}
void Cpu::str(uint8_t op) {
    int z = op & 1 ? opz : 1, d = fl & DF ? -z : z; uint16_t sg = s[segov >= 0 ? segov : DS]; op &= 0xfe;
    if (op == 0xAE && rep && frames && !memcmp(&mem[lin(s[CS], ip)], "\xF7\xD1\x2B\xF9", 4)) bus->copying();
    uint32_t n = rep ? (a32 ? r[CX] : w(CX)) : 1;
    if (rep && n && d > 0 && (op == 0xA4 || op == 0xAA)) { // whole blocks in ordinary memory
        uint64_t len = uint64_t(n) * z; uint32_t di = w(DI), si = w(SI), to = (uint32_t(s[ES]) << 4) + di, from = (uint32_t(sg) << 4) + si;
        if (di + len <= 0x10000 && to + len <= wrTop && (op == 0xAA || (si + len <= 0x10000 && from + len <= 0x9FFF0 && (to <= from || to >= from + len)))) {
            uint8_t* p = &mem[to]; if (op == 0xA4) { memmove(p, &mem[from], size_t(len)); w(SI) += uint16_t(len); } else if (z == 1) memset(p, b(0), size_t(len)); else for (uint64_t i = 0; i < len; i += z) memcpy(p + i, &r[AX], z);
            w(DI) += uint16_t(len); cycles += uint64_t(n) * cost; if (a32) r[CX] = 0; else w(CX) = 0; return;
        }
    }
    while (n) {
        switch (op) {
        case 0x6C: wr(s[ES], w(DI), bus->in(w(DX), z), z); w(DI) += d; break;
        case 0x6E: bus->out(w(DX), rd(sg, w(SI), z), z); w(SI) += d; break;
        case 0xA4: wr(s[ES], w(DI), rd(sg, w(SI), z), z); w(SI) += d; w(DI) += d; break;
        case 0xAA: wr(s[ES], w(DI), r[AX], z); w(DI) += d; break;
        case 0xAC: setr(AX, rd(sg, w(SI), z), z); w(SI) += d; break;
        case 0xA6: { uint32_t x = rd(sg, w(SI), z); alu(7, x, rd(s[ES], w(DI), z), z); w(SI) += d; w(DI) += d; break; }
        case 0xAE: alu(7, r[AX], rd(s[ES], w(DI), z), z); w(DI) += d; break;
        }
        n--; if (!rep) return; cycles += cost;
        if ((op == 0xA6 || op == 0xAE) && bool(fl & ZF) != (rep == 1)) break;
    }
    if (a32) r[CX] = n; else w(CX) = n;
}
void Cpu::grp3(int z) {
    modrm(); uint32_t v = gete(z), m = mask(z);
    switch (reg) {
    case 0: case 1: alu(4, v, fetch(z), z); break;
    case 2: sete(~v, z); break;
    case 3: sete(alu(5, 0, v, z), z); break;
    case 4: case 5: {
        uint64_t p; bool o;
        if (reg == 4) { p = uint64_t(getr(AX, z)) * v; o = p >> (8 * z); }
        else { int64_t q = int64_t(sx(getr(AX, z), z)) * sx(v, z); p = q; o = q != sx(uint32_t(q) & m, z); }
        if (z == 1) w(AX) = p; else { setr(AX, p, z); setr(DX, p >> (8 * z), z); }
        f(CF, o); f(OF, o); break; }
    case 6: case 7: {
        uint64_t n = z == 1 ? w(AX) : z == 2 ? (uint32_t(w(DX)) << 16 | w(AX)) : (uint64_t(r[DX]) << 32 | r[AX]), q, e; bool bad = !v;
        if (!bad) {
            if (reg == 6) { q = n / v; e = n % v; bad = q > m; }
            else { int64_t a = z == 1 ? int16_t(n) : z == 2 ? int32_t(n) : int64_t(n), d = sx(v, z); if (d == -1) { q = -uint64_t(a); e = 0; } else { q = a / d; e = a % d; } bad = int64_t(q) != sx(uint32_t(q) & m, z); }
        }
        if (bad) { interrupt(0); break; }
        if (z == 1) { b(0) = q; b(4) = e; } else { setr(AX, q, z); setr(DX, e, z); }
        break; }
    }
}
void Cpu::op0f() {
    uint8_t op = fetch(1);
    if ((op & 0xf0) == 0x80) { int32_t d = sx(fetch(opz), opz); if (cond(op & 15)) ip += d; return; }
    if ((op & 0xf0) == 0x90) { modrm(); sete(cond(op & 15), 1); return; }
    auto bt = [&](int k, uint32_t n) { uint32_t v = gete(opz), t = 1u << (n & (opz * 8 - 1)); f(CF, v & t); if (k == 1) sete(v | t, opz); else if (k == 2) sete(v & ~t, opz); else if (k == 3) sete(v ^ t, opz); };
    auto dsh = [&](bool left, int n) {
        n &= 31; if (!n) return; int B = opz * 8; uint64_t a = gete(opz), g = getr(reg, opz), v;
        if (left) { v = ((a << B) | g) << n; f(CF, (v >> (2 * B < 64 ? 2 * B : 0)) & 1); if (B == 32) f(CF, (a >> (32 - n)) & 1); v >>= B; } else { v = (g << B) | a; f(CF, (v >> (n - 1)) & 1); v >>= n; }
        szp(v, opz); sete(v, opz); };
    switch (op) {
    case 0xA0: push(s[FS], opz); break; case 0xA1: s[FS] = pop(opz); break;
    case 0xA8: push(s[GS], opz); break; case 0xA9: s[GS] = pop(opz); break;
    case 0xA3: case 0xAB: case 0xB3: case 0xBB: { modrm(); uint32_t n = getr(reg, opz); if (mod != 3) eo += (sx(n, opz) >> (opz == 2 ? 4 : 5)) * opz; bt((op >> 3) & 3, n); break; }
    case 0xBA: { modrm(); int k = reg & 3; uint32_t n = fetch(1); bt(k, n); break; }
    case 0xA4: { modrm(); dsh(true, fetch(1)); break; } case 0xA5: modrm(); dsh(true, b(1)); break;
    case 0xAC: { modrm(); dsh(false, fetch(1)); break; } case 0xAD: modrm(); dsh(false, b(1)); break;
    case 0xAF: { modrm(); int64_t p = int64_t(sx(getr(reg, opz), opz)) * sx(gete(opz), opz); setr(reg, p, opz); bool o = p != sx(uint32_t(p) & mask(opz), opz); f(CF, o); f(OF, o); break; }
    case 0xB2: case 0xB4: case 0xB5: modrm(); setr(reg, rd(es_, eo, opz), opz); s[op == 0xB2 ? SS : op == 0xB4 ? FS : GS] = rd(es_, eo + opz, 2); break;
    case 0xB6: modrm(); setr(reg, gete(1), opz); break; case 0xB7: modrm(); setr(reg, gete(2), opz); break;
    case 0xBE: modrm(); setr(reg, sx(gete(1), 1), opz); break; case 0xBF: modrm(); setr(reg, sx(gete(2), 2), opz); break;
    case 0xBC: case 0xBD: { modrm(); uint32_t v = gete(opz); f(ZF, !v); if (v) { int i = op == 0xBC ? 0 : opz * 8 - 1; while (!(v >> i & 1)) i += op == 0xBC ? 1 : -1; setr(reg, i, opz); } break; }
    default: fault = "0F opcode"; faultOp = op;
    }
}
// kind of first byte: 0 = instruction, otherwise a prefix
static const struct Prefix { uint8_t t[256] = {}; Prefix() { for (int i : {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3}) t[i] = 1; } } kPre;
template <int OZ> void Cpu::exec(uint8_t op, uint16_t ip0) {
    constexpr int opz = OZ; const int z = op & 1 ? OZ : 1;
    switch (op) {
#define A(k) case k * 8: aluOp<k, OZ>(0); break; case k * 8 + 1: aluOp<k, OZ>(1); break; case k * 8 + 2: aluOp<k, OZ>(2); break; case k * 8 + 3: aluOp<k, OZ>(3); break; case k * 8 + 4: aluOp<k, OZ>(4); break; case k * 8 + 5: aluOp<k, OZ>(5); break;
    A(0) A(1) A(2) A(3) A(4) A(5) A(6) A(7)
#undef A
#define E8(n) case n: case n + 1: case n + 2: case n + 3: case n + 4: case n + 5: case n + 6: case n + 7
    E8(0x40): setr(op & 7, incdecT<OZ>(getr(op & 7, OZ), false), OZ); break;
    E8(0x48): setr(op & 7, incdecT<OZ>(getr(op & 7, OZ), true), OZ); break;
    E8(0x50): push(getr(op & 7, OZ), OZ); break;
    E8(0x58): { uint32_t v = pop(OZ); setr(op & 7, v, OZ); break; }
    E8(0x70): E8(0x78): { int8_t d = int8_t(fetch(1)); if (cond(op & 15)) ip += d; break; }
    E8(0x90): { uint32_t v = getr(AX, OZ); setr(AX, getr(op & 7, OZ), OZ); setr(op & 7, v, OZ); break; }
    E8(0xB0): b(op & 7) = uint8_t(fetch(1)); break;
    E8(0xB8): setr(op & 7, fetch(OZ), OZ); break;
#undef E8
    case 0x06: case 0x0E: case 0x16: case 0x1E: push(s[op >> 3], opz); break;
    case 0x07: case 0x17: case 0x1F: s[op >> 3] = pop(opz); break;
    case 0x0F: op0f(); break;
    case 0x27: case 0x2F: { uint8_t a = b(0); bool c = fl & CF, h = (a & 15) > 9 || (fl & AF), g = a > 0x99 || c; int d = (h ? 6 : 0) + (g ? 0x60 : 0); b(0) = op == 0x27 ? a + d : a - d; f(AF, h); f(CF, g); szp(b(0), 1); break; }
    case 0x37: case 0x3F: { bool h = (b(0) & 15) > 9 || (fl & AF); if (h) { if (op == 0x37) w(AX) += 0x106; else w(AX) -= 0x106; } f(AF, h); f(CF, h); b(0) &= 15; break; }
    case 0x60: { uint32_t sp = r[SP]; for (int i = 0; i < 8; i++) push(i == 4 ? sp : r[i], opz); break; }
    case 0x61: for (int i = 7; i >= 0; i--) { uint32_t v = pop(opz); if (i != 4) setr(i, v, opz); } break;
    case 0x68: push(fetch(opz), opz); break; case 0x6A: push(int8_t(fetch(1)), opz); break;
    case 0x69: case 0x6B: { modrm(); int32_t a = sx(gete(opz), opz), i = op == 0x69 ? sx(fetch(opz), opz) : int8_t(fetch(1)); int64_t p = int64_t(a) * i; setr(reg, p, opz); bool o = p != sx(uint32_t(p) & mask(opz), opz); f(CF, o); f(OF, o); break; }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F: case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF: str(op); break;
    case 0x80: case 0x81: case 0x82: case 0x83: { modrm(); int q = op == 0x82 ? 1 : z; uint32_t i = op == 0x81 ? fetch(q) : uint32_t(int8_t(fetch(1))); int k = reg; uint32_t v = alu(k, gete(q), i, q); if (k != 7) sete(v, q); break; }
    case 0x84: modrm(); aluT<4, 1>(gete(1), getr(reg, 1)); break; case 0x85: modrm(); aluT<4, OZ>(gete(OZ), getr(reg, OZ)); break;
    case 0x86: case 0x87: { modrm(); uint32_t v = gete(z); sete(getr(reg, z), z); setr(reg, v, z); break; }
    case 0x88: modrm(); sete(getr(reg, 1), 1); break; case 0x89: modrm(); sete(getr(reg, OZ), OZ); break;
    case 0x8A: modrm(); setr(reg, gete(1), 1); break;
    case 0x8B: modrm(); setr(reg, gete(OZ), OZ); if (frames && mod == 3 && reg == BP && rm == SP) bus->frame(); break;
    case 0x8C: modrm(); sete(s[reg % 6], mod == 3 ? opz : 2); break;
    case 0x8D: modrm(); setr(reg, eo, opz); break;
    case 0x8E: modrm(); s[reg % 6] = gete(2); break;
    case 0x8F: { uint32_t v = pop(opz); modrm(); sete(v, opz); break; }
    case 0x98: if (opz == 2) w(AX) = int8_t(b(0)); else r[AX] = int16_t(w(AX)); break;
    case 0x99: setr(DX, sx(getr(AX, opz), opz) < 0 ? ~0u : 0, opz); break;
    case 0x9A: { uint32_t o = fetch(opz); uint16_t g = fetch(2); push(s[CS], opz); push(ip, opz); s[CS] = g; ip = o; break; }
    case 0x9B: break;
    case 0x9C: push(fl | 2, opz); break;
    case 0x9D: fl = (pop(opz) & 0x7fd5) | 2; break;
    case 0x9E: fl = (fl & ~0xd5u) | (b(4) & 0xd5) | 2; break; case 0x9F: b(4) = fl; break;
    case 0xA0: case 0xA1: case 0xA2: case 0xA3: { uint32_t o = fetch(a32 ? 4 : 2); uint16_t g = s[segov >= 0 ? segov : DS]; if (op < 0xA2) setr(AX, rd(g, o, z), z); else wr(g, o, r[AX], z); break; }
    case 0xA8: case 0xA9: alu(4, r[AX], fetch(z), z); break;
    case 0xC0: case 0xC1: { modrm(); int k = reg; uint32_t v = gete(z); sete(shift(k, v, fetch(1), z), z); break; }
    case 0xD0: case 0xD1: modrm(); sete(shift(reg, gete(z), 1, z), z); break;
    case 0xD2: case 0xD3: modrm(); sete(shift(reg, gete(z), b(1), z), z); break;
    case 0xC2: { uint16_t n = fetch(2); ip = pop(opz); w(SP) += n; break; } case 0xC3: ip = pop(opz); break;
    case 0xC4: case 0xC5: { modrm(); uint32_t v = rd(es_, eo, opz); s[op == 0xC4 ? ES : DS] = rd(es_, eo + opz, 2); setr(reg, v, opz); break; }
    case 0xC6: modrm(); sete(fetch(1), 1); break; case 0xC7: modrm(); sete(fetch(OZ), OZ); break;
    case 0xC8: { uint16_t n = fetch(2); int l = fetch(1) & 31; push(w(BP)); uint16_t fp = w(SP); for (int i = 1; i < l; i++) { w(BP) -= 2; push(rd(s[SS], w(BP), 2)); } if (l) push(fp); w(BP) = fp; w(SP) -= n; break; }
    case 0xC9: w(SP) = w(BP); setr(BP, pop(opz), opz); break;
    case 0xCA: { uint16_t n = fetch(2); ip = pop(opz); s[CS] = pop(opz); w(SP) += n; break; } case 0xCB: ip = pop(opz); s[CS] = pop(opz); break;
    case 0xCC: interrupt(3); break; case 0xCD: interrupt(fetch(1)); break; case 0xCE: if (fl & OF) interrupt(4); break;
    case 0xCF: ip = pop(opz); s[CS] = pop(opz); fl = (pop(opz) & 0x7fd5) | 2; break;
    case 0xD4: { uint8_t n = fetch(1); if (!n) { interrupt(0); break; } uint8_t a = b(0); b(4) = a / n; b(0) = a % n; szp(b(0), 1); break; }
    case 0xD5: { uint8_t n = fetch(1); b(0) += b(4) * n; b(4) = 0; szp(b(0), 1); break; }
    case 0xD6: b(0) = fl & CF ? 255 : 0; break;
    case 0xD7: b(0) = rd(s[segov >= 0 ? segov : DS], w(BX) + b(0), 1); break;
    case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF: modrm(); break; // no FPU present
    case 0xE0: case 0xE1: case 0xE2: { int8_t d = fetch(1); if (--w(CX) && (op == 0xE2 || bool(fl & ZF) == (op == 0xE1))) ip += d; break; }
    case 0xE3: { int8_t d = fetch(1); if (!w(CX)) ip += d; break; }
    case 0xE4: case 0xE5: { uint8_t p = fetch(1); setr(AX, bus->in(p, z), z); break; } case 0xE6: case 0xE7: bus->out(fetch(1), getr(AX, z), z); break;
    case 0xEC: case 0xED: setr(AX, bus->in(w(DX), z), z); break; case 0xEE: case 0xEF: bus->out(w(DX), getr(AX, z), z); break;
    case 0xE8: { int32_t d = sx(fetch(opz), opz); push(ip, opz); ip += d; break; }
    case 0xE9: { int32_t d = sx(fetch(opz), opz); ip += d; break; }
    case 0xEA: { uint32_t o = fetch(opz); s[CS] = fetch(2); ip = o; break; }
    case 0xEB: { int8_t d = fetch(1); ip += d; break; }
    case 0xF1: if (!bus->hle(fetch(1))) { ip = ip0; halted = true; fl |= IF; } break;
    case 0xF4: halted = true; break;
    case 0xF5: fl ^= CF; break; case 0xF6: grp3(1); break; case 0xF7: grp3(opz); break;
    case 0xF8: fl &= ~CF; break; case 0xF9: fl |= CF; break; case 0xFA: fl &= ~IF; break; case 0xFB: fl |= IF; break; case 0xFC: fl &= ~DF; break; case 0xFD: fl |= DF; break;
    case 0xFE: case 0xFF: {
        modrm(); if (reg < 2) { sete(incdec(gete(z), reg, z), z); break; }
        uint32_t v = gete(opz);
        switch (reg) {
        case 2: push(ip, opz); ip = v; break; case 4: ip = v; break;
        case 3: case 5: { uint16_t g = rd(es_, eo + opz, 2); if (reg == 3) { push(s[CS], opz); push(ip, opz); } s[CS] = g; ip = v; break; }
        case 6: push(v, opz); break; default: fault = "FF /7"; }
        break; }
    default: fault = "opcode"; faultOp = op; ip = ip0;
    }
}
HOT void Cpu::one() {
    cycles += cost; segov = -1; rep = 0; a32 = false; opz = 2; uint16_t ip0 = ip; uint8_t op = uint8_t(fetch(1));
    while (kPre.t[op]) {
        switch (op) { case 0x26: segov = ES; break; case 0x2E: segov = CS; break; case 0x36: segov = SS; break; case 0x3E: segov = DS; break; case 0x64: segov = FS; break; case 0x65: segov = GS; break; case 0x66: opz = 4; break; case 0x67: a32 = true; break; case 0xF2: rep = 2; break; case 0xF3: rep = 1; break; }
        op = uint8_t(fetch(1));
    }
    if (opz == 2) exec<2>(op, ip0); else exec<4>(op, ip0);
}
void Cpu::step() { one(); }
int Cpu::burst(int n, const uint8_t& irr, const uint16_t& pend, const bool& done) {
    int i = 0; do { one(); i++; } while (i < n && !halted && !fault && !done && !((irr | pend) && (fl & IF))); return i;
}
bool Cpu::waiting(int n, uint64_t until, const uint8_t& irr, const uint16_t& pend, const bool& done) {
    auto &r0 = restR; auto &s0 = restS; uint16_t& ip0 = restIp; uint32_t& fl0 = restFl; if (needs.empty()) { needs.resize(0x100000); made.resize(0x100000); } guarded = false;
    int next = 1, span = 1; bool found = false; watch = true; wrTop = rdTop = 0; log.clear();
    auto keep = [&] { memcpy(r0, r, sizeof r); memcpy(s0, s, sizeof s); ip0 = ip; fl0 = fl; log.clear(); spoilt = false; round++; }; keep();
    for (int i = 0; i < n && cycles < until;) {
        one(); i++; if (halted || fault || done || ((irr | pend) && (fl & IF))) break;
        if (spoilt) { keep(); next = i + 1; span = 1; continue; }
        if (ip == ip0 && fl == fl0 && !memcmp(r0, r, sizeof r) && !memcmp(s0, s, sizeof s)) {
            bool same = true; for (size_t k = 0; same && k < log.size(); k++) if (mem[log[k].first] != log[k].second) { size_t j = 0; while (log[j].first != log[k].first) j++; same = mem[log[k].first] == log[j].second; }
            if (same) { found = true; break; }
        }
        if (i == next) { keep(); next += span *= 2; }
    }
    watch = false; wrTop = rdTop = 0x9FFF0; return found;
}
