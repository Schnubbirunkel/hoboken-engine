#include "cpu.h"
static inline uint32_t mask(int z) { return z == 4 ? 0xffffffffu : (1u << (8 * z)) - 1; }
static inline uint32_t top(int z) { return 1u << (8 * z - 1); }
static inline int32_t sx(uint32_t v, int z) { return z == 1 ? int8_t(v) : z == 2 ? int16_t(v) : int32_t(v); }
void Cpu::szp(uint32_t v, int z) { v &= mask(z); f(ZF, !v); f(SF, v & top(z)); uint8_t p = v; p ^= p >> 4; f(PF, !((0x6996 >> (p & 15)) & 1)); }
void Cpu::modrm() {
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
uint32_t Cpu::alu(int op, uint32_t a, uint32_t b, int z) {
    uint32_t m = mask(z), t = top(z), res; a &= m; b &= m;
    switch (op) {
    case 0: case 2: { uint64_t c = op == 2 ? fl & CF : 0, q = uint64_t(a) + b + c; res = q & m; f(CF, q > m); f(OF, (a ^ res) & (b ^ res) & t); f(AF, (a ^ b ^ res) & 16); break; }
    case 3: case 5: case 7: { uint64_t c = op == 3 ? fl & CF : 0; res = uint32_t(a - b - c) & m; f(CF, uint64_t(a) < uint64_t(b) + c); f(OF, (a ^ b) & (a ^ res) & t); f(AF, (a ^ b ^ res) & 16); break; }
    default: res = op == 1 ? a | b : op == 4 ? a & b : a ^ b; fl &= ~(CF | OF | AF);
    }
    szp(res, z); return res;
}
uint32_t Cpu::incdec(uint32_t v, bool d, int z) { uint32_t c = fl & CF; v = alu(d ? 5 : 0, v, 1, z); fl = (fl & ~CF) | c; return v; }
uint32_t Cpu::shift(int op, uint32_t v, int n, int z) {
    n &= 31; if (!n) return v; uint32_t m = mask(z), t = top(z); v &= m; uint32_t o = v;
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
bool Cpu::cond(int c) {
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
        n--; if (!rep) return; cycles++;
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
void Cpu::step() {
    cycles++; opz = 2; a32 = false; segov = -1; rep = 0; uint16_t ip0 = ip; uint8_t op;
    for (;;) {
        op = fetch(1);
        if (op == 0x26) segov = ES; else if (op == 0x2E) segov = CS; else if (op == 0x36) segov = SS; else if (op == 0x3E) segov = DS;
        else if (op == 0x64) segov = FS; else if (op == 0x65) segov = GS; else if (op == 0x66) opz = 4; else if (op == 0x67) a32 = true;
        else if (op == 0xF0) {} else if (op == 0xF2) rep = 2; else if (op == 0xF3) rep = 1; else break;
    }
    const int z = op & 1 ? opz : 1;
    if (op < 0x40 && (op & 7) < 6) {
        int k = op >> 3; uint32_t v;
        switch (op & 7) {
        case 0: case 1: modrm(); v = alu(k, gete(z), getr(reg, z), z); if (k != 7) sete(v, z); return;
        case 2: case 3: modrm(); v = alu(k, getr(reg, z), gete(z), z); if (k != 7) setr(reg, v, z); return;
        default: v = alu(k, getr(AX, z), fetch(z), z); if (k != 7) setr(AX, v, z); return;
        }
    }
    switch (op) {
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
    case 0x84: case 0x85: modrm(); alu(4, gete(z), getr(reg, z), z); break;
    case 0x86: case 0x87: { modrm(); uint32_t v = gete(z); sete(getr(reg, z), z); setr(reg, v, z); break; }
    case 0x88: case 0x89: modrm(); sete(getr(reg, z), z); break;
    case 0x8A: case 0x8B: modrm(); setr(reg, gete(z), z); if (frames && op == 0x8B && mod == 3 && reg == BP && rm == SP) bus->frame(); break;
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
    case 0xC6: case 0xC7: modrm(); sete(fetch(z), z); break;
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
    default:
        if (op >= 0x40 && op < 0x50) setr(op & 7, incdec(getr(op & 7, opz), op & 8, opz), opz);
        else if (op >= 0x50 && op < 0x58) push(getr(op & 7, opz), opz);
        else if (op >= 0x58 && op < 0x60) { uint32_t v = pop(opz); setr(op & 7, v, opz); }
        else if (op >= 0x70 && op < 0x80) { int8_t d = fetch(1); if (cond(op & 15)) ip += d; }
        else if (op >= 0x90 && op < 0x98) { uint32_t v = getr(AX, opz); setr(AX, getr(op & 7, opz), opz); setr(op & 7, v, opz); }
        else if (op >= 0xB0 && op < 0xB8) b(op & 7) = fetch(1);
        else if (op >= 0xB8 && op < 0xC0) setr(op & 7, fetch(opz), opz);
        else { fault = "opcode"; faultOp = op; ip = ip0; }
    }
}
