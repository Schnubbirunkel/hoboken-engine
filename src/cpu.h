#pragma once
#include <cstdint>
#include <cstring>
#include <tuple>
#include <utility>
#include <vector>
#ifdef _MSC_VER
#define HOT __forceinline
#else
#define HOT inline __attribute__((always_inline))
#endif
// 16-bit real-mode x86 interpreter (186 + the 386 real-mode subset).
struct Bus {
    virtual uint8_t vread(uint32_t a) = 0;              // A0000-AFFFF
    virtual void vwrite(uint32_t a, uint8_t v) = 0;
    virtual uint32_t in(uint16_t port, int size) = 0;
    virtual void out(uint16_t port, uint32_t v, int size) = 0;
    virtual void frame() {}                             // a function with a stack frame was entered
    virtual void copying() {}                           // an inlined strcpy or strcat starts to measure its source, ES:DI
    virtual bool hle(uint8_t n) = 0;                    // false = not ready, retry
};
enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS, FS, GS };
enum { CF = 1, PF = 4, AF = 16, ZF = 64, SF = 128, TF = 256, IF = 512, DF = 1024, OF = 2048 };
struct Cpu {
    uint32_t r[8] = {}; uint16_t s[6] = {}; uint16_t ip = 0; uint32_t fl = 2;
    std::vector<uint8_t> mem = std::vector<uint8_t>(0x110000);
    Bus* bus = nullptr; uint64_t cycles = 0; uint32_t cost = 1; /* cycles per instruction */ bool halted = false, frames = false; const char* fault = nullptr; uint8_t faultOp = 0;

