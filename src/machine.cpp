#include "machine.h"
#include "german.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
using std::string;
static string up(string s) { for (auto& c : s) c = toupper((unsigned char)c); return s; }
static string hex(unsigned v) { char b[16]; snprintf(b, 16, "%04X", v); return b; }
#define W(s, o) cpu.rd(s, o, 2)
#define SW(s, o, v) cpu.wr(s, o, v, 2)
// ---------------------------------------------------------------- memory (MCB chain)
static constexpr uint16_t kFirst = 0x0100, kTop = 0x9FFF;
uint16_t Machine::allocMem(uint16_t n, uint16_t& big) {
    big = 0;
    for (uint16_t m = kFirst;;) {
        uint8_t t = cpu.mem[m * 16]; uint16_t own = W(m, 1), sz = W(m, 3);
        if (!own) {
            while (t == 'M' && !W(m + 1 + sz, 1)) { uint16_t nx = m + 1 + sz; t = cpu.mem[nx * 16]; sz += W(nx, 3) + 1; cpu.mem[m * 16] = t; SW(m, 3, sz); }
            if (sz >= n) {
                if (sz > n) { uint16_t nx = m + 1 + n; cpu.mem[nx * 16] = t; SW(nx, 1, 0); SW(nx, 3, sz - n - 1); cpu.mem[m * 16] = 'M'; SW(m, 3, n); }
                SW(m, 1, psp_ ? psp_ : 8); return m + 1;
            }
            big = std::max(big, sz);
        }
        if (t == 'Z') return 0;
        m += sz + 1;
    }
}
bool Machine::resize(uint16_t seg, uint16_t n, uint16_t& big) {
    uint16_t m = seg - 1, sz = W(m, 3); uint8_t t = cpu.mem[m * 16];
    while (t == 'M' && !W(m + 1 + sz, 1)) { uint16_t nx = m + 1 + sz; t = cpu.mem[nx * 16]; sz += W(nx, 3) + 1; }
    cpu.mem[m * 16] = t; SW(m, 3, sz); big = sz; if (sz < n) return false;
    if (sz > n) { uint16_t nx = m + 1 + n; cpu.mem[nx * 16] = t; SW(nx, 1, 0); SW(nx, 3, sz - n - 1); cpu.mem[m * 16] = 'M'; SW(m, 3, n); }
    return true;
}
// ---------------------------------------------------------------- boot
bool Machine::boot(const fs::path& game, const fs::path& save, string& err, const fs::path& lang, const LangPack* pack) {
    lang_ = lang; if (pack && pack->ok) pack_ = *pack; game_ = game; save_ = save; std::error_code ec; fs::create_directories(save_, ec); cpu.bus = this;
    fs::path exe = resolve("SLH.EXE", false); FILE* f = exe.empty() ? nullptr : fopen(exe.string().c_str(), "rb");
    if (!f) { err = "SLH.EXE not found"; return false; }
    uint8_t h[28]; if (fread(h, 1, 28, f) != 28 || h[0] != 'M' || h[1] != 'Z') { fclose(f); err = "SLH.EXE is not a DOS program"; return false; }
    auto H = [&](int i) { return uint16_t(h[i * 2] | h[i * 2 + 1] << 8); };
    // IVT -> F000:n*8 stubs "F1 n ; IRET"
    for (int i = 0; i < 256; i++) { uint8_t* p = &cpu.mem[0xF0000 + i * 8]; p[0] = 0xF1; p[1] = i; p[2] = 0xCF; SW(0, i * 4, i * 8); SW(0, i * 4 + 2, 0xF000); }
    { uint8_t t[] = {0xF1, 0x08, 0xCD, 0x1C, 0xF1, 0xFE, 0xCF}; memcpy(&cpu.mem[0xF0040], t, 7); }
    { uint8_t t[] = {0xCF}; memcpy(&cpu.mem[0xF0000 + 0x1C * 8], t, 1); }
    cpu.mem[0xFFFFE] = 0xFC; SW(0, 0x410, 0x0021); SW(0, 0x413, 640); SW(0, 0x41A, 0x1E); SW(0, 0x41C, 0x1E); SW(0, 0x480, 0x1E); SW(0, 0x482, 0x3E);
    cpu.mem[0x449] = 3; SW(0, 0x44A, 80); SW(0, 0x463, 0x3D4); vga.setMode(3);
    cpu.mem[kFirst * 16] = 'Z'; SW(kFirst, 1, 0); SW(kFirst, 3, kTop - kFirst - 1);
    uint16_t big, env = allocMem(16, big); { const char e[] = "PATH=C:\\\0\0\1\0C:\\SLH.EXE"; memcpy(&cpu.mem[env * 16], e, sizeof e); }
    uint16_t all; allocMem(0xffff, all); psp_ = allocMem(all, big); SW(psp_ - 1, 1, psp_); SW(env - 1, 1, psp_);
    uint16_t ld = psp_ + 16; uint32_t size = (H(2) - (H(1) ? 1 : 0)) * 512u + H(1) - H(4) * 16u;
    if (ld * 16u + size > 0x9F000) { fclose(f); err = "program too large"; return false; }
    fseek(f, H(4) * 16, SEEK_SET); size_t got = fread(&cpu.mem[ld * 16], 1, size, f); (void)got;
    fseek(f, H(12), SEEK_SET); for (int i = 0; i < H(3); i++) { uint8_t r[4]; if (fread(r, 1, 4, f) != 4) break; uint16_t o = r[0] | r[1] << 8, s = ld + (r[2] | r[3] << 8); SW(s, o, W(s, o) + ld); }
    fclose(f);
    { // the routine that paints the mouse pointer -> "F1 FB ; RETF", the front end shows a real pointer instead
        uint8_t* p = &cpu.mem[ld * 16 + 0x130BC]; static const uint8_t sig[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x2A, 0x8B, 0x46, 0x0E, 0x2B, 0x46, 0x0A};
        if (!memcmp(p, sig, sizeof sig)) { p[0] = 0xF1; p[1] = 0xFB; p[2] = 0xCB; curPatched_ = intro = true; } }
    if (pack_.ok && !lang_.empty()) { std::vector<uint8_t> x; if (FILE* q = fopen(exe.string().c_str(), "rb")) { x.resize(0x4C000); x.resize(fread(x.data(), 1, x.size(), q)); fclose(q); } initWords(x, ld); }
    initScreens(resolve("SLH.EXE", false)); watch(ld);
    SW(psp_, 0, 0x20CD); SW(psp_, 2, psp_ + all); SW(psp_, 0x2C, env); SW(psp_, 0x32, 20); SW(psp_, 0x34, 0x18); SW(psp_, 0x36, psp_); memset(&cpu.mem[psp_ * 16 + 0x18], 0xff, 20); cpu.mem[psp_ * 16 + 0x80] = 0; cpu.mem[psp_ * 16 + 0x81] = 13;
    for (int i = 0; i < 5; i++) { files_[i] = std::make_shared<File>(); files_[i]->dev = true; }
    dtaS_ = psp_; cpu.s[DS] = cpu.s[ES] = psp_; cpu.s[SS] = ld + H(7); cpu.w(SP) = H(8); cpu.s[CS] = ld + H(11); cpu.ip = H(10); cpu.fl = IF | 2;
    nextTick_ = 0; bootTime_ = time(nullptr); return true;
}
string Machine::status() const {
    char b[256]; snprintf(b, 256, "cs:ip=%04X:%04X ss:sp=%04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X mode=%02X chain4=%d psp=%04X exit=%d %s %02X", cpu.s[CS], cpu.ip, cpu.s[SS], cpu.r[SP] & 0xffff, cpu.r[AX] & 0xffff, cpu.r[BX] & 0xffff, cpu.r[CX] & 0xffff, cpu.r[DX] & 0xffff, vga.mode, vga.chain4, psp_, done_ ? exit_ : -1, cpu.fault ? cpu.fault : "", cpu.faultOp);
    return b;
}
// The keys for it (R and Alt+R) only work while their icon is showing, and the icons come in two sets that X swaps. Outside a fight R would mean "rest".
void Machine::autoFight(bool whole) {
    uint16_t d = uiDs_ ? uiDs_ : cpu.s[SS]; if (!cpu.rd(d, 0x31F4, 2) || !keysTaken()) return; // the number of enemies; 0x31FC is only set in the fights of the story
    int set = cpu.mem[Cpu::lin(d, 0) - 0x1D], want = whole ? 2 : 1; auto tap = [&](uint8_t c) { key(c, true); key(c, false); };
    if (set == 3 - want) tap(0x2D);
    if (whole) key(0x38, true); tap(0x13); if (whole) key(0x38, false);
}
// A saved game does not hold the state of a fight, and after a defeat the game forgets to clear it: "You can't rest in the middle of combat", until the program is started again.
// The values are those that a won fight leaves behind.
void Machine::noFight() { uint16_t d = cpu.s[SS]; for (int o : {0x2E59, 0x2E63, 0x31F4, 0x31F5, 0x31FC, 0x31FE, 0x31FF, 0x3206, 0x3209, 0x320A}) cpu.wr(d, uint16_t(o), 0, 1); cpu.wr(d, 0x3207, 1, 1); }
// The function that fetches a text by its number ("push bp; mov bp, sp; sub sp, 1Ah") tells us which one: "sub sp" becomes "F1 F4 nop".
void Machine::watch(uint16_t ld) {
    uint8_t* p = &cpu.mem[ld * 16 + 0x23D4]; static const uint8_t sig[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x1A, 0x57, 0x56, 0x81, 0x7E, 0x08, 0x00, 0xF0}; if (memcmp(p, sig, sizeof sig)) return; // another version of the game
    p[3] = 0xF1; p[4] = 0xF4; p[5] = 0x90; data_ = uint16_t(ld + (0x44C70 - 0x7200) / 16);
}
Machine::Progress Machine::progress() {
    Progress p; p.loads = loads_; if (!data_ || intro) return p; uint16_t d = data_, old = uiDs_; auto b = [&](int o) { return int(cpu.rd(d, uint16_t(o), 1)); }; auto w = [&](int o) { return int(W(d, uint16_t(o))); };
    p.level = b(0x191); p.wins = w(0x31F2); p.foes = w(0x31F6); p.cleared = b(0x31FA); p.explored = b(0x1A2); p.missions = p.level > 1; for (int i = 0; i < 5; i++) p.missions += b(0x37BA + i) == 1;
    p.bomb = p.level > 1 || b(0x37BA) == 1; p.longjohns = p.level > 3 || (p.level == 3 && b(0x37BA) == 1); // each level has five missions, and all of them have to be done before the next one
    uiDs_ = d; uint16_t t = W(d, 0x78A4); int n = t ? int(W(t, 0x246)) : 0, seen = 0; // the heroes are the objects 356 to 369; one who has not joined yet is nowhere
    if (n > 369 && n < 2000) for (int i = 356; i <= 369; i++) if (uint32_t a = objAt(i); a && a < 0xA0000 && objType(i) == 6) { seen++; p.heroes += (cpu.mem[a + 8] | cpu.mem[a + 9]) != 0; p.glowing += objHas(i, 0x35); p.xp = std::max(p.xp, int(std::min<uint32_t>(uint32_t(cpu.mem[a + 0x14] | cpu.mem[a + 0x15] << 8 | cpu.mem[a + 0x16] << 16) | uint32_t(cpu.mem[a + 0x17]) << 24, 99999999))); }
    uiDs_ = old; p.valid = seen == 14 && p.level >= 1 && p.level <= 8 && p.wins <= w(0x31F8) && p.cleared <= 24 && p.explored <= 24 && b(0x190) >= 0 && b(0x190) <= 9; return p;
}
string Machine::report() {
    string s = status() + "\n  files:"; for (auto& f : opened_) s += " " + f; if (!unknown.empty()) s += "\n  unknown:"; for (auto& u : unknown) s += " [" + u.first + "]"; if (!said.empty()) s += "\n  text: " + said; return s;
}
void Machine::service() {
    if (!(cpu.fl & IF)) return;
    uint8_t p = irr_ & ~pic_;
    if (p) for (int i = 0; i < 8; i++) { if (isr_ >> i & 1) break; if (p >> i & 1) { irr_ &= ~(1 << i); isr_ |= 1 << i; cpu.interrupt(8 + i); return; } }
    // Not right before the return of the last call: with a slow processor and a pointer that moves all the time, calls would pile up until the stack runs into the data of the music.
    if (!inCb_ && !isr_ && (pend_ & cbMask_) && !(cpu.s[CS] == 0xF000 && cpu.ip == 0x902)) {
        memcpy(cbR_, cpu.r, sizeof cbR_); memcpy(cbSg_, cpu.s, sizeof cbSg_); cpu.push(cpu.fl); cpu.push(cpu.s[CS]); cpu.push(cpu.ip);
        cpu.w(AX) = pend_ & cbMask_; cpu.w(BX) = mb_; cpu.w(CX) = mx_ * (vga.mode == 0x13 ? 2 : 1); cpu.w(DX) = my_; cpu.w(SI) = 0; cpu.w(DI) = 0; pend_ = 0; inCb_ = true;
        cpu.mem[0xF0900] = 0xF1; cpu.mem[0xF0901] = 0xFD; cpu.mem[0xF0902] = 0xCF; cpu.push(0xF000); cpu.push(0x900); cpu.s[CS] = cbS_; cpu.ip = cbO_;
    }
}
void Machine::musicTick(bool sent) { // a piece that plays is never silent for more than 11 seconds
    still_ = audio.mpu.playing() && !sent ? still_ + 1 : 0; bool again = audio.mpu.repeats != repeats_; repeats_ = audio.mpu.repeats; if (still_ != 15000 && !(again && repeats_ <= 20)) return;
    if (!onMusic) return; uint16_t d = curDs_ ? curDs_ : cpu.s[SS]; char b[200]; snprintf(b, 200, " isr=%02X irr=%02X pic=%02X piece=%04X flags=%04X volume=%d clock=%d/%d depth=%d stop=%d sp=%04X", isr_, irr_, pic_, W(d, 0x618A), W(d, 0x618C), W(d, 0x6186), W(d, 0x61A6), W(d, 0x61A8), W(d, 0x61BA), W(d, 0x6120), cpu.w(SP));
    onMusic((again ? "music: a request was lost and made again, " : "music: nothing for 15 seconds, ") + audio.mpu.state() + b + "\n  " + status());
}
void Machine::frameTick() {
    // Publish once drawing has paused for 1 ms, or after 30 ms of continuous drawing (long fades).
    bool hint = hintTick(); if (vga.dirty) { vga.dirty = false; if (++dirtyMs_ < 30) return; }
    if (dirtyMs_ || hint) { dirtyMs_ = 0; frameH = vga.height(); vga.render(picture.data(), 320, frameH); drawHint(); frameId++; }
    if (curDs_ && (cpu.rd(curDs_, 0x6E40, 1) & 1)) curSeen_ = cpu.cycles;
}
bool Machine::cursor(Cursor& c) {
    if (!curDs_ || !curSeen_ || cpu.cycles - curSeen_ > 150ull * kCyclesPerMs) return false; // the game blinks it while drawing
    uint16_t o = cpu.rd(curDs_, 0x6EC2, 2), g = cpu.rd(curDs_, 0x6EC4, 2); c = Cursor{};
    for (int i = 0; i < 16; i++) { c.keep[i] = cpu.rd(g, o + i * 2, 2); c.ink[i] = cpu.rd(g, o + 32 + i * 2, 2); }
    c.hx = int16_t(cpu.rd(curDs_, 0x6EC6, 2)); c.hy = int16_t(cpu.rd(curDs_, 0x6EC8, 2)); return true;
}
void Machine::runCycles(uint64_t n) {
    uint64_t end = cpu.cycles + n;
    while (cpu.cycles < end && !done_ && !cpu.fault) {
        if (cpu.cycles >= nextTick_) { irq(0); uint64_t per = uint64_t(pit_) * kCyclesPerMs / 1193; nextTick_ += per; if (nextTick_ < cpu.cycles) nextTick_ = cpu.cycles + per; }
        while (cpu.cycles >= nextMs_) { nextMs_ += kCyclesPerMs; if (audio.tick(cpu.mem.data())) irq(5); if (audio.mpu.irq) irq(2); musicTick(audio.midiSent); frameTick(); }
        if (!keys_.empty() && !(irr_ & 2) && !(isr_ & 2)) { scan_ = keys_.front(); asc_ = keys_.front() >> 8; keys_.pop_front(); irq(1); }
        // When the game only waits, go straight to the next event. The wait goes on until an interrupt changes something that the loop looks at, or the clock it reads moves on.
        uint64_t ev = std::min(end, std::min(nextTick_, nextMs_)); bool due = (irr_ & ~pic_) || pend_;
        if (rests_ && cpu.woken()) { rests_ = false; cpu.guard(false); }
        if (rests_ && !due && cpu.resting()) { rests_ = false; cpu.guard(false); waits_ = true; }
        if (waits_ && cpu.cycles >= clockAt_) waits_ = false;
        if (waits_) { if (!due) { cpu.cycles = std::max(cpu.cycles, ev); continue; } waits_ = false; rests_ = true; cpu.guard(true); }
        if (cpu.cycles >= nextLook_ && !rests_ && !cpu.halted && !((irr_ | pend_) && (cpu.fl & IF))) {
            clockAt_ = ~0ull; waits_ = cpu.waiting(16000, ev, irr_, pend_, done_); if (waits_) { lookGap_ = 4000; continue; }
            nextLook_ = cpu.cycles + lookGap_; if (cpu.cycles < ev) lookGap_ = std::min<uint32_t>(lookGap_ * 2, 400000); continue;
        }
        for (int i = 0; i < 64 && !cpu.fault && !done_;) {
            if ((irr_ | pend_) && (cpu.fl & IF)) service();
            if (cpu.halted) { cpu.cycles = std::min(end, std::max(std::min(nextTick_, nextMs_), cpu.cycles + 1)); cpu.halted = false; break; }
            i += cpu.burst(rests_ ? 1 : 64 - i, irr_, pend_, done_); if (rests_ && (cpu.woken() || cpu.resting())) break;
        }
    }
}
// ---------------------------------------------------------------- ports
uint32_t Machine::in(uint16_t p, int z) { cpu.touched(); uint32_t v = 0; for (int i = 0; i < z; i++) v |= in8(p + i) << (8 * i); return v; }
void Machine::out(uint16_t p, uint32_t v, int z) { cpu.touched(); if (aside_) return; for (int i = 0; i < z; i++) out8(p + i, v >> (8 * i)); }
uint32_t Machine::in8(uint16_t p) {
    switch (p) {
    case 0x20: return irr_; case 0x21: return pic_; case 0x60: return scan_; case 0x61: return 0x20 | (cpu.cycles / 400 & 1) << 4; case 0x64: return 0x14;
    case 0x40: { int v = pitLatch_; if (v < 0) { uint64_t per = uint64_t(pit_) * kCyclesPerMs / 1193, l = nextTick_ > cpu.cycles ? nextTick_ - cpu.cycles : 0; v = int(l * pit_ / per) & 0xffff; } pitRd_ = !pitRd_; if (!pitRd_) { pitLatch_ = -1; return v >> 8; } pitLatch_ = v; return v & 255; }
    case 0x3C4: return vga.si; case 0x3C5: return vga.seq[vga.si & 7]; case 0x3CE: return vga.gi; case 0x3CF: return vga.gc[vga.gi & 15];
    case 0x3D4: return vga.ci; case 0x3D5: return vga.crtc[vga.ci & 31]; case 0x3C7: return 0; case 0x3C8: return vga.dw / 3; case 0x3C9: { uint8_t v = vga.dac[vga.dr]; vga.dr = (vga.dr + 1) % 768; return v; }
    case 0x3CC: return 0x63;
    case 0x388: case 0x228: return audio.oplStatus(cpu.cycles * 1000 / kCyclesPerMs); case 0x389: case 0x38A: case 0x38B: return 0xff;
    case 0x226: return 0xff; case 0x22A: return audio.dspRead(); case 0x22C: return 0x7f; case 0x22E: return audio.dspHas() ? 0xff : 0x7f;
    case 0x330: { uint8_t v = audio.mpu.read(); if (audio.mpu.irq) irq(2); else irr_ &= ~4; return v; } case 0x331: return audio.mpu.status();
    case 2: case 3: return audio.dmaRead(p); case 8: return 0;
    case 0x3DA: { uint64_t fr = kCyclesPerMs * 1000ull / 70, t = cpu.cycles % fr; bool vb = t > fr * 9 / 10; const uint8_t* c = &cpu.mem[Cpu::lin(cpu.s[CS], cpu.ip)];
        if (c[0] == 0xA8 && c[1] == 8 && c[2] == (vb ? 0x75 : 0x74) && c[3] >= 0xF0) cpu.cycles = std::max(cpu.cycles, std::min(cpu.cycles - t + (vb ? fr : fr * 9 / 10 + 1), std::min(nextMs_, nextTick_))); // loops until the retrace changes: go there
        return (vb ? 9 : 0) | ((t / 200) & 7 ? 0 : 1); }
    }
    unk("in " + hex(p)); return 0xff;
}
void Machine::out8(uint16_t p, uint8_t v) {
    switch (p) {
    case 0x20: if (v == 0x20) isr_ &= isr_ - 1; else if ((v & 0xf8) == 0x60) isr_ &= ~(1 << (v & 7)); return; case 0x21: pic_ = v; return; case 0xA0: case 0xA1: case 0x61: return;
    case 0x43: if (!(v >> 6)) { if (v & 0x30) { pitHi_ = false; pitRd_ = false; } else { pitRd_ = false; pitLatch_ = -1; pitLatch_ = in8(0x40) * 0 + pitLatch_; pitRd_ = false; } } return;
    case 0x40: { static uint8_t lo; if (!pitHi_) { lo = v; pitHi_ = true; } else { pit_ = lo | v << 8; if (!pit_) pit_ = 65536; pitHi_ = false; nextTick_ = cpu.cycles + uint64_t(pit_) * kCyclesPerMs / 1193; } return; }
    case 0x3C4: vga.si = v; return; case 0x3C5: vga.seq[vga.si & 7] = v; if ((vga.si & 7) == 4) vga.chain4 = v & 8; return;
    case 0x3CE: vga.gi = v; return; case 0x3CF: vga.gc[vga.gi & 15] = v; return; case 0x3D4: vga.ci = v; return; case 0x3D5: vga.dirty = true; vga.crtc[vga.ci & 31] = v; return;
    case 0x3C6: case 0x3C0: case 0x3C2: return; case 0x3C7: vga.dr = v * 3; return; case 0x3C8: vga.dw = v * 3; return; case 0x3C9: vga.dirty = true; vga.dac[vga.dw] = v & 63; vga.dw = (vga.dw + 1) % 768; return;
    }
    if (p == 0x388 || p == 0x389 || p == 0x228 || p == 0x229) { audio.oplStatus(cpu.cycles * 1000 / kCyclesPerMs); audio.oplWrite(p, v); return; }
    if (p == 0x330 || p == 0x331) { audio.mpu.write(p, v); if (audio.mpu.irq) irq(2); return; }
    if (p == 0x226) { audio.dspReset(v); return; } if (p == 0x22C) { audio.dspWrite(v); return; }
    if (p == 2 || p == 3 || p == 0x0A || p == 0x0B || p == 0x0C || p == 0x83) { audio.dmaWrite(p, v); return; }
    unk("out " + hex(p));
}
// ---------------------------------------------------------------- input
void Machine::key(uint8_t sc, bool down, uint8_t a) { wake(); keys_.push_back(uint16_t(a << 8 | (down ? sc : sc | 0x80))); }
void Machine::mouse(int x, int y, int b) {
    int m = vga.mode == 0x13 ? 2 : 1; x = std::clamp(x * m, mxr_[0], mxr_[1]) / m; y = std::clamp(y, myr_[0], myr_[1]);
    if (x != mx_ || y != my_ || b != mb_) wake();
    if (x != mx_ || y != my_) { pend_ |= 1; mdx_ += x - mx_; mdy_ += y - my_; mx_ = x; my_ = y; }
    for (int i = 0; i < 2; i++) if ((b ^ mb_) >> i & 1) { bool d = b >> i & 1; pend_ |= (d ? 2 : 4) << (2 * i); auto& q = d ? press_[i] : rel_[i]; q[0]++; q[1] = mx_; q[2] = my_; }
    mb_ = b; pend_ &= cbMask_;
}
void Machine::keyIrq() {
    static const char lo[] = "\0\x1b" "1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", hi[] = "\0\x1b!@#$%^&*()_+\b\0QWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    uint8_t c = scan_, k = c & 0x7f; if (c == 0xE0) return; int bit = k == 0x36 ? 1 : k == 0x2A ? 2 : k == 0x1D ? 4 : k == 0x38 ? 8 : 0;
    if (bit) { if (c & 0x80) shift_ &= ~bit; else shift_ |= bit; cpu.mem[0x417] = shift_; return; }
    if (c & 0x80) return;
    uint8_t a = k < 0x3A ? (shift_ & 3 ? hi : lo)[k] : 0; if (shift_ & 4) a = isalpha(a) ? a & 31 : a; if (shift_ & 8) a = 0;
    if (asc_) a = asc_;
    if (k >= 0x3B && k <= 0x44) { if (shift_ & 3) k += 0x19; else if (shift_ & 4) k += 0x23; else if (shift_ & 8) k += 0x2D; }
    uint16_t t = W(0, 0x41C), n = t + 2 >= 0x3E ? 0x1E : t + 2; if (n != W(0, 0x41A)) { SW(0x40, t, k << 8 | a); SW(0, 0x41C, n); }
}
bool Machine::bios16() {
    uint8_t f = cpu.b(4) & 0xEF; uint16_t h = W(0, 0x41A), t = W(0, 0x41C);
    if (f == 0) { if (h == t) return false; cpu.w(AX) = W(0x40, h); SW(0, 0x41A, h + 2 >= 0x3E ? 0x1E : h + 2); }
    else if (f == 1) { setZF(h == t); if (h != t) cpu.w(AX) = W(0x40, h); } else if (f == 2) cpu.b(0) = shift_;
    return true;
}
void Machine::mouseInt() {
    int m = vga.mode == 0x13 ? 2 : 1; uint16_t f = cpu.w(AX);
    switch (f) {
    case 0: case 0x21: cpu.w(AX) = 0xffff; cpu.w(BX) = 2; cbMask_ = 0; mxr_[0] = 0; mxr_[1] = 639; myr_[0] = 0; myr_[1] = 199; break;
    case 1: case 2: case 9: case 10: case 0xF: case 0x10: case 0x13: case 0x1A: case 0x1C: case 0x1D: break;
    case 3: cpu.cycles += 600; cpu.w(BX) = mb_; cpu.w(CX) = mx_ * m; cpu.w(DX) = my_; break;
    case 4: mx_ = cpu.w(CX) / m; my_ = cpu.w(DX); break;
    case 5: case 6: { int i = cpu.w(BX) & 1; auto& q = f == 5 ? press_[i] : rel_[i]; cpu.w(AX) = mb_; cpu.w(BX) = q[0]; cpu.w(CX) = q[1] * m; cpu.w(DX) = q[2]; q[0] = 0; break; }
    case 7: mxr_[0] = cpu.w(CX); mxr_[1] = cpu.w(DX); break; case 8: myr_[0] = cpu.w(CX); myr_[1] = cpu.w(DX); break;
    case 0xB: cpu.w(CX) = mdx_; cpu.w(DX) = mdy_; mdx_ = mdy_ = 0; break;
    case 0xC: cbMask_ = cpu.w(CX); cbS_ = cpu.s[ES]; cbO_ = cpu.w(DX); break;
    case 0x14: { uint16_t a = cbMask_, b = cbS_, c = cbO_; cbMask_ = cpu.w(CX); cbS_ = cpu.s[ES]; cbO_ = cpu.w(DX); cpu.w(CX) = a; cpu.s[ES] = b; cpu.w(DX) = c; break; }
    case 0x15: cpu.w(BX) = 64; break; case 0x16: case 0x17: break; case 0x24: cpu.w(BX) = 0x0800; cpu.w(CX) = 0x0400; break; case 0x1E: cpu.w(BX) = 0; break;
    default: unk("int33 " + hex(f));
    }
}
void Machine::video() {
    switch (cpu.b(4)) {
    case 0: vga.setMode(cpu.b(0)); cpu.mem[0x449] = vga.mode; SW(0, 0x44A, vga.mode == 0x13 ? 40 : 80); break;
    case 2: SW(0, 0x450, cpu.w(DX)); break; case 3: cpu.w(DX) = W(0, 0x450); cpu.w(CX) = 0x0607; break;
    case 1: case 5: case 6: case 7: case 9: case 0xB: break; case 8: cpu.w(AX) = 0x0720; break; case 0xE: say(cpu.b(0)); break;
    case 0xF: cpu.b(0) = vga.mode; cpu.b(4) = cpu.mem[0x44A]; cpu.b(7) = 0; break;
    case 0x10: vga.dirty = true; switch (cpu.b(0)) {
        case 0x10: vga.dac[cpu.b(3) * 3] = cpu.b(6) & 63; vga.dac[cpu.b(3) * 3 + 1] = cpu.b(5) & 63; vga.dac[cpu.b(3) * 3 + 2] = cpu.b(1) & 63; break;
        case 0x12: for (int i = 0; i < cpu.w(CX) * 3; i++) vga.dac[(cpu.w(BX) * 3 + i) % 768] = cpu.rd(cpu.s[ES], cpu.w(DX) + i, 1) & 63; break;
        case 0x17: for (int i = 0; i < cpu.w(CX) * 3; i++) cpu.wr(cpu.s[ES], cpu.w(DX) + i, vga.dac[(cpu.w(BX) * 3 + i) % 768], 1); break;
        case 0x15: { int i = cpu.b(3) * 3; cpu.b(6) = vga.dac[i]; cpu.b(5) = vga.dac[i + 1]; cpu.b(1) = vga.dac[i + 2]; break; } default: unk("int10 10" + hex(cpu.b(0))); } break;
    case 0x12: if (cpu.b(3) == 0x10) { cpu.w(BX) = 3; cpu.w(CX) = 9; } else cpu.b(0) = 0x12; break;
    case 0x1A: cpu.b(0) = 0x1A; cpu.w(BX) = 8; break; case 0x4F: cpu.w(AX) = 0x0100; break; default: unk("int10 " + hex(cpu.w(AX)));
    }
}
// ---------------------------------------------------------------- DOS
void Machine::setCF(bool c) { uint16_t v = W(cpu.s[SS], cpu.w(SP) + 4); SW(cpu.s[SS], cpu.w(SP) + 4, c ? v | 1 : v & ~1); }
void Machine::setZF(bool z) { uint16_t v = W(cpu.s[SS], cpu.w(SP) + 4); SW(cpu.s[SS], cpu.w(SP) + 4, z ? v | 64 : v & ~64); }
void Machine::ret(bool ok, uint16_t ax) { cpu.w(AX) = ax; setCF(!ok); }
string Machine::str(uint16_t s, uint16_t o) { string r; while (uint8_t c = cpu.rd(s, o++, 1)) { r += char(c); if (r.size() > 127) break; } return r; }
fs::path Machine::resolve(string d, bool write) {
    size_t p = d.find_last_of("\\/:"); if (p != string::npos) d = d.substr(p + 1); d = up(d); if (d.empty()) return {};
    for (auto& dir : {lang_, save_, game_}) { if (dir.empty()) continue; std::error_code ec; for (auto& e : fs::directory_iterator(dir, ec)) if (up(e.path().filename().string()) == d) { if (write && dir == game_) { fs::copy_file(e.path(), save_ / d, ec); return save_ / d; } return e.path(); } }
    return write ? save_ / d : fs::path();
}
bool Machine::findNext() {
    if (findPos_ >= find_.size()) { ret(false, 18); return false; } fs::path p = find_[findPos_++]; std::error_code ec; uint32_t n = fs::file_size(p, ec); string s = up(p.filename().string()).substr(0, 12);
    cpu.wr(dtaS_, dtaO_ + 21, 0x20, 1); SW(dtaS_, dtaO_ + 22, 0x6000); SW(dtaS_, dtaO_ + 24, 0x1C21); cpu.wr(dtaS_, dtaO_ + 26, n, 4); for (size_t i = 0; i < 13; i++) cpu.wr(dtaS_, dtaO_ + 30 + i, i < s.size() ? s[i] : 0, 1);
    ret(true, 0); return true;
}
static bool wild(const char* p, const char* s) { if (!*p) return !*s; if (*p == '*') { if (p[1] == '.' && !strchr(s, '.')) return wild(p + 2, "") || p[2] == '*'; return wild(p + 1, s) || (*s && wild(p, s + 1)); } return *s && (*p == '?' || *p == *s) && wild(p + 1, s + 1); }
bool Machine::dosKey(bool) { if (dosExt_) { cpu.b(0) = dosExt_; dosExt_ = 0; return true; } uint16_t h = W(0, 0x41A); if (h == W(0, 0x41C)) return false; uint16_t k = W(0x40, h); SW(0, 0x41A, h + 2 >= 0x3E ? 0x1E : h + 2); cpu.b(0) = k; if (!(k & 255)) dosExt_ = k >> 8; return true; }
tm Machine::clock() {
    int64_t sec = int64_t(cpu.cycles / kClock * kClock / (kCyclesPerMs * 1000ull));
    if (sec != clockSec_) { clockSec_ = sec; time_t t = bootTime_ + sec; tm* q = localtime(&t); if (q) clockTm_ = *q; }
    return clockTm_;
}
// Hero selection: after REMOVE the original leaves a party member selected, ADD stays grey until the portrait on top is clicked.
// The code that selects the next party member (it sits in an overlay, so it is changed while being read) now selects the portrait.
static void heroPick(std::vector<uint8_t>& b, size_t n) {
    static const uint8_t sig[] = {0x8B, 0x46, 0xE2, 0x8E, 0x46, 0x0E, 0x26, 0x39, 0x04, 0x7C, 0x03, 0x26, 0xFF, 0x0C, 0x8E, 0x46, 0x0E, 0x26, 0x8A, 0x04, 0x8E, 0x06, 0x8A, 0x7C}, // 42 bytes of code start like this
        code[] = {0x8E, 0x46, 0x0E, 0x26, 0xC7, 0x04, 0xFF, 0xFF,             // selected party member = none
                  0x8E, 0x06, 0xE4, 0x7C, 0x26, 0xC6, 0x06, 0x2C, 0x8D, 0x01, // the portrait is selected
                  0x8E, 0x06, 0x8A, 0x7C, 0x26, 0xA0, 0x1E, 0x8D, 0x98, 0x8B, 0xD8, 0x8E, 0x06, 0x8C, 0x7C, 0x26, 0xC6, 0x87, 0xA2, 0x3C, 0xFF, // and remembered for this screen
                  0x90, 0x90, 0x90};
    static_assert(sizeof code == 42, "same length as the original");
    if (n < sizeof code) return;
    auto e = b.begin() + long(n), p = std::search(b.begin(), e, sig, sig + sizeof sig);
    if (e - p >= long(sizeof code)) std::copy(code, code + sizeof code, p);
}
// HOBO_01.VOC: the number of sounds, where each one starts, then raw 8 bit samples. Speech comes first, the effects from number 1640 on.
// Many effects were recorded far louder than the speech (8 dB on average, up to 13). Those are turned down to 4 dB above it, quieter ones stay as they are.
void Machine::soundRead(FILE* f, size_t n, uint32_t at) {
    constexpr int kSounds = 1697, kFirstEffect = 1640, kPart = 1100; constexpr double kLoudest = 29; // speech has a level of about 18.3
    long end = ftell(f), from = end - long(n); if (!n || from < 0) return;
    if (voc_.empty()) { std::vector<uint8_t> h(2 + kSounds * 4); fseek(f, 0, SEEK_SET); bool ok = fread(h.data(), 1, h.size(), f) == h.size() && (h[0] | h[1] << 8) == kSounds; fseek(f, end, SEEK_SET);
        voc_.assign(1, ~0u); if (ok) { voc_.clear(); for (int i = 0; i < kSounds; i++) { const uint8_t* p = &h[2 + i * 4]; voc_.push_back(p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24); } if (!std::is_sorted(voc_.begin(), voc_.end())) voc_.assign(1, ~0u); } }
    int i = int(std::upper_bound(voc_.begin(), voc_.end(), uint32_t(from)) - voc_.begin()) - 1;
    if (i < kFirstEffect || i + 1 >= kSounds) { audio.loaded(at, uint32_t(n), false, 1); return; }
    if (!fxGain_.count(i)) { // the level of the parts that are not silent
        std::vector<uint8_t> d(std::min<uint32_t>(voc_[i + 1] - voc_[i], 1 << 20)); fseek(f, long(voc_[i]), SEEK_SET); d.resize(fread(d.data(), 1, d.size(), f)); fseek(f, end, SEEK_SET);
        std::vector<double> part; double top = 0, sum = 0; int loud = 0; for (size_t k = 0; k + kPart <= d.size(); k += kPart) { double q = 0; for (int j = 0; j < kPart; j++) q += (d[k + j] - 128) * (d[k + j] - 128); part.push_back(q / kPart); top = std::max(top, q / kPart); }
        for (double q : part) if (q > top / 100) { sum += q; loud++; } double level = loud ? std::sqrt(sum / loud) : 0; fxGain_[i] = level > kLoudest ? float(kLoudest / level) : 1.f; }
    audio.loaded(at, uint32_t(n), true, fxGain_[i]);
}
void Machine::dos() {
    uint8_t ah = cpu.b(4), al = cpu.b(0); uint16_t bx = cpu.w(BX), cx = cpu.w(CX), dx = cpu.w(DX), ds = cpu.s[DS];
    auto file = [&]() -> File* { auto i = files_.find(bx); return i == files_.end() ? nullptr : i->second.get(); };
    auto open = [&](bool create, int mode) {
        string n = str(ds, dx); fs::path p = resolve(n, create || (mode & 3)); if (trace) fprintf(stderr, "open %s -> %s\n", n.c_str(), p.string().c_str());
        fs::path fin; if (create && p.extension() == ".SAV") { fin = p; p += ".part"; } // saved games appear only once completely written
        FILE* f = p.empty() ? nullptr : fopen(p.string().c_str(), create ? "wb+" : mode & 3 ? "rb+" : "rb"); if (!f) { unk("missing file " + n); ret(false, 2); return; }
        opened_.push_back(n); if (opened_.size() > 8) opened_.pop_front(); if (intro && n.find("HOBO_01.FNT") != string::npos) { intro = false; if (skipIntro) { keys_.clear(); SW(0, 0x41A, W(0, 0x41C)); } } // the font of the game itself: the opening is over, no skipping key may reach what comes next
        int h = 5; while (files_.count(h)) h++; files_[h] = std::make_shared<File>(); files_[h]->f = f; files_[h]->exe = up(p.filename().string()) == "SLH.EXE"; files_[h]->voc = up(p.filename().string()) == "HOBO_01.VOC"; files_[h]->game = !create && !(mode & 3) && (up(p.extension().string()) == ".SAV" || up(p.filename().string()) == "RESTART.DAT"); if (!fin.empty()) { files_[h]->part = p; files_[h]->final = fin; files_[h]->done = &onSaved; } ret(true, h); };
    switch (ah) {
    case 0x02: say(cpu.b(2)); break; case 0x09: { uint16_t o = dx; for (int i = 0; i < 400 && cpu.rd(ds, o, 1) != '$'; i++) say(uint8_t(cpu.rd(ds, o++, 1))); break; }
    case 0x0B: cpu.b(0) = W(0, 0x41A) != W(0, 0x41C) || dosExt_ ? 255 : 0; break; case 0x0C: SW(0, 0x41A, W(0, 0x41C)); break; case 0x0D: break;
    case 0x0E: cpu.b(0) = 3; break; case 0x19: cpu.b(0) = 2; break; case 0x1A: dtaS_ = ds; dtaO_ = dx; break; case 0x2F: cpu.s[ES] = dtaS_; cpu.w(BX) = dtaO_; break;
    case 0x25: SW(0, al * 4, dx); SW(0, al * 4 + 2, ds); break; case 0x35: cpu.w(BX) = W(0, al * 4); cpu.s[ES] = W(0, al * 4 + 2); break;
    // One clock only: wall time at boot plus emulated time. The game busy-waits on this, so also let time pass per poll.
    case 0x2A: { tm q = clock(); cpu.w(CX) = q.tm_year + 1900; cpu.w(DX) = (q.tm_mon + 1) << 8 | q.tm_mday; cpu.b(0) = q.tm_wday; break; }
    case 0x2C: { cpu.cycles += 600; clockAt_ = (cpu.cycles / kClock + 1) * kClock; tm q = clock(); cpu.w(CX) = q.tm_hour << 8 | q.tm_min; cpu.w(DX) = q.tm_sec << 8 | (cpu.cycles / kClock * kClock / (kCyclesPerMs * 10) % 100); break; }
    case 0x30: cpu.w(AX) = 0x0005; cpu.w(BX) = cpu.w(CX) = 0; break; case 0x33: cpu.b(2) = 0; break; case 0x36: cpu.w(AX) = 16; cpu.w(BX) = 0x7fff; cpu.w(CX) = 512; cpu.w(DX) = 0x7fff; break;
    case 0x3C: case 0x5B: open(true, 2); break; case 0x3D: open(false, al); break; case 0x3E: if (file()) { files_.erase(bx); ret(true, al); } else ret(false, 6); break;
    case 0x3F: { File* f = file(); if (!f) { ret(false, 6); break; } if (!f->f) { ret(true, 0); break; } std::vector<uint8_t> b(cx); long from = f->exe ? ftell(f->f) : -1; size_t n = fread(b.data(), 1, cx, f->f); f->got += n; if (f->game && f->got > 16000) { f->game = false; noFight(); loads_++; } Mpu::fitTracks(b, n); heroPick(b, n); screenCode(b, n, from); for (size_t i = 0; i < n; i++) cpu.wr(ds, dx + i, b[i], 1); if (f->voc) soundRead(f->f, n, (ds * 16u + dx) & 0xFFFFF); if (cpu.frames && n > 14000 && !memcmp(b.data(), "Headquarters\0Lunch", 18)) nameBlock(ds, dx, int(n)); cpu.cycles += n / 8; ret(true, n); break; }
    case 0x40: { File* f = file(); if (!f) { ret(false, 6); break; } if (!f->f) { for (int i = 0; i < cx; i++) say(uint8_t(cpu.rd(ds, dx + i, 1))); ret(true, cx); break; } fflush(f->f); long at = ftell(f->f); fseek(f->f, at, SEEK_SET); if (!cx) { fs::path q; ret(true, 0); break; } for (int i = 0; i < cx; i++) fputc(cpu.rd(ds, dx + i, 1), f->f); fflush(f->f); fseek(f->f, 0, SEEK_CUR); ret(true, cx); break; }
    case 0x41: { fs::path p = resolve(str(ds, dx), false); std::error_code ec; if (!p.empty() && p.parent_path() == save_ && fs::remove(p, ec)) { if (onDeleted) onDeleted(p.filename().string()); ret(true, 0); } else ret(false, 2); break; }
    case 0x42: { File* f = file(); if (!f) { ret(false, 6); break; } if (!f->f) { ret(true, 0); cpu.w(DX) = 0; break; } fseek(f->f, int32_t(uint32_t(cx) << 16 | dx), al == 0 ? SEEK_SET : al == 1 ? SEEK_CUR : SEEK_END); uint32_t p = ftell(f->f); ret(true, p); cpu.w(DX) = p >> 16; break; }
    case 0x43: { fs::path p = resolve(str(ds, dx), false); if (p.empty()) ret(false, 2); else { cpu.w(CX) = 0x20; ret(true, 0x20); } break; }
    case 0x44: if (al == 0) { File* f = file(); if (!f) ret(false, 6); else { ret(true, 0); cpu.w(DX) = f->dev ? 0x80D3 : 2; } } else if (al == 8) ret(true, 1); else if (al == 9 || al == 14) { ret(true, 0); cpu.w(DX) = 0; } else ret(false, 1); break;
    case 0x47: cpu.wr(ds, cpu.w(SI), 0, 1); ret(true, 0x100); break; case 0x3B: ret(true, 0); break;
    case 0x48: { uint16_t big, s = allocMem(bx, big); if (s) ret(true, s); else { cpu.w(BX) = big; ret(false, 8); } if (trace) fprintf(stderr, "alloc %x -> %x (max %x)\n", bx, s, big); break; }
    case 0x49: SW(cpu.s[ES] - 1, 1, 0); ret(true, 0); break; case 0x4A: { uint16_t big; bool ok = resize(cpu.s[ES], bx, big); if (ok) ret(true, cpu.s[ES]); else { cpu.w(BX) = big; ret(false, 8); } break; }
    case 0x00: case 0x4C: done_ = true; exit_ = al; break; case 0x4D: cpu.w(AX) = 0; break;
    case 0x4E: { string m = str(ds, dx); size_t p = m.find_last_of("\\/:"); if (p != string::npos) m = m.substr(p + 1); m = up(m); find_.clear(); findPos_ = 0; std::map<string, fs::path> q; std::error_code ec; for (auto& d : {game_, save_}) for (auto& e : fs::directory_iterator(d, ec)) if (e.is_regular_file() && e.path().stem().string().size() <= 8 && e.path().extension().string().size() <= 4) { string s = up(e.path().filename().string()); if (wild(m.c_str(), s.c_str())) q[s] = e.path(); } for (auto& x : q) find_.push_back(x.second); findNext(); break; }
    case 0x4F: findNext(); break;
    case 0x56: { fs::path p = resolve(str(ds, dx), true); std::error_code ec; string n = str(cpu.s[ES], cpu.w(DI)); size_t k = n.find_last_of("\\/:"); if (k != string::npos) n = n.substr(k + 1); fs::rename(p, save_ / up(n), ec); ret(!ec, ec ? 2 : 0); break; }
    case 0x57: cpu.w(CX) = 0x6000; cpu.w(DX) = 0x1C21; ret(true, 0); break; case 0x58: ret(true, 0); break; case 0x50: psp_ = bx; break; case 0x51: case 0x62: cpu.w(BX) = psp_; break; case 0x67: case 0x68: ret(true, 0); break; case 0x59: cpu.w(AX) = 2; break;
    default: unk("int21 " + hex(cpu.w(AX))); ret(false, 1);
    }
}
bool Machine::hle(uint8_t n) {
    if (aside_) { uint8_t ah = cpu.b(4); if (n == 0x10 || n == 0x33) { asideBad_ |= n == 0x10; return true; } if (n == 0x16 || n == 0x20 || n == 0xF5 || (n == 0x21 && (ah < 0x19 || ah == 0x3C || ah == 0x40 || ah == 0x41 || ah == 0x4C || ah == 0x56 || ah == 0x5B))) { asideBad_ = true; return true; } } // see look()
    if (n == 0xF5) { if (screenLoop()) cpu.touched(); return true; }
    if (!(n == 0x16 && (cpu.b(4) & 0xEF) == 1) && !(n == 0x21 && (cpu.b(4) == 0x2A || cpu.b(4) == 0x2C)) && !(n == 0x33 && (cpu.w(AX) == 3 || (cpu.w(AX) == 0xB && !mdx_ && !mdy_) || (cpu.w(AX) == 5 && !press_[cpu.w(BX) & 1][0]) || (cpu.w(AX) == 6 && !rel_[cpu.w(BX) & 1][0])))) cpu.touched(); // only looking at keyboard, mouse and clock is waiting
   
    switch (n) {
    case 0x08: { uint32_t t = cpu.rd(0, 0x46C, 4) + 1; cpu.wr(0, 0x46C, t, 4); break; }
    case 0xFE: isr_ &= isr_ - 1; break;
    case 0xF8: { string t = printObject(); uint16_t o = ringText(t); dot_ = !t.empty() && t.back() == '.' ? o : 0; cpu.w(AX) = o; cpu.w(DX) = 0xF100; break; }
    case 0xF6: commandLine(); break;
    case 0xF7: { uint16_t o = ringText(langEncode(german::number(int16_t(W(cpu.s[SS], cpu.w(SP) + 4))))); cpu.w(AX) = o; cpu.w(DX) = 0xF100; break; }
    case 0xF4: { uint16_t bp = cpu.w(BP), g = W(cpu.s[SS], bp + 8); cpu.w(SP) -= 0x1A; if (!aside_ && onText && g >= 0xF000 && g < 0xF100) onText(g & 0xFF, W(cpu.s[SS], bp + 6)); break; } // see watch()
    case 0xFB: curDs_ = cpu.s[DS]; break; // replaces the game's software pointer
    case 0xFD: { uint32_t sp = cpu.r[SP]; memcpy(cpu.r, cbR_, sizeof cbR_); cpu.r[SP] = sp; uint16_t cs = cpu.s[CS]; memcpy(cpu.s, cbSg_, sizeof cbSg_); cpu.s[CS] = cs; inCb_ = false; break; }
    case 0x09: keyIrq(); isr_ &= ~2; break; case 0x0A: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: isr_ &= isr_ - 1; break;
    case 0x10: video(); break; case 0x11: cpu.w(AX) = 0x0021; break; case 0x12: cpu.w(AX) = 640; break;
    case 0x15: if (cpu.b(4) == 0x86) cpu.cycles += (uint32_t(cpu.w(CX)) << 16 | cpu.w(DX)) * uint64_t(kCyclesPerMs) / 1000; else { cpu.b(4) = 0x86; if (cpu.b(4) == 0x88) cpu.w(AX) = 0; setCF(true); } break;
    case 0x16: return bios16(); case 0x1A: if (cpu.b(4) == 0) { cpu.w(CX) = W(0, 0x46E); cpu.w(DX) = W(0, 0x46C); cpu.b(0) = 0; } break;
    case 0x20: done_ = true; break;
    case 0x21: { uint8_t ah = cpu.b(4); if (ah == 7 || ah == 8 || ah == 1) return dosKey(ah == 1); if (ah == 6 && cpu.b(2) == 0xff) { bool k = dosKey(false); setZF(!k); if (!k) cpu.b(0) = 0; break; } if (ah == 6) { say(cpu.b(2)); break; } try { dos(); } catch (const fs::filesystem_error&) { unk("file system"); ret(false, 5); } break; }
    case 0x23: case 0x24: case 0x28: case 0x29: case 0x2A: break;
    case 0x2F: if (cpu.w(AX) == 0x1500) cpu.w(BX) = 0; else if ((cpu.w(AX) & 0xff) == 0) cpu.b(0) = 0; break;
    case 0x33: mouseInt(); break; case 0x67: cpu.b(4) = 0x84; break; case 0x00: done_ = true; exit_ = 255; unk("divide by zero"); break;
    default: unk("int " + hex(n));
    }
    return true;
}
// ---------------------------------------------------------------- built-in words of a language pack
uint16_t Machine::romText(const string& s) {
    auto i = rom_.find(s); if (i != rom_.end()) return i->second; if (romAt_ + s.size() + 1 > 0xDFF0) return 0;
    uint16_t o = romAt_ - 0; memcpy(&cpu.mem[0xF1000 + o], s.c_str(), s.size() + 1); romAt_ += uint16_t(s.size() + 1); return rom_[s] = o;
}
uint16_t Machine::ringText(const string& s) { cpu.touched(); size_t n = std::min<size_t>(s.size(), 200); if (ring_ + n + 1 > 0xEFE0) ring_ = 0xE000; uint16_t o = ring_; memcpy(&cpu.mem[0xF1000 + o], s.data(), n); cpu.mem[0xF1000 + o + n] = 0; ring_ += uint16_t(n + 1); return o; }
void Machine::initWords(const std::vector<uint8_t>& x, uint16_t ld) {
    if (x.size() < 0x4BF00) return; const uint32_t dg = 0x44C70, hdr = 0x7200; dg_ = uint16_t(ld + (dg - hdr) / 16); const uint32_t kSaveFull = 0x359aa, kSaveOver = 0x359ef; saveFull_ = kSaveFull - hdr + ld * 16u; saveOver_ = kSaveOver - hdr + ld * 16u; // the two questions of the save dialog have a segment of their own
    uint32_t po = ld * 16 + 0x3B82 - 0x1220; static const uint8_t sig[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xB8, 0x00, 0x57, 0x56, 0x2B, 0xC0}; if (memcmp(&cpu.mem[po], sig, sizeof sig)) return;
    auto put1 = [&](uint32_t a, const string& en, const string& t) { // "\x01" parts the wording for "in" from the one for "on"
        size_t alt = t.find('\x01'), c = en.find("%c"); uint32_t at = a - hdr + ld * 16u; uint16_t o = romText(t.substr(0, alt)); if (!o) return; words_[at] = o;
        if (alt != string::npos && c != string::npos) onWords_[at] = {romText(t.substr(alt + 1)), uint16_t(4 + 4 * std::count(en.begin(), en.begin() + long(c), '%'))}; };
    for (uint32_t a = 0x44CB4; a < 0x4BF00;) { uint32_t e = a; while (e < 0x4BF00 && x[e]) e++; uint32_t b = e; while (b > a && ((x[b - 1] >= 32 && x[b - 1] < 127) || (x[b - 1] >= 9 && x[b - 1] <= 11) || x[b - 1] == 20)) b--;
        if (b < e) { char k[12]; snprintf(k, 12, "@%x", b); string en(reinterpret_cast<const char*>(&x[b]), e - b); if (!pack_.verbs.count(k)) { auto i = pack_.strings.find(en); if (i != pack_.strings.end()) put1(b, en, i->second); } } a = e + 1; }
    for (auto& i : pack_.strings) if (i.first[0] == '@' && i.first.size() == 6) { uint32_t a = uint32_t(strtoul(i.first.c_str() + 1, nullptr, 16)); if ((a >= 0x44CB4 && a < 0x4BF00) || a == kSaveFull || a == kSaveOver) put1(a, string(reinterpret_cast<const char*>(&x[a]), strnlen(reinterpret_cast<const char*>(&x[a]), 200)), i.second); }
    // print_obj(flags, object, verb): fetch the name with the game's own functions, then build the German phrase
    auto seg = [&](uint16_t s) { return uint16_t(s - 0x122 + ld); }; std::vector<uint8_t> c = {0x55, 0x8B, 0xEC};
    auto put = [&](std::initializer_list<int> l) { for (int v : l) c.push_back(uint8_t(v)); }; auto call = [&](uint16_t s, uint16_t o) { s = seg(s); put({0x9A, o & 255, o >> 8, s & 255, s >> 8}); };
    put({0x83, 0x7E, 0x08, 0x00, 0x75, 0x05, 0x33, 0xC0, 0x99, 0x5D, 0xCB, 0xFF, 0x76, 0x08}); call(0x182, 0x36); put({0x59, 0x52, 0x50}); call(0x303, 0x5C4); put({0x83, 0xC4, 0x04, 0x52, 0x50, 0xB8, 1, 0, 0x50, 0xFF, 0x76, 0x08}); call(0x182, 0x2AE); put({0x83, 0xC4, 0x04, 0x58, 0x5A, 0xF1, 0xF8,
        0xF6, 0x46, 0x06, 0x80, 0x74, 0x0D, 0x52, 0x50}); call(0x1874, 0x148E); put({0x83, 0xC4, 0x04, 0x33, 0xC0, 0x99}); put({0x5D, 0xCB});
    memcpy(&cpu.mem[po], c.data(), c.size()); cpu.frames = true;
}
void Machine::nameBlock(uint16_t s, uint16_t o, int n) {
    names_ = s; uint32_t base = Cpu::lin(s, o);
    for (int p = 0; p < n;) { string t(reinterpret_cast<const char*>(&cpu.mem[base + p])); auto i = pack_.objects.find(t); if (i != pack_.objects.end()) if (uint16_t a = romText(german::name(i->second, german::Bare, german::Nom))) { words_[base + p] = a; nameOf_[a] = i->second; } p += int(t.size()) + 1; }
}
int Machine::argBytes(uint16_t ip, uint16_t cs) {
    static const uint8_t back0[] = {0x2E, 0xC6, 0x06, 0xE1, 0x39, 0xFF}; // called through the overlay manager: the real return address is on its own stack
    if (!memcmp(&cpu.mem[Cpu::lin(cs, ip)], back0, sizeof back0)) { uint16_t o = W(cs, 0x3952), g = W(cs, 0x3954), mgr = cs; if (o < 10) return 4; ip = W(g, uint16_t(o - 10)); cs = W(g, uint16_t(o - 8)); const uint8_t* at = &cpu.mem[Cpu::lin(cs, uint16_t(ip - 5))]; if (at[0] != 0x9A) return 4; at = &cpu.mem[Cpu::lin(uint16_t(at[3] | at[4] << 8), uint16_t(at[1] | at[2] << 8))]; if (at[0] != 0x9A || (at[3] | at[4] << 8) != mgr) return 4; } // pushed out of memory meanwhile: only the first argument is certain
    auto back = [&](int n) { return cpu.mem[Cpu::lin(cs, uint16_t(ip - n))]; }; // a near call has no segment on the stack, then this is no return address
    if (back(5) != 0x9A && !(back(3) == 0xE8 && back(4) == 0x0E) && !(back(4) == 0xFF && (back(3) & 0x38) == 0x18) && !(back(3) == 0xFF && (back(2) & 0x38) == 0x18)) return 0;
    for (int n = 0; n < 12; n++) { const uint8_t* c = &cpu.mem[Cpu::lin(cs, ip)];
        if (c[0] == 0x83 && c[1] == 0xC4) return c[2]; if (c[0] == 0x81 && c[1] == 0xC4) return c[2] | c[3] << 8;
        if (c[0] >= 0x58 && c[0] <= 0x5B) { int m = 0; while (c[m] >= 0x58 && c[m] <= 0x5B) m++; return m * 2; }
        if (c[0] == 0xEB) ip = uint16_t(ip + 2 + int8_t(c[1])); else if (c[0] == 0xE9) ip = uint16_t(ip + 3 + (c[1] | c[2] << 8));
        else if (c[0] == 0x89 || c[0] == 0x8B || c[0] == 0xC7 || c[0] == 0x0B || c[0] == 0x3D || (c[0] & 0xF8) == 0xB8) { int md = c[1] >> 6, rm = c[1] & 7; ip = uint16_t(ip + ((c[0] & 0xF8) == 0xB8 || c[0] == 0x3D ? 3 : 2 + (md == 1 ? 1 : md == 2 || (md == 0 && rm == 6) ? 2 : 0) + (c[0] == 0xC7 ? 2 : 0))); if (c[0] == 0x8B && c[1] == 0xE5) break; }
        else break; }
    if (cs == uint16_t(dg_ - (0x44C70 - 0x7200) / 16 + 0x7E8)) return 0; // inside the C library what follows is its own business
    auto isPush = [&](int n) { return back(n) == 0xFF && (back(n - 1) & 0x38) == 0x30; }; uint8_t q = back(6); // no "add sp": there are arguments only if something was pushed right before
    return (q & 0xF8) == 0x50 || (q & 0xE7) == 6 || isPush(7) || isPush(8) || isPush(9) ? 28 : 0;
}
void Machine::copying() { // object names that the compiler's inlined strcpy takes straight from the table, such as the label under the mouse pointer
    uint16_t g = cpu.s[ES]; if (!names_ || g != names_) return; auto i = words_.find(Cpu::lin(g, cpu.w(DI))); if (i == words_.end()) return;
    const uint8_t* c = &cpu.mem[Cpu::lin(cpu.s[CS], cpu.ip)]; for (int d : {0x2D, 0x201}) if (c[d - 2] == 0xF1 && c[d - 1] == 0xF6) return; // the command line is translated as a whole
    int n = 4; if (c[n] == 0x8B && c[n + 1] == 0xD9) n += 2; else if (c[n] == 0x51) n++; if (c[n] != 0x87 || c[n + 1] != 0xFE || (c[n + 2] != 0x1E && c[n + 2] != 0x16)) return;
    if (c[n + 3] == 0x52) cpu.w(DX) = 0xF100; else if (c[n + 3] != 0x06) return; cpu.s[ES] = 0xF100; cpu.w(DI) = i->second;
}
void Machine::enterFrame() { // far pointers to known words among the arguments -> their translation
    uint16_t bp = cpu.w(BP), ss = cpu.s[SS]; if (bp > 0xFFC0) return; const uint8_t* p = &cpu.mem[Cpu::lin(ss, bp)];
    { const uint8_t* c = &cpu.mem[Cpu::lin(cpu.s[CS], cpu.ip)]; uint16_t low = bp; if (c[0] == 0x83 && c[1] == 0xEC) { low -= c[2]; c += 3; } else if (c[0] == 0x81 && c[1] == 0xEC) { low -= c[2] | c[3] << 8; c += 4; } while (*c == 0x56 || *c == 0x57 || *c == 0x1E) { low -= 2; c++; } frameLow_[bp] = low; }
    uint16_t up = p[0] | p[1] << 8; int room = up > bp && frameLow_[up] && frameLow_[up] <= up ? std::max(0, frameLow_[up] - bp) : 34; // local variables of the caller start here
    if (dot_) for (int k = 10; k < 34 && k + 2 < room + 4; k += 2) if ((p[k] | p[k + 1] << 8) == dot_ && (p[k + 2] | p[k + 3] << 8) == 0xF100) { // "%s." came with the name, but in German the sentence may go on behind it
        uint16_t fo = p[6] | p[7] << 8, fg = p[8] | p[9] << 8; string f; if (fg >= 0xF000 && fg < 0xF100) { for (auto& t : pack_.texts) if (t.group == (fg & 0xFF) && t.index == fo) { f = t.text; break; } } else if (fg == 0xF100) f = reinterpret_cast<const char*>(&cpu.mem[0xF1000 + fo]); else if (fg == dg_) { auto i = words_.find(Cpu::lin(fg, fo)); if (i != words_.end()) f = reinterpret_cast<const char*>(&cpu.mem[0xF1000 + i->second]); }
        size_t a = f.rfind('%'); if (a == string::npos || f.size() > 190) break; a++; while (a < f.size() && !isalpha(uint8_t(f[a]))) a++; while (a < f.size() && isalpha(uint8_t(f[a])) && !strchr("sdcun", f[a])) a++;
        bool more = false; for (size_t i = a + 1; i < f.size(); i++) more |= isalpha(uint8_t(f[i])) != 0; if (!more || strchr(".!?\"", f.back())) { dot_ = 0; break; }
        char* n = reinterpret_cast<char*>(&cpu.mem[0xF1000 + dot_]); n[strlen(n) - 1] = 0; dot_ = 0; uint16_t o = ringText(f + "."); SW(ss, bp + 6, o); SW(ss, bp + 8, 0xF100); break; }
    int end = -1; // the arguments end where the caller's "add sp, n" says; what lies behind belongs to the caller
    for (int k = 6; k < 64 && (k < 34 || k < room) && (end < 0 || k + 2 < end); k += 2) { uint16_t g = p[k + 2] | p[k + 3] << 8; if (!g) continue; uint32_t at = Cpu::lin(g, p[k] | p[k + 1] << 8); if (g != dg_ && g != names_ && at != saveFull_ && at != saveOver_) continue; auto i = words_.find(at); if (i != words_.end()) { if (end < 0) { end = 6 + argBytes(p[2] | p[3] << 8, p[4] | p[5] << 8); if (end > room) end = room; if (k + 2 >= end) break; } uint16_t to = i->second; if (!onWords_.empty()) { auto q = onWords_.find(i->first); if (q != onWords_.end() && (W(ss, bp + k + q->second.second) & 0xff) == 'o') to = q->second.first; } SW(ss, bp + k, to); SW(ss, bp + k + 2, 0xF100); } }
}
string Machine::printObject() {
    uint16_t bp = cpu.w(BP), ss = cpu.s[SS], flags = W(ss, bp + 6), obj = W(ss, bp + 8); bool verb = flags & 0x40, cap = flags & 0x10; int mode = flags & 7;
    auto cstr = [&](uint16_t g, uint16_t o) { string r; while (r.size() < 150) { uint8_t c = cpu.rd(g, o++, 1); if (!c) break; r += char(c); } return r; };
    uint32_t na = Cpu::lin(cpu.w(DX), cpu.w(AX)); string en = cstr(cpu.w(DX), cpu.w(AX)), entry; (void)na; auto it = pack_.objects.find(en); if (cpu.w(DX) == 0xF100 && nameOf_.count(cpu.w(AX))) entry = nameOf_[cpu.w(AX)]; else entry = it != pack_.objects.end() ? it->second : "- " + en;
    auto who = [&](uint16_t ptr, uint16_t off) { return W(W(dg_, ptr), off) == obj; }; bool you = who(0x78B0, 0x21F8) || who(0x78B2, 0x21FA); char g = entry.size() > 1 && entry[1] == ' ' ? entry[0] : '-';
    string r; bool nom = verb || cap; if (mode >= german::Subject) r = langEncode(german::pronoun(g, mode, you)); else if (mode) r = german::name(entry, mode, nom ? german::Nom : german::Acc);
    if (verb) { uint16_t o = W(ss, bp + 10), s = W(ss, bp + 12); string v = s ? cstr(s, o) : ""; if (!v.empty()) { char k[12]; snprintf(k, 12, "@%x", 0x44C70 + o); auto q = pack_.verbs.end(); if (s == dg_) q = pack_.verbs.find(k); if (q == pack_.verbs.end()) q = pack_.verbs.find(v); if (q != pack_.verbs.end()) { const string& f = q->second; size_t a = f.find('|'), b = f.find('|', a + 1); v = you ? f.substr(0, a) : g == 'p' ? f.substr(b + 1) : f.substr(a + 1, b - a - 1); } r += (r.empty() ? "" : " ") + v; } }
    if (r.empty()) return r; if (cap) { static const char lo[] = "{|}", up[] = "^=@"; if (const char* k = strchr(lo, r[0])) r[0] = up[k - lo]; else r[0] = char(toupper(uint8_t(r[0]))); } else r = " " + r;
    if (flags & 0x20) r += "."; return r;
}
// The game has just written "Open the storage cabinet" or "Put the nail in the box" to its buffer.
void Machine::commandLine() {
    uint16_t bp = cpu.w(BP), ss = cpu.s[SS], o = W(ss, bp + 12), g = W(ss, bp + 14); string s; for (uint16_t p = o; s.size() < 150;) { uint8_t c = cpu.rd(g, p++, 1); if (!c) break; s += char(c); }
    struct Obj { size_t at, end; const string* de; int mode; }; std::vector<Obj> ob; // objects, longest names first
    for (size_t i = 0; i < s.size() && ob.size() < 2; i++) { if (s[i] != ' ') continue; Obj b{0, 0, nullptr, german::Bare};
        for (int m = 0; m < 3; m++) { static const char* const art[] = {" the ", " a ", " "}; size_t l = strlen(art[m]); if (s.compare(i, l, art[m])) continue; for (size_t e = s.size(); e > i + l; e--) { if (e < s.size() && s[e] != ' ') continue; auto q = pack_.objects.find(s.substr(i + l, e - i - l)); if (q != pack_.objects.end()) { b = {i, e, &q->second, m == 0 ? german::The : m == 1 ? german::A : german::Bare}; break; } } if (b.de) break; }
        if (b.de) { ob.push_back(b); i = b.end - 1; } }
    string verb = s.substr(0, ob.empty() ? s.size() : ob[0].at), prep, key; if (!ob.empty()) { size_t e = ob.size() > 1 ? ob[1].at : s.size(); if (e > ob[0].end) prep = s.substr(ob[0].end + 1, e - ob[0].end - 1); }
    key = prep.empty() ? verb : verb + "|" + prep; auto q = pack_.commands.find(key); string t; if (q != pack_.commands.end()) t = q->second; else { auto v = pack_.strings.find(verb); if (v == pack_.strings.end()) return; t = v->second + (ob.empty() ? "" : " {1}"); if (!prep.empty()) { auto r = pack_.strings.find(prep); t += " " + (r != pack_.strings.end() ? r->second : prep); if (ob.size() > 1) t += " {2}"; } }
    for (int i = 0; i < 2; i++) for (int d = 0; d < 2; d++) { string k = "{" + std::to_string(i + 1) + (d ? "d}" : "}"); size_t p = t.find(k); if (p != string::npos) t.replace(p, k.size(), i < int(ob.size()) ? german::name(*ob[i].de, ob[i].mode, d ? german::Dat : german::Acc) : ""); }
    while (!t.empty() && t.back() == ' ') t.pop_back(); if (t.size() > 78) t.resize(78); for (size_t i = 0; i <= t.size(); i++) cpu.wr(g, uint16_t(o + i), i < t.size() ? uint8_t(t[i]) : 0, 1);
}
