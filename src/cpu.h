#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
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
    Bus* bus = nullptr; uint64_t cycles = 0; bool halted = false, frames = false; const char* fault = nullptr; uint8_t faultOp = 0;

    uint16_t& w(int i) { return *reinterpret_cast<uint16_t*>(&r[i]); }
    uint8_t& b(int i) { return reinterpret_cast<uint8_t*>(&r[i & 3])[i >> 2]; }
    static uint32_t lin(uint16_t sg, uint32_t o) { return ((uint32_t(sg) << 4) + (o & 0xffff)) & 0xfffff; }
    uint8_t rb(uint32_t a) { return (a >> 16) == 0xA ? bus->vread(a) : mem[a]; }
    void wb(uint32_t a, uint8_t v) { if ((a >> 16) == 0xA) bus->vwrite(a, v); else if (a < 0xF0000) mem[a] = v; }
    uint32_t rd(uint16_t sg, uint32_t o, int z) {
        uint32_t v = 0;
        if ((o & 0xffff) + z <= 0x10000) { uint32_t a = lin(sg, o); if ((a >> 16) != 0xA && a + z <= 0x100000) { memcpy(&v, &mem[a], z); return v; } }
        for (int i = 0; i < z; i++) v |= uint32_t(rb(lin(sg, o + i))) << (8 * i);
        return v;
    }
    void wr(uint16_t sg, uint32_t o, uint32_t v, int z) { uint32_t a = lin(sg, o); if (a < 0x9FFF0 && (o & 0xffff) + z <= 0x10000) { if (z == 2) { mem[a] = v; mem[a + 1] = v >> 8; } else if (z == 1) mem[a] = v; else memcpy(&mem[a], &v, 4); return; } for (int i = 0; i < z; i++) wb(lin(sg, o + i), v >> (8 * i)); }
    void push(uint32_t v, int z = 2) { w(SP) -= z; wr(s[SS], w(SP), v, z); }
    uint32_t pop(int z = 2) { uint32_t v = rd(s[SS], w(SP), z); w(SP) += z; return v; }
    void interrupt(uint8_t n) {
        push(fl | 2); push(s[CS]); push(ip); fl &= ~(IF | TF);
        ip = rd(0, n * 4, 2); s[CS] = rd(0, n * 4 + 2, 2); halted = false;
    }
    void step();
private:
    int opz = 2; bool a32 = false; int segov = -1, rep = 0;
    int mod = 0, reg = 0, rm = 0; uint16_t es_ = 0; uint32_t eo = 0;
    uint32_t fetch(int z) { const uint8_t* p = &mem[lin(s[CS], ip)]; ip += z; return z == 1 ? *p : z == 2 ? p[0] | p[1] << 8 : p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
    void modrm();
    uint32_t getr(int i, int z) { return z == 1 ? b(i) : z == 2 ? w(i) : r[i]; }
    void setr(int i, uint32_t v, int z) { if (z == 1) b(i) = v; else if (z == 2) w(i) = v; else r[i] = v; }
    uint32_t gete(int z) { return mod == 3 ? getr(rm, z) : rd(es_, eo, z); }
    void sete(uint32_t v, int z) { if (mod == 3) setr(rm, v, z); else wr(es_, eo, v, z); }
    void f(int m, bool c) { if (c) fl |= m; else fl &= ~m; }
    void szp(uint32_t v, int z);
    uint32_t alu(int op, uint32_t a, uint32_t b, int z);
    uint32_t shift(int op, uint32_t v, int n, int z);
    uint32_t incdec(uint32_t v, bool dec, int z);
    bool cond(int c); void str(uint8_t op); void op0f(); void grp3(int z);
};