    uint16_t& w(int i) { return *reinterpret_cast<uint16_t*>(&r[i]); }
    uint8_t& b(int i) { return reinterpret_cast<uint8_t*>(&r[i & 3])[i >> 2]; }
    static uint32_t lin(uint16_t sg, uint32_t o) { return ((uint32_t(sg) << 4) + (o & 0xffff)) & 0xfffff; }
    uint8_t rb(uint32_t a) { return (a >> 16) == 0xA ? bus->vread(a) : mem[a]; }
    void wb(uint32_t a, uint8_t v) { if ((a >> 16) == 0xA) bus->vwrite(a, v); else if (a < 0xF0000) mem[a] = v; }
    static uint32_t load(const uint8_t* p, int z) { if (z == 2) { uint16_t v; memcpy(&v, p, 2); return v; } if (z == 1) return *p; uint32_t v; memcpy(&v, p, 4); return v; }
    HOT uint32_t rd(uint16_t sg, uint32_t o, int z) { o &= 0xffff; uint32_t a = (uint32_t(sg) << 4) + o; if ((a < rdTop || (a >= 0xB0000 && a < 0xFFFF0)) && o + z <= 0x10000) return load(mem.data() + a, z); return rdSlow(sg, o, z); }
    HOT void wr(uint16_t sg, uint32_t o, uint32_t v, int z) {
        o &= 0xffff; uint32_t a = (uint32_t(sg) << 4) + o;
        if (a < wrTop && o + z <= 0x10000) { uint8_t* p = mem.data() + a; if (z == 2) { uint16_t x = uint16_t(v); memcpy(p, &x, 2); } else if (z == 1) *p = uint8_t(v); else memcpy(p, &v, 4); } else wrSlow(sg, o, v, z);
    }
    uint32_t rdSlow(uint16_t sg, uint32_t o, int z); void wrSlow(uint16_t sg, uint32_t o, uint32_t v, int z);
    void push(uint32_t v, int z = 2) { w(SP) -= z; wr(s[SS], w(SP), v, z); }
    uint32_t pop(int z = 2) { uint32_t v = rd(s[SS], w(SP), z); w(SP) += z; return v; }
    void interrupt(uint8_t n) {
        push(fl | 2); push(s[CS]); push(ip); fl &= ~(IF | TF);
        ip = rd(0, n * 4, 2); s[CS] = rd(0, n * 4 + 2, 2); halted = false;
    }
    void step();
    // Runs up to n instructions; stops early when something outside has to be looked at.
    // Looks for a loop that only waits: registers and memory return to the same state without touching the hardware.
    // Runs up to n instructions or until the given cycle; true = nothing changes any more until the next interrupt.
    bool waiting(int n, uint64_t until, const uint8_t& irr, const uint16_t& pend, const bool& done);
    // After waiting() said yes: an interrupt may come and go without waking the loop, as long as it changes nothing that the loop reads.
    void guard(bool on) { guarded = on; disturbed = false; wrTop = on ? 0 : 0x9FFF0; }
    bool woken() const { return disturbed; }
    bool resting() const { return ip == restIp && fl == restFl && !memcmp(restR, r, sizeof r) && !memcmp(restS, s, sizeof s); }
    void touched() { spoilt = true; }                   // something happened that the registers and memory do not show
    // Runs part of the program on the side: afterwards registers, memory and time are as before. May be called from hle().
    template <class F> void aside(F run) {
        std::vector<uint8_t> m = mem; uint32_t r0[8]; uint16_t s0[6]; memcpy(r0, r, sizeof r); memcpy(s0, s, sizeof s); auto keep = std::make_tuple(ip, fl, cycles, halted, fault, faultOp, rdTop, wrTop, guarded, disturbed, watch, opz, a32, segov, rep, mod, reg, rm, es_, eo);
        rdTop = wrTop = 0x9FFF0; guarded = watch = false; run();
        memcpy(mem.data(), m.data(), m.size()); memcpy(r, r0, sizeof r); memcpy(s, s0, sizeof s); std::tie(ip, fl, cycles, halted, fault, faultOp, rdTop, wrTop, guarded, disturbed, watch, opz, a32, segov, rep, mod, reg, rm, es_, eo) = keep;
    }
    int burst(int n, const uint8_t& irr, const uint16_t& pend, const bool& done);
private:
    uint32_t rdTop = 0x9FFF0, wrTop = 0x9FFF0; uint32_t restR[8] = {}, restFl = 0; uint16_t restS[6] = {}, restIp = 0; bool guarded = false, disturbed = false;
    std::vector<uint32_t> needs, made; uint32_t round = 0; // per byte: last round in which the loop read it before writing it, or wrote it
    bool watch = false, spoilt = false; std::vector<std::pair<uint32_t, uint8_t>> log; // writes while looking for a waiting loop
    int opz = 2; bool a32 = false; int segov = -1, rep = 0;
    int mod = 0, reg = 0, rm = 0; uint16_t es_ = 0; uint32_t eo = 0;
    HOT uint32_t fetch(int z) { const uint8_t* p = mem.data() + lin(s[CS], ip); ip += z; return load(p, z); }
    HOT void one();
    template <int OZ> void exec(uint8_t op, uint16_t ip0);
    template <int K, int Z> HOT uint32_t aluT(uint32_t a, uint32_t b);
    template <int K, int OZ> HOT void aluOp(int form);
    template <int Z> HOT uint32_t incdecT(uint32_t v, bool dec);
    HOT void modrm();
    uint32_t getr(int i, int z) { return z == 1 ? b(i) : z == 2 ? w(i) : r[i]; }
    void setr(int i, uint32_t v, int z) { if (z == 1) b(i) = v; else if (z == 2) w(i) = v; else r[i] = v; }
    uint32_t gete(int z) { return mod == 3 ? getr(rm, z) : rd(es_, eo, z); }
    void sete(uint32_t v, int z) { if (mod == 3) setr(rm, v, z); else wr(es_, eo, v, z); }
    void f(int m, bool c) { if (c) fl |= m; else fl &= ~m; }
    HOT void szp(uint32_t v, int z);
    uint32_t alu(int op, uint32_t a, uint32_t b, int z);
    uint32_t shift(int op, uint32_t v, int n, int z);
    uint32_t incdec(uint32_t v, bool dec, int z);
    HOT bool cond(int c); void str(uint8_t op); void op0f(); void grp3(int z);
};
