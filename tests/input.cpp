// Arrow keys as diagonals, the controller assignment, and changing the music on the MPU-401.
#include "../src/mpu.h"
#include "../src/pad.h"
#include "../src/steps.h"
#include <cstdio>
#include <functional>
#include <set>
static int bad = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); bad += !ok; }
struct Ev { uint64_t t; int dir; };
static std::vector<int> walk(std::vector<Ev> ev, uint64_t end) {
    Steps s(50, 400, 90); std::vector<int> out; size_t i = 0;
    for (uint64_t t = 1000; t < 1000 + end; t += 8) { while (i < ev.size() && ev[i].t + 1000 <= t) if (int k = s.change(ev[i++].dir, t)) out.push_back(k); if (int k = s.tick(t)) out.push_back(k); }
    return out;
}
using V = std::vector<int>;
// A host like a game driver: answers each track request with the next event of that track.
struct Host {
    Mpu m; int tune = 0; size_t pos[8] = {}; bool ended = false; int events = 0;
    void cmd(uint8_t c) { m.write(0x331, c); if (m.read() != 0xFE) check(false, "acknowledge"); }
    void stop() { cmd(0x05); }
    void play(int n) { tune = n; ended = false; events = 0; for (auto& p : pos) p = 0; cmd(0xB8); cmd(0xE0); m.write(0x330, 120); cmd(0xEC); m.write(0x330, 0x0F); cmd(0x0A); }
    void answer() { while (m.irq) { int r = m.read(); if (r == 0xFC) { ended = true; continue; } if (r < 0xF0 || r > 0xF7) continue; int t = r & 7;
        if (pos[t] == 40) { m.write(0x330, 0); m.write(0x330, 0xFC); pos[t]++; } else if (pos[t] < 40) { pos[t]++; for (int b : {10, 0x90 | (tune * 4 + t), 60, 100}) m.write(0x330, uint8_t(b)); events++; } } }
    void run(int ms, bool irq) { for (int i = 0; i < ms; i++) { m.advance(1000); if (irq) answer(); } }
};
int main() {
    check(walk({{0, 1}, {20, 0}}, 1000) == V{0x48}, "a tap is one step");
    check(walk({{0, 1}, {30, 9}, {200, 8}, {230, 0}}, 1000) == V{0x49}, "two arrows are one diagonal step, without extra steps");
    check(walk({{0, 4}, {10, 6}, {20, 0}}, 1000) == V{0x4F}, "a very short diagonal tap");
    check(walk({{0, 5}, {100, 0}}, 500) == V{0x47} && walk({{0, 10}, {100, 0}}, 500) == V{0x51}, "the other diagonals");
    auto h = walk({{0, 1}, {1000, 0}}, 2000); check(h.size() > 5 && h.size() < 9 && std::set<int>(h.begin(), h.end()).size() == 1, "holding an arrow keeps walking");
    h = walk({{0, 1}, {600, 9}, {1200, 0}}, 2000); check(h.front() == 0x48 && h.back() == 0x49, "changing to a diagonal while walking");
    check(walk({{0, 3}, {500, 0}}, 1000).empty(), "opposite arrows cancel out");
    for (int late : {0, 90, 200}) { // the change of tune comes while requests are still waiting for the host
        Host a; a.play(1); a.run(700, true); a.run(late, false); a.stop(); a.play(2); a.m.midi.clear(); a.run(6000, true);
        std::multiset<int> on; for (size_t i = 0; i + 2 < a.m.midi.size(); i += 3) on.insert(a.m.midi[i]);
        bool ok = a.ended && a.events == 160 && on.size() == 160; for (int t = 0; t < 4; t++) ok &= on.count(0x98 + t) == 40;
        char s[80]; snprintf(s, 80, "new tune is complete, %d ms late", late); check(ok, s);
    }
    { Host a; a.play(1); for (int i = 0; i < 6000; i++) { a.m.advance(1000); if (a.pos[0] + a.pos[1] + a.pos[2] + a.pos[3] < 164) a.answer(); } a.stop(); a.play(2); a.answer(); check(!a.ended, "the end of the old tune does not end the new one"); }
    { // the host forgets a request: without asking again the piece would stand still
        Host a; a.play(1); a.run(700, true); bool lost = false; for (int i = 0; i < 2000 && !lost; i++) { a.m.advance(1000); if (a.m.irq) { a.m.read(); lost = true; } } int before = a.events; a.run(400, true); bool stood = a.events == before; a.run(7000, true);
        check(lost && stood && a.ended && a.events == 160 && a.m.repeats == 1, "a lost request is made again"); }
    { // a piece with settings, eight tracks of notes and four empty tracks has to come out with eight
        V f = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 13, 0, 96}; auto add = [&](V t) { for (int c : {int('M'), int('T'), int('r'), int('k'), 0, 0, 0, int(t.size())}) f.push_back(c); f.insert(f.end(), t.begin(), t.end()); };
        add({0, 0xFF, 0x51, 3, 7, 0xA1, 0x20, 0, 0xFF, 0x2F, 0}); for (int i = 1; i < 9; i++) { V t = {0, 0x90 | i, 60, 100}; for (int q = 0; q < 12; q++) for (int c : {10, 60, 0}) t.push_back(c); for (int c : {0, 0xFF, 0x2F, 0}) t.push_back(c); add(t); } for (int i = 0; i < 4; i++) add({0, 0xFF, 3, 1, 'x', 0, 0xFF, 0x2F, 0});
        std::vector<uint8_t> b(f.begin(), f.end()), same = b; size_t n = b.size(); bool ok = Mpu::fitTracks(b, n) && b.size() == n && b[11] == 8 && b[21] == 7 + 44 && b[24] == 0x51 && b[30] == 0x91 && b[33 + 40] == 'M' && b[33 + 40 + 9] == 0x92;
        check(ok, "a piece with too many tracks is joined"); same[11] = 8; auto was = same; check(!Mpu::fitTracks(same, n) && same == was, "other pieces stay as they are"); same.assign(40, 0); check(!Mpu::fitTracks(same, 40), "other files too"); }
    { // controller
        PadMap p, q; p.act[0] = A_DATE; p.act[PadMap::kBack] = A_NONE; p.act[PadMap::kRT] = A_UP; p.task[1] = K_WALK; p.speed[0] = 17; p.dead = 30; p.curve = 0; std::string t = p.save(); size_t at = 0, e;
        while ((e = t.find('\n', at)) != std::string::npos) { std::string l = t.substr(at, e - at); size_t i = l.find('='); q.load(l.substr(0, i), l.substr(i + 1)); at = e + 1; }
        check(q.save() == t && !memcmp(&p, &q, sizeof p), "controller settings survive saving and loading"); q.load("pad_a", "nonsense"); q.load("pad_speed_l", "999"); q.load("pad_deadzone", "-4"); check(q.act[0] == A_DATE && q.speed[0] == 20 && q.dead == 5 && !q.load("music", "3"), "broken controller settings do no harm");
        check(p.walking(1u << PadMap::kRT | 1u << 14) == 9 && p.holding(1, A_DATE) && !p.holding(2, A_DATE), "buttons walk, two together are a diagonal"); check(PadMap::rescue(1u << 4 | 1u << 6, 6) && PadMap::rescue(1u << 4 | 1u << 6, 4) && !PadMap::rescue(1u << 4, 4) && !PadMap::rescue(1u << 4 | 1u << 6 | 1, 0), "Back and Start together open the settings");
        { PadMap o; o.act[1] = A_RCLICK; o.act[3] = A_GAMEMENU; o.act[9] = A_PGUP; o.act[10] = A_CLICK; o.act[8] = A_ESC; o.upgrade(); bool ok = o.act[1] == A_ESC && o.act[3] == A_RCLICK && o.act[9] == A_SLOW && o.act[8] == A_AUTOALL && o.act[10] == A_CLICK && o.layout == 2; o.act[1] = A_RCLICK; o.upgrade(); check(ok && o.act[1] == A_RCLICK, "old default buttons move to the new ones once, own choices stay"); }
        PadMap d; auto v = [&](int i, float x, float y, bool slow = false) { float a = 0, b = 0; d.move(i, x, y, slow, a, b); return std::hypot(a, b); }; auto near = [](float a, float b) { return std::fabs(a - b) < 0.5f; };
        check(v(0, 0.14f, 0) == 0 && near(v(0, 1, 0), 500) && near(v(0, 0.8f, 0.8f), 500) && near(v(1, 0, -1), 200) && near(v(0, 1, 0, true), 125) && v(0, 0.5f, 0) < 120, "pointer speed"); d.speed[0] = 20; check(near(v(0, 1, 0), 1000), "pointer speed can be raised"); d.task[0] = K_OFF; check(v(0, 1, 0) == 0, "a stick can be switched off");
        check(PadMap::dirs(0, -1, 0.15f) == 1 && PadMap::dirs(1, 0.1f, 0.15f) == 8 && PadMap::dirs(-0.7f, 0.7f, 0.15f) == 6 && PadMap::dirs(0.2f, 0.2f, 0.15f) == 0, "a stick walks in eight directions"); }
    return bad ? 1 : 0;
}
