#pragma once
#include "audio.h"
#include "cpu.h"
#include "langpack.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
namespace fs = std::filesystem;
struct Vga {
    uint8_t plane[4][65536] = {}, latch[4] = {}, seq[8] = {}, gc[16] = {}, crtc[32] = {}, dac[768] = {};
    uint8_t si = 0, gi = 0, ci = 0; int dr = 0, dw = 0; uint8_t mode = 3; bool chain4 = true, dirty = true;
    void setMode(uint8_t m);
    uint8_t read(uint16_t o); void write(uint16_t o, uint8_t v);
    int height() const { return (crtc[9] & 0x1f) || (crtc[9] & 0x80) ? 200 : 400; }
    void render(uint32_t* argb, int w, int h) const;   // 320 x height
};
class Machine : public Bus {
public:
    static constexpr int kCyclesPerMs = 40000; static constexpr uint64_t kClock = kCyclesPerMs * 55; // the DOS clock moves with the timer, every 55 ms
    Cpu cpu; Vga vga; Audio audio;
    bool boot(const fs::path& game, const fs::path& save, std::string& err, const fs::path& lang = {}, const LangPack* pack = nullptr);
    void runMs(int ms) { uint64_t n = uint64_t(ms) * kCyclesPerMs, skip = std::min(n, ahead_), to = cpu.cycles + n - skip; ahead_ -= skip; if (n > skip) { runCycles(n - skip); if (cpu.cycles > to) ahead_ += cpu.cycles - to; } } // what one call runs too far, the next ones make up for
    void runCycles(uint64_t n);
    // Last completely drawn picture (320 x frameH); avoids showing half-finished screens.
    std::vector<uint32_t> picture = std::vector<uint32_t>(320 * 400); int frameH = 200; uint32_t frameId = 0;
    struct Cursor { uint16_t keep[16], ink[16]; int hx = 0, hy = 0; bool operator==(const Cursor& o) const { return !memcmp(this, &o, sizeof *this); } };
    bool hostCursor() const { return curPatched_; }     // true when the front end has to draw the pointer
    bool cursor(Cursor& c);                             // false = hidden
    std::function<void(const std::string&)> onSaved, onDeleted;  // saved game slots
    std::function<void(const std::string&)> onMusic;    // for the log: the music of the MT-32 got stuck
    bool intro = false, skipIntro = false;              // the opening runs; skipIntro: the front end is skipping it
    bool german = false;                                // language of our own additions (extras.cpp)
    bool finished() const { return done_; }
    std::string status() const;
    std::string said;                                   // the last text that the program wrote to the DOS screen, normally none
    bool failed() const { return cpu.fault || exit_ == 255 || !said.empty(); } // the game gave up by itself
    void autoFight(bool whole);                         // the game's own automatic fighting, for one round or to the end; does nothing outside a fight
    struct Progress { bool valid = false; uint32_t loads = 0; int level = 0, missions = 0, wins = 0, foes = 0, cleared = 0, explored = 0, heroes = 0, glowing = 0, xp = 0, bomb = 0, longjohns = 0; }; // xp = the most experienced hero
    Progress progress();                                // how far the player is; loads counts the saved games that were loaded
    std::function<void(int group, int index)> onText;   // the game fetches a text of HOBOSTR.DAT to show it
    bool defeated();                                    // nobody in the party can fight any more
    std::string report();                               // for the log: processor, last files, unknown calls
    void release() { mouse(mx_, my_, 0); }              // lets go of the mouse buttons
    void key(uint8_t scan, bool down, uint8_t ascii = 0);  // ascii: character from the host keyboard layout
    bool keysTaken() { return keys_.empty() && cpu.rd(0, 0x41A, 2) == cpu.rd(0, 0x41C, 2); } // the game has read everything typed so far
    void modifiers(bool shift, bool ctrl, bool alt) { uint8_t old = shift_; shift_ = (shift_ & ~15) | (shift ? 2 : 0) | (ctrl ? 4 : 0) | (alt ? 8 : 0); cpu.mem[0x417] = shift_; if (shift_ != old) wake(); }
    void mouse(int x, int y, int buttons);              // game pixels, bit0 left, bit1 right
    void wheel(int lines) { if (uiBp_ && idle_ && !(mb_ & 1)) { wheel_ += lines; wake(); } } // scrolls the list under the mouse on the hero screens, up is negative
    bool trace = false; std::map<std::string, int> unknown;
    uint8_t vread(uint32_t a) override { cpu.touched(); return vga.read(a); }
    void vwrite(uint32_t a, uint8_t v) override { if (!aside_) vga.write(a, v); }
    uint32_t in(uint16_t port, int size) override; void out(uint16_t port, uint32_t v, int size) override;
    bool hle(uint8_t n) override;
    void frame() override { enterFrame(); }
    void copying() override;
private:
    struct File { FILE* f = nullptr; bool dev = false, exe = false, game = false, voc = false; size_t got = 0; fs::path part, final; std::function<void(const std::string&)>* done = nullptr;
        ~File() { if (f) fclose(f); if (!part.empty()) { std::error_code ec; fs::rename(part, final, ec); if (!ec && done && *done) (*done)(final.filename().string()); } } };
    fs::path game_, save_, lang_; std::map<int, std::shared_ptr<File>> files_; bool done_ = false; int exit_ = 0;
    std::deque<std::string> opened_; void say(uint8_t c) { if (trace) fputc(c, stderr); if (!intro && (c >= 32 || c == 10)) { said += char(c); if (said.size() > 400) said.erase(0, 200); } }
    uint16_t psp_ = 0, dtaS_ = 0, dtaO_ = 0x80; std::vector<fs::path> find_; size_t findPos_ = 0;
    uint64_t ahead_ = 0; uint32_t pit_ = 65536; int pitLatch_ = -1; bool pitHi_ = false, pitRd_ = false; uint64_t nextTick_ = 0, nextMs_ = 0, nextLook_ = 0, clockAt_ = 0; uint32_t lookGap_ = 4000; bool waits_ = false, rests_ = false; void wake() { waits_ = rests_ = false; cpu.guard(false); } uint8_t pic_ = 0, irr_ = 0, isr_ = 0;
    std::deque<uint16_t> keys_; uint8_t scan_ = 0, asc_ = 0, shift_ = 0; bool ext_ = false;
    int mx_ = 160, my_ = 100, mb_ = 0, mxr_[2] = {0, 639}, myr_[2] = {0, 199}, mdx_ = 0, mdy_ = 0; uint16_t cbMask_ = 0, cbS_ = 0, cbO_ = 0, pend_ = 0; bool inCb_ = false;
    int press_[2][3] = {}, rel_[2][3] = {}; uint32_t cbR_[8]; uint16_t cbSg_[6];
    void irq(int n) { irr_ |= 1 << n; } void service();
    void setCF(bool c); void setZF(bool z); void ret(bool ok, uint16_t ax);
    std::string str(uint16_t s, uint16_t o); fs::path resolve(std::string dos, bool write);
    std::vector<uint32_t> voc_; std::map<int, float> fxGain_; void soundRead(FILE* f, size_t n, uint32_t at); // HOBO_01.VOC
    void dos(); void mouseInt(); bool bios16(); void video(); bool dosKey(bool echo); void keyIrq(); bool dosChar_ = false; uint8_t dosExt_ = 0;
    // words built into the program: known addresses -> translated copy in the unused ROM area
    std::vector<uint16_t> frameLow_ = std::vector<uint16_t>(65536); LangPack pack_; std::map<uint32_t, uint16_t> words_; uint32_t saveFull_ = 0, saveOver_ = 0; std::map<uint32_t, std::pair<uint16_t, uint16_t>> onWords_; std::map<uint16_t, std::string> nameOf_; uint16_t dg_ = 0, names_ = 0, dot_ = 0, romAt_ = 0x1000, ring_ = 0xE000; std::map<std::string, uint16_t> rom_;
    uint16_t romText(const std::string& s); uint16_t ringText(const std::string& s); void initWords(const std::vector<uint8_t>& exe, uint16_t ld); void nameBlock(uint16_t seg, uint16_t off, int n); std::string printObject(); void commandLine(); void enterFrame(); int argBytes(uint16_t ip, uint16_t cs);
    bool curPatched_ = false; uint16_t curDs_ = 0; uint64_t curSeen_ = 0; int dirtyMs_ = 0; void frameTick(); int still_ = 0, repeats_ = 0; void musicTick(bool sent);
    // extras.cpp: hints and the button for the best gear on the hero screens
    struct Font { std::vector<uint8_t> d; bool load(const fs::path& p); size_t at(char c) const { return size_t(10 + (d[7] == 0xff ? 128 : 0) + (d[8] == 0xff ? 128 : 0)) + size_t(uint8_t(c) - 33) * d[2] * d[6]; } int width(const std::string& s) const; template <class F> void draw(int x, int y, const std::string& s, F dot) const; };
    Font text_, caps_; bool screens_ = false, pressed_ = false; uint16_t uiBp_ = 0, uiDs_ = 0; int idle_ = 0, wantMs_ = 0, hintX_ = 0, hintY_ = 0, hintH_ = 0, hintWrap_ = 206; std::string notice_, want_, hint_; bool hintSide_ = false, aside_ = false, asideBad_ = false, itemOk_ = false; int item_ = 0, itemMs_ = 0, ask_ = 0, wheel_ = 0; std::string itemText_; uint64_t noticeEnd_ = 0;
    uint16_t uiData() const { return uint16_t(uiDs_ - 0x3DA7 + 0x34D3); } void initScreens(const fs::path& exe); void screenCode(std::vector<uint8_t>& b, size_t n, long from); bool screenLoop(); bool scroll(); bool screenIdle(); bool button(bool down); int uiHero(); bool hintTick(); void drawHint();
    uint16_t data_ = 0; uint32_t loads_ = 0; void watch(uint16_t ld);
    uint32_t objAt(int i); int objType(int i); void noFight(); bool objHas(int i, int attr); std::string objName(int i); int gear(int i, int& value); int listed(int& list, int& row); std::string look(int i); bool objMove(int i, int to, int how); std::vector<int> equipBest(int hero, int box);
    time_t bootTime_ = 0; int64_t clockSec_ = -1; tm clockTm_{}; tm clock();
    uint16_t allocMem(uint16_t paras, uint16_t& largest); bool resize(uint16_t seg, uint16_t paras, uint16_t& largest);
    void unk(const std::string& s) { unknown[s]++; } bool findNext(); uint32_t in8(uint16_t p); void out8(uint16_t p, uint8_t v);
};
