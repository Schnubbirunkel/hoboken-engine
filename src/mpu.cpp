#include "mpu.h"
#include <algorithm>
void Mpu::reset() { for (auto& t : t_) t = Track{}; in_.clear(); ask_.clear(); buf_.clear(); cur_ = -1; play_ = cond_ = toHost_ = uart_ = false; cmd_ = -1; wsd_ = 0; mask_ = 0; tempo_ = 100; rel_ = 0x40; base_ = 120; acc_ = 0; hostAcc_ = 0; std::fill(played_, played_ + 8, 0); }
uint8_t Mpu::read() { open_ = 0; if (in_.empty()) return 0xFE; uint8_t v = in_.front(); in_.pop_front(); irq = !in_.empty(); return v; }
// Stopping or starting withdraws what the host has not read yet. Otherwise a request or end mark of the old piece is taken for one of the new piece.
void Mpu::withdraw() { in_.erase(std::remove_if(in_.begin(), in_.end(), [](uint8_t v) { return (v >= 0xF0 && v <= 0xF9) || v == 0xFC; }), in_.end()); ask_.clear(); cur_ = -1; buf_.clear(); }
void Mpu::write(int port, uint8_t v) {
    open_ = 0;
    if (port & 1) { if (uart_ && v != 0xFF) return; in_.push_front(0xFE); irq = true; command(v); return; }   // acknowledge comes before queued requests
    if (uart_) { midi.push_back(v); return; }
    if (cmd_ >= 0) { uint8_t c = uint8_t(cmd_); cmd_ = -1; argument(c, v); if (c == 0xE0 && cur_ >= 0 && buf_.size() == 1) trackByte(0xF8); return; }   // a tempo change sent in place of a track event completes that event
    if (wsd_ == 2) { midi.push_back(v); if (v == 0xF7) wsd_ = 0; return; }                                     // system message
    if (wsd_ == 1) {
        buf_.push_back(v); uint8_t st = buf_[0] & 0x80 ? buf_[0] : run_; size_t need = size_t(len(st)) + (buf_[0] & 0x80 ? 1 : 0);
        if (st >= 0xF0 || st < 0x80) { buf_.clear(); wsd_ = 0; return; }
        if (buf_.size() >= need) { run_ = st; if (!(buf_[0] & 0x80)) midi.push_back(st); midi.insert(midi.end(), buf_.begin(), buf_.end()); buf_.clear(); wsd_ = 0; } return; }
    trackByte(v);
}
void Mpu::command(uint8_t c) {
    cmd_ = -1;
    if (c == 0xFF) { bool had = play_; reset(); if (had) notesOff(); in_.assign(1, 0xFE); irq = true; return; }
    if (c == 0x3F) { reset(); uart_ = true; in_.assign(1, 0xFE); irq = true; return; }
    if (c < 0x30) { // transport: bits 0-1 MIDI realtime, bits 2-3 play
        if ((c & 0x0C) == 0x04) { if (play_) { play_ = false; notesOff(); } withdraw(); }
        if ((c & 0x0C) == 0x08) { play_ = true; acc_ = 0; withdraw(); for (int i = 0; i < 8; i++) { bool on = mask_ >> i & 1; t_[i] = Track{}; t_[i].on = on; if (on) request(i); } t_[8] = Track{}; if (cond_) { t_[8].on = true; request(8); } }
        return; }
    if (c >= 0xA0 && c <= 0xA7) { push(uint8_t(std::min(255, t_[c & 7].count > 0 ? t_[c & 7].count : 0))); return; }
    if (c >= 0xC2 && c <= 0xC8) { base_ = 48 + (c - 0xC2) * 24; return; }
    if (c >= 0xD0 && c <= 0xD7) { wsd_ = 1; buf_.clear(); return; }
    if (c >= 0xE0 && c <= 0xEF) { cmd_ = c; return; }
    switch (c) {
    case 0x8E: cond_ = false; break; case 0x8F: cond_ = true; break; case 0x94: toHost_ = false; break; case 0x95: toHost_ = true; hostAcc_ = 0; break;
    case 0xAB: push(0); break; case 0xAC: push(0x15); break; case 0xAD: push(0x01); break; case 0xAF: push(tempo_); break;
    case 0xB1: rel_ = 0x40; break; case 0xB8: for (auto& t : t_) t.count = 0; break; case 0xB9: notesOff(); break; case 0xDF: wsd_ = 2; break;
    default: if (c < 0x30 || c > 0x9F) unknown.push_back(c);                                                    // the 80-9F switches concern MIDI input and sync
    }
}
void Mpu::argument(uint8_t c, uint8_t v) {
    switch (c) { case 0xE0: tempo_ = std::max<uint8_t>(v, 4); rel_ = 0x40; break; case 0xE1: rel_ = v; break; case 0xE7: hostRate_ = std::max(1, int(v)); break; case 0xEC: mask_ = v; for (int i = 0; i < 8; i++) if (!(v >> i & 1)) t_[i].on = false; break; default: break; }
}
void Mpu::request(int t) { t_[t].wait = true; ask_.push_back(t); next(); }
void Mpu::next() { if (cur_ >= 0 || ask_.empty()) return; cur_ = ask_.front(); ask_.pop_front(); buf_.clear(); push(cur_ == 8 ? 0xF9 : uint8_t(0xF0 + cur_)); }
void Mpu::trackByte(uint8_t v) {
    if (cur_ < 0) return; Track& t = t_[cur_]; buf_.push_back(v); bool done = false; t.ev.clear();
    if (buf_[0] >= 0xF0) { t.count += 240; done = true; }                                                      // timing overflow, no event (the game also uses FE)
    else if (buf_.size() > 1) {
        uint8_t e = buf_[1];
        if (cur_ == 8) { if (e >= 0xE0 && e <= 0xEF) { if (buf_.size() > 2) { t.ev.assign(buf_.begin() + 1, buf_.end()); done = true; } } else { t.end = e == 0xFC; t.ev.assign(1, e); done = true; } }
        else if (e == 0xFC) { t.end = true; done = true; } else if (e >= 0xF0) done = true;                    // data end / measure end
        else { uint8_t st = e & 0x80 ? e : t.run; if (st < 0x80) done = true; else { size_t need = 1 + (e & 0x80 ? 1 : 0) + size_t(len(st)); if (buf_.size() >= need) { t.run = st; t.ev.push_back(st); t.ev.insert(t.ev.end(), buf_.begin() + (e & 0x80 ? 2 : 1), buf_.end()); done = true; } } }
        if (done) t.count += buf_[0]; }
    if (!done) return; int k = cur_; cur_ = -1; buf_.clear(); t.wait = false; t.full = true; if (t.count <= 0) fire(k); next();
}
void Mpu::fire(int k) {
    Track& t = t_[k]; t.full = false;
    if (k == 8) { if (t.ev.size() == 2) argument(t.ev[0], t.ev[1]); else if (t.ev.size() == 1 && t.ev[0] < 0xF0) command(t.ev[0]); } else if (!t.ev.empty()) midi.insert(midi.end(), t.ev.begin(), t.ev.end());
    t.ev.clear(); if (!play_) return; if (!t.end) { request(k); return; }
    t.on = false; if (k == 8) return; bool any = false; for (int i = 0; i < 8; i++) any |= t_[i].on; if (!any) { play_ = false; push(0xFC); }
}
void Mpu::tick() { for (int i = 8; i >= 0; i--) if (t_[i].on) { t_[i].count--; if (t_[i].full && t_[i].count <= 0) fire(i); if (!play_) return; } }
std::string Mpu::state() const {
    std::string s = "play=" + std::to_string(play_) + " request=" + std::to_string(cur_) + " bytes=" + std::to_string(buf_.size()) + " unread=" + std::to_string(in_.size()) + " waiting=" + std::to_string(ask_.size()) + " repeats=" + std::to_string(repeats) + " tempo=" + std::to_string(tempo_) + " tracks:";
    for (auto& t : t_) s += " " + std::to_string(t.count) + (t.on ? "+" : "-"); return s;
}
void Mpu::advance(double us) {
    // A request that got lost in the host would leave the piece standing on its last notes for good. The host only remembers that a track asked, so asking again does no harm.
    if (play_ && !uart_ && cur_ >= 0 && in_.empty()) { if ((open_ += us) >= 500000) { open_ = 0; repeats++; buf_.clear(); cmd_ = -1; push(cur_ == 8 ? 0xF9 : uint8_t(0xF0 + cur_)); } } else open_ = 0;
    if (uart_ || (!play_ && !toHost_)) return; double per = 60e6 / (double(tempo_) * rel_ / 64.0 * base_); acc_ += us;
    while (acc_ >= per) { acc_ -= per; if (play_) tick(); if (toHost_) { hostAcc_ += 4; if (hostAcc_ >= hostRate_) { hostAcc_ -= hostRate_; push(0xFD); } } }
}
void Mpu::notesOff() { for (int c = 0; c < 16; c++) { midi.push_back(uint8_t(0xB0 | c)); midi.push_back(123); midi.push_back(0); } }
bool Mpu::fitTracks(std::vector<uint8_t>& b, size_t size) {
    if (size < 14 || size > b.size() || b[0] != 'M' || b[1] != 'T' || b[2] != 'h' || b[3] != 'd' || b[10] || b[11] <= 8) return false;
    std::vector<std::vector<uint8_t>> t; size_t p = 14;
    for (int i = 0; i < b[11]; i++) {
        if (p + 8 > size || b[p] != 'M' || b[p + 1] != 'T' || b[p + 2] != 'r' || b[p + 3] != 'k') return false;
        size_t n = size_t(b[p + 4]) << 24 | b[p + 5] << 16 | b[p + 6] << 8 | b[p + 7]; p += 8; if (n > size - p) return false;
        if (!i || n >= 32) t.emplace_back(b.begin() + long(p), b.begin() + long(p + n)); p += n; } // shorter ones hold a name and no notes
    if (t.size() == 9 && t[0].size() < 64) { // the first track only has settings at time 0, so its end mark is all that stands between the two
        static const uint8_t end[] = {0, 0xFF, 0x2F, 0}; if (t[0].size() < 4 || !std::equal(end, end + 4, t[0].end() - 4)) return false;
        t[0].resize(t[0].size() - 4); t[0].insert(t[0].end(), t[1].begin(), t[1].end()); t.erase(t.begin() + 1); }
    if (t.size() > 8) return false;
    std::vector<uint8_t> o(b.begin(), b.begin() + 14); o[11] = uint8_t(t.size());
    for (auto& k : t) { uint32_t n = uint32_t(k.size()); for (int c : {int('M'), int('T'), int('r'), int('k'), int(n >> 24), int(n >> 16 & 255), int(n >> 8 & 255), int(n & 255)}) o.push_back(uint8_t(c)); o.insert(o.end(), k.begin(), k.end()); }
    o.resize(size); std::copy(o.begin(), o.end(), b.begin()); return true;
}
