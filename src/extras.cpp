// Small comforts that the original does not have: what cures a condition (hover over it on the hero screens), and a button
// at the storage cabinet that hands the selected hero the best gear. Everything else stays with the game: the main loop of its
// hero screens calls in here once per round (F1 F5, see screenCode), and after a change the game redraws the screen itself.
#include "machine.h"
using std::string;
#define W(s, o) cpu.rd(s, o, 2)
#define B(s, o) cpu.rd(s, o, 1)
#define SW(s, o, v) cpu.wr(s, o, v, 2)
namespace {
constexpr long kAt = 0x8F751;                          // in SLH.EXE, right after the call that asks for mouse events
constexpr uint16_t kLoop = 0x0DB1, kLoop2 = 0x0DF2;    // return addresses of the calls that the loop makes while nothing happens
const uint8_t kSig[] = {0x83, 0xC4, 0x08, 0x89, 0x46, 0xF8, 0x3D, 0x02, 0x00, 0x75, 0x20, 0x8E, 0x06, 0xA6, 0x7C}, // add sp, 8; mov [bp-8], ax; ...
    kHook[] = {0xF1, 0xF5, 0x90, 0x90, 0x90, 0x90};
enum Screen { HeroInfo = 0, Shop = 1, Cabinet = 3, Selection = 4, PartyStats = 8 };
enum { Hand = 0x26, Shooting = 0x27, Armor = 0x28, NotPaid = 0x13, Hiccups = 0x32, Itch = 0x33, Paranoia = 0x34, Radiation = 0x35 }; // attributes of objects
struct Box { int x, y, w, h; bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };
const Box kCondition{162, 49, 152, 10}; Box row(int i) { return {245, 63 + 9 * i, 71, 9}; }
// "\n" ends a line, a line that starts with '*' is a heading, one with '~' a remark on how to use something
struct Words { const char *button, *about, *took, *nothing, *name[4], *cure[4], *shaman, *hurt, *useless, *hurtHow, *fine, *fineHow, *pass, *give; };
const Words kWords[2] = {
    {"BEST GEAR", "*Best gear\nGives %s the best weapons and armor from the cabinet. What they replace goes back into it.", "*%s now uses\n", "The cabinet holds nothing better for %s.",
     {"Paranoid", "Hiccupping", "Itchy", "Glowing"},
     {"Each rest has a 15% chance of restoring calm.", "Gone after a rest with a 25% chance.", "Gone after a rest with a 50% chance.", "Wears off after a rest, but only with an 8% chance. Until then a rest may not restore health."},
     "A shaman is the better bet, for instance in Hackensack, Yonkers or Bernardsville. He wants money and succeeds 67% to 94% of the time.",
     "*Run down", "*Useless", "A rest or a shaman restores the lost health.", "*Just Peachy", "Nothing to cure. Enjoy it while it lasts.", "To hand it on, hold it and drag it to another portrait.", "Hold it and drag it to a portrait to hand it over."},
    {"BESTE AUSRÜSTUNG", "*Beste Ausrüstung\nGibt %s die besten Waffen und den besten Schutz aus dem Schrank. Was dadurch ersetzt wird, kommt zurück in den Schrank.", "*%s benutzt jetzt\n", "Im Schrank liegt nichts Besseres für %s.",
     {"Paranoid", "Schluckauf", "Juckreiz", "Strahlt"},
     {"Jede Rast beruhigt die Nerven mit 15% Chance.", "Mit 25% Chance nach einer Rast weg.", "Mit 50% Chance nach einer Rast weg.", "Klingt beim Rasten ab, aber nur mit 8% Chance. Bis dahin bringt eine Rast nicht immer die Gesundheit zurück."},
     "Mehr Erfolg verspricht ein Schamane, etwa in Hackensack, Yonkers oder Bernardsville. Er will Geld und hilft in 67% bis 94% der Fälle.",
     "*Erschöpft", "*Nutzlos", "Eine Rast oder ein Schamane bringt die verlorene Gesundheit zurück.", "*Pudelwohl", "Nichts zu heilen. Genieß es, solange es hält.", "Zum Weitergeben festhalten und auf ein anderes Porträt ziehen.", "Zum Übergeben festhalten und auf ein Porträt ziehen."}};
const int kAilment[4] = {Paranoia, Hiccups, Itch, Radiation}; // in the order in which the game names them
string fill(string t, const string& v) { size_t p = t.find("%s"); return p == string::npos ? t : t.replace(p, 2, v); }
}
bool Machine::Font::load(const fs::path& p) { d.clear(); FILE* f = p.empty() ? nullptr : fopen(p.string().c_str(), "rb"); if (!f) return false; d.resize(4096); d.resize(fread(d.data(), 1, d.size(), f)); fclose(f); if (d.size() < 20 || d[3] != 0x21 || d[4] != 0x7f || at('~') + size_t(d[2] * d[6]) > d.size()) d.clear(); return !d.empty(); }
int Machine::Font::width(const string& s) const { int n = 0; for (uint8_t c : s) n += d[7] == 0xff ? d[10 + (c & 127)] : d[7]; return n; }
template <class F> void Machine::Font::draw(int x, int y, const string& s, F dot) const {
    for (char c : s) { if (c > 32) for (int r = 0; r < d[6]; r++) for (int b = 0; b < d[2] * 8; b++) if (d[at(c) + size_t(r * d[2] + b / 8)] >> (7 - b % 8) & 1) dot(x + b, y + r); x += width(string(1, c)); }
}
void Machine::initScreens(const fs::path& exe) {
    uint8_t q[sizeof kSig]; FILE* f = fopen(exe.string().c_str(), "rb"); if (!f) return; bool ok = !fseek(f, kAt, SEEK_SET) && fread(q, 1, sizeof q, f) == sizeof q && !memcmp(q, kSig, sizeof q); fclose(f);
    screens_ = ok && text_.load(resolve("HOBO_13.FNT", false)) && caps_.load(resolve("HOBO_16.FNT", false));
}
// The code of the hero screens is loaded piece by piece whenever it is needed.
void Machine::screenCode(std::vector<uint8_t>& b, size_t n, long from) { if (screens_ && from >= 0) for (long i = 0; i < long(sizeof kHook); i++) if (kAt + i >= from && kAt + i < from + long(n)) b[size_t(kAt + i - from)] = kHook[i]; }
// ---------------------------------------------------------------- objects of the game
uint32_t Machine::objAt(int i) { uint16_t t = W(uiDs_, 0x78A6); return i > 0 && i <= int(W(W(uiDs_, 0x78A4), 0x246)) ? Cpu::lin(W(t, i * 6 + 0xF2), W(t, i * 6 + 0xF0)) : 0; }
int Machine::objType(int i) { return B(W(uiDs_, 0x78A6), i * 6 + 0xEE); }
bool Machine::objHas(int i, int attr) {
    uint32_t a = objAt(i); uint16_t t = W(uiDs_, 0x78A8); if (!a || !(W(t, 0x16 + attr * 4) >> (objType(i) - 1) & 1)) return false;
    int bit = B(t, 0x14 + attr * 4); return cpu.mem[a + 4 + uint32_t(bit >> 3)] >> (bit & 7) & 1;
}
string Machine::objName(int i) {
    uint32_t a = objAt(i); if (!a) return ""; uint32_t n = Cpu::lin(uiData(), uint16_t((cpu.mem[a] | cpu.mem[a + 1] << 8) + 0xC1)); auto w = words_.find(n); if (w != words_.end()) n = 0xF1000u + w->second;
    return string(reinterpret_cast<const char*>(&cpu.mem[n]), strnlen(reinterpret_cast<const char*>(&cpu.mem[n]), 60));
}
bool Machine::defeated() {
    uint16_t old = uiDs_; if (!uiDs_) uiDs_ = cpu.s[SS]; int n = std::min<int>(B(uiDs_, 0x190), 9), down = 0;
    for (int i = 0; i < n; i++) if (uint32_t a = objAt(W(uiDs_, 0x1A4 + 2 * i))) down += int16_t(cpu.mem[a + 0x22] | cpu.mem[a + 0x23] << 8) <= 0; uiDs_ = old; return n && down == n;
}
// What an object is good for: armor by the part of the body (1 to 10), hand-to-hand weapons (11), shooting weapons (12).
int Machine::gear(int i, int& value) {
    uint16_t t = uint16_t(uiDs_ - 0x3DA7 + 0x2A17); int kind = objHas(i, Armor) ? 1 : objHas(i, Hand) ? 11 : objHas(i, Shooting) ? 12 : 0; if (!kind) return 0;
    for (int k = kind == 1 ? 0x78 : 0x1B8, e = kind == 1 ? 0x1B8 : 0x29C; k < e; k += 4) if (int(W(t, k)) == i) { if (kind == 1) { value = B(t, k + 2); kind = B(t, k + 3); return kind >= 1 && kind <= 10 ? kind : 0; } value = W(t, k + 2); return kind; }
    return 0;
}
// The same as the game's own function: out of one list of contents, to the front of the other.
bool Machine::objMove(int i, int to, int how) {
    auto get = [&](uint32_t a) { return int(cpu.mem[a] | cpu.mem[a + 1] << 8); }; auto put = [&](uint32_t a, int v) { cpu.mem[a] = uint8_t(v); cpu.mem[a + 1] = uint8_t(v >> 8); };
    auto first = [&](int o, int rel) -> uint32_t { uint32_t a = objAt(o); if (!a || rel > 3) return 0; switch (objType(o)) { case 1: return rel ? 0 : a + 6; case 5: return a + 0xC + uint32_t(rel) * 2; case 2: case 6: return a + 0xE + uint32_t(rel) * 2; } return 0; };
    uint32_t a = objAt(i), dst = first(to, how); if (!a || !dst || objType(i) != 3) return false;
    uint32_t p = first(get(a + 6), cpu.mem[a + 8]); for (int n = 0; p && get(p) != i; n++) { uint32_t o = n < 800 ? objAt(get(p)) : 0; if (!o) return false; int t = objType(get(p)); p = o + (t == 2 || t == 6 ? 0xCu : 0xAu); } if (!p) return false;
    put(p, get(a + 0xA)); put(a + 6, to); cpu.mem[a + 8] = uint8_t(how); put(a + 0xA, get(dst)); put(dst, i); return true;
}
std::vector<int> Machine::equipBest(int hero, int box) {
    struct Best { int id = 0, value = 0; } mine[13], theirs[13]; std::vector<int> got; int n = W(W(uiDs_, 0x78A4), 0x246);
    for (int i = 1; i <= n; i++) { if (objType(i) != 3) continue; uint32_t a = objAt(i); int in = cpu.mem[a + 6] | cpu.mem[a + 7] << 8, v = 0; if (in != hero && (in != box || objHas(i, NotPaid))) continue;
        int k = gear(i, v); if (!k) continue; Best& b = (in == hero ? mine : theirs)[k]; if (v > b.value || (v == b.value && k <= 10 && in == hero && cpu.mem[a + 8] == 1)) b = {i, v}; }
    for (int k = 12; k >= 1; k--) if (theirs[k].value > mine[k].value) { // armor is worn (1), weapons are carried (0)
        if (mine[k].id && !objMove(mine[k].id, box, 0)) continue; if (objMove(theirs[k].id, hero, k <= 10)) got.push_back(theirs[k].id); }
    return got;
}
// ---------------------------------------------------------------- the button
static const Box kButton{115, 17, 75, 12};
int Machine::uiHero() { // the selected hero as a place in the party, -1 = another one (the portrait in the selection)
    if (B(uiData(), 0x4906) == Selection && B(uiData(), 0x8D2C)) return -1;
    int i = B(uiData(), uint16_t(0x3CA2 + B(uiData(), 0x8D1E))); return i < int(B(uiDs_, 0x190)) ? i : -2;
}
bool Machine::button(bool down) { // drawn like the others; the game paints over it together with the rest of the screen
    string t = langEncode(kWords[german].button); uint8_t px[75 * 12]; const int w = kButton.w, h = kButton.h; bool same = true;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[y * w + x] = down ? (!x || !y || x == w - 1 || y == h - 1 ? 6 : 10) : !x || !y ? 15 : x == w - 1 || y == h - 1 ? 6 : 10;
    caps_.draw((w - caps_.width(t) + 1) / 2 + down, 3 + down, t, [&](int x, int y) { if (x > 0 && y > 0 && x < w - 1 && y < h - 1) px[y * w + x] = 0; });
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint16_t o = uint16_t((kButton.y + y) * 320 + kButton.x + x); if (vga.read(o) != px[y * w + x]) { vga.write(o, px[y * w + x]); same = false; } }
    return !same;
}
// The mouse wheel. Page and selection move together as with Page Up and Page Down, because the scroll bar shows the selection.
// The game redraws its lists after a key that moved the selection: that key is Up, and the step it takes is added beforehand.
bool Machine::scroll() {
    uint16_t d = uiData(); int lists = W(cpu.s[SS], uint16_t(uiBp_ - 2)), by = wheel_; if (W(0, 0x41A) != W(0, 0x41C)) return false; // the game has a key to read first
    wheel_ = 0; if (lists < 1 || lists > 2 || (mb_ & 1)) return false;
    int active = B(d, 0x8D20) & 1, list = active; for (int i = 0; i < lists; i++) if (mx_ >= int(W(uiDs_, 0x4C00 + 2 * i)) && mx_ <= int(W(uiDs_, 0x4C04 + 2 * i)) && my_ >= int(W(uiDs_, 0x4C08)) && my_ <= int(W(uiDs_, 0x4C0A))) list = i;
    const int page = 11; int n = W(d, uint16_t(0x497C + 2 * list)), top = W(d, uint16_t(0x4CD8 + 2 * list)), at = W(d, uint16_t(0x4978 + 2 * list)); if (n < 1 || n > 100 || (n <= page && !top)) return false; // a list that got shorter can still be scrolled down
    int t = std::clamp(top + by, 0, std::max(0, n - page)), s = std::clamp(at + by, t, std::min(n, t + page) - 1); if (t == top && s == at) return false;
    SW(d, uint16_t(0x4CD8 + 2 * list), uint16_t(t)); SW(d, uint16_t(0x4978 + 2 * list), uint16_t(s)); SW(d, uint16_t(0x4978 + 2 * active), uint16_t(W(d, uint16_t(0x4978 + 2 * active)) + 1));
    uint16_t k = W(0, 0x41C); SW(0x40, k, 0x4800); SW(0, 0x41C, k + 2 >= 0x3E ? 0x1E : k + 2); return true;
}
// One round of the loop. Returns true when something happened, otherwise the game counts as waiting.
bool Machine::screenLoop() {
    cpu.w(SP) += 8; uiBp_ = cpu.w(BP); uiDs_ = cpu.s[DS]; uint16_t ev = cpu.w(AX), d = uiData(); bool news = false; // the instructions that the hook replaces
    if (ask_) { int o = ask_; ask_ = 0; string t = look(o); if (o == item_) { itemText_ = t; itemOk_ = true; } news = true; }
    if (B(d, 0x4906) != Cabinet || vga.mode != 0x13) pressed_ = false;
    else {
        bool over = kButton.has(mx_, my_); if (ev == 1) notice_.clear();
        if (ev == 1 && kButton.has(W(d, 0x4F7A), W(d, 0x4F7E))) { pressed_ = true; ev = 0; news = true; }
        if (pressed_ && !(mb_ & 1)) { pressed_ = false; news = true; int i = uiHero(), box = W(d, 0x49B6);
            if (over && i >= 0 && box) { int hero = W(uiDs_, 0x1A4 + 2 * i); auto got = equipBest(hero, box); string t = fill(langEncode(got.empty() ? kWords[german].nothing : kWords[german].took), objName(hero)); for (size_t k = 0; k < got.size(); k++) t += (k ? ", " : "") + objName(got[k]);
                notice_ = t; noticeEnd_ = cpu.cycles + 6000ull * kCyclesPerMs; if (!got.empty()) { SW(d, 0x4F7A, 23 + 34 * i); SW(d, 0x4F7E, 165); SW(W(cpu.s[SS], uint16_t(uiBp_ + 0xC)), W(cpu.s[SS], uint16_t(uiBp_ + 0xA)), 0xFFFF); ev = 1; } } } // a click on the portrait, as if another one had been selected, makes the game show the new things
        if (button(pressed_ && over)) news = true;
    }
    if (wheel_ && !ev && scroll()) news = true;
    cpu.w(AX) = ev; SW(cpu.s[SS], uint16_t(uiBp_ - 8), ev); return news;
}
// ---------------------------------------------------------------- the hint
int Machine::listed(int& list, int& line) { // the thing under the mouse in one of the two lists, 0 = none
    uint16_t d = uiData(); int mode = B(d, 0x4906), y = my_ - int(W(uiDs_, 0x4C08)) - 1; if (y < 0 || my_ > 146 || !(mode == HeroInfo || mode == Selection || mode == Cabinet || mode == Shop)) return 0;
    if (mx_ >= 4 && mx_ < 147) list = 0; else if (mx_ >= 163 && mx_ < 305 && (mode == Cabinet || mode == Shop)) list = 1; else return 0;
    int i = y / 9 + W(d, uint16_t(0x4CD8 + 2 * list)); if (i >= int(W(d, uint16_t(0x497C + 2 * list))) || i > 99) return 0; line = my_ - y % 9; int o = W(d, uint16_t(0x49B8 + 400 * list + 4 * i)); return objAt(o) && objType(o) != 6 ? o : 0;
}
// The text that LOOK would show. The game puts it together itself, many things have their own code for it; that runs on the side
// up to the point where the text would appear, and then everything is as before.
string Machine::look(int i) {
    string t; auto seg = [&](int s) { return uint16_t(uiDs_ - 0x3DA7 + s); }; const uint8_t* th = &cpu.mem[Cpu::lin(seg(0x238C), 0xB04)]; if (th[0] != 0x9A || th[5] != 0xEA || th[6] || th[7] || th[10] != 0x2E) return t; // the entry of LOOK in the table of overlays
    auto files = files_; std::vector<std::pair<long, size_t>> at; for (auto& f : files) at.push_back({f.second->f ? ftell(f.second->f) : 0, f.second->got});
    auto keep = std::make_tuple(opened_, said, unknown, rom_, romAt_, words_, onWords_, nameOf_, ring_, dot_, names_, done_, exit_, find_, findPos_, psp_, dtaS_, dtaO_, clockAt_, curDs_);
    aside_ = true; asideBad_ = false;
    cpu.aside([&] {
        uint8_t* e = &cpu.mem[Cpu::lin(seg(0x238C), 0xB04)]; if (e[1] == 0x52 && e[2] == 0x0E) { e[1] = 0xAB; e[2] = 0x0D; e[8] = e[9] = 0; } // still loaded from a LOOK of the player: that entry only takes calls from the game, so have it loaded afresh
        cpu.fl &= ~uint32_t(IF); cpu.w(SP) -= 64; cpu.push(uint16_t(i)); cpu.push(0xF000); cpu.push(0xFFF0); cpu.s[CS] = seg(0x238C); cpu.ip = 0xB04; const uint16_t show = seg(0x228C);
        for (int n = 0; n < 3000000 && !asideBad_ && !done_ && !cpu.fault && !cpu.halted && !(cpu.s[CS] == 0xF000 && cpu.ip == 0xFFF0); n++) { if (cpu.s[CS] == show && cpu.ip == 0xFB2) { const char* p = reinterpret_cast<const char*>(&cpu.mem[Cpu::lin(uiData(), 0x391A)]); t.assign(p, strnlen(p, 1200)); break; } cpu.step(); } });
    aside_ = false; files_ = files; size_t k = 0; for (auto& f : files_) { if (f.second->f) fseek(f.second->f, at[k].first, SEEK_SET); f.second->got = at[k++].second; }
    std::tie(opened_, said, unknown, rom_, romAt_, words_, onWords_, nameOf_, ring_, dot_, names_, done_, exit_, find_, findPos_, psp_, dtaS_, dtaO_, clockAt_, curDs_) = keep;
    string u; for (char c : t) if (c == 0x14 || c == '\n') { if (!u.empty() && u.back() != '\n') u += '\n'; } else if (uint8_t(c) >= 32) u += c; while (!u.empty() && (u.back() == '\n' || u.back() == ' ')) u.pop_back(); return u;
}
bool Machine::screenIdle() { // is the loop waiting for input, or has the game opened something on top?
    uint16_t bp = cpu.w(BP), ss = cpu.s[SS]; if (ss != uiDs_) return false; auto ours = [&](uint16_t cs) { return !memcmp(&cpu.mem[Cpu::lin(cs, kLoop)], kHook, sizeof kHook); }; if (bp == uiBp_) return ours(cpu.s[CS]);
    for (int i = 0; i < 12 && bp && bp < uiBp_; i++) { uint16_t up = W(ss, bp); if (up == uiBp_) { uint16_t ip = W(ss, bp + 2), cs = W(ss, bp + 4); return (ip == kLoop || ip == kLoop2) && ours(cs); } if (up <= bp) break; bp = up; }
    return false;
}
bool Machine::hintTick() { // every millisecond; true = the picture has to be drawn again
    if (!uiBp_) return false; idle_ = screenIdle() ? 80 : std::max(0, idle_ - 1); string t; Box at{}; int wrap = 206, rest = 200; bool side = false; const Words& q = kWords[german]; uint16_t d = uiData();
    if (!idle_) wheel_ = 0;
    if (idle_ && vga.mode == 0x13 && frameH == 200) {
        int mode = B(d, 0x4906), n = std::min<int>(B(uiDs_, 0x190), 9), hero = 0;
        if (mode == Cabinet) { at = kButton; if (cpu.cycles >= noticeEnd_) notice_.clear(); int i = uiHero(); if (!notice_.empty()) t = notice_; else if (at.has(mx_, my_) && i >= 0 && !pressed_) t = fill(langEncode(q.about), objName(W(uiDs_, 0x1A4 + 2 * i))); }
        else notice_.clear();
        if (mode == HeroInfo || mode == Selection) { at = kCondition; if (at.has(mx_, my_)) { int i = uiHero(); hero = i >= 0 ? W(uiDs_, 0x1A4 + 2 * i) : i == -1 ? W(d, uint16_t(0x4CE0 + 2 * B(d, 0x8D29))) : 0; } }
        int list = 0, line = 0, o = mb_ & 1 ? 0 : listed(list, line); if (o != item_) { item_ = o; itemMs_ = 0; itemOk_ = false; ask_ = 0; }
        if (o) { // what LOOK says about the thing under the mouse, next to the list
            if (!itemOk_) { if (++itemMs_ == (hint_.empty() ? 300 : 40)) { ask_ = o; wake(); } if (itemMs_ < 1500) return false; } // the loop of the game answers, see screenLoop
            bool drag = (mode == Cabinet || (mode == HeroInfo && n > 1)) && (objHas(o, Armor) || objHas(o, Hand) || objHas(o, Shooting)); t = itemText_; if (drag) t += (t.empty() ? "*" + objName(o) : "") + "\n~" + langEncode(list || n < 2 ? q.give : q.pass);
            at = {list ? 7 : 162, line, 0, 0}; wrap = 144; rest = 600; side = true; }
        if (mode == PartyStats) for (int i = 0; i < n; i++) if (row(i).has(mx_, my_)) { at = row(i); hero = W(uiDs_, 0x1A4 + 2 * i); }
        if (uint32_t a = hero && objType(hero) == 6 ? objAt(hero) : 0) {
            for (int i = 0; i < 4; i++) if (objHas(hero, kAilment[i])) t += (t.empty() ? "*" : "\n*") + langEncode(q.name[i]) + "\n" + langEncode(q.cure[i]); if (!t.empty()) t += "\n" + langEncode(q.shaman);
            int cur = cpu.mem[a + 0x22] | cpu.mem[a + 0x23] << 8, full = cpu.mem[a + 0x20] | cpu.mem[a + 0x21] << 8; if (cur < full || t.empty()) t += (t.empty() ? "" : "\n") + langEncode(cur <= 0 ? q.useless : cur < full ? q.hurt : q.fine) + "\n" + langEncode(cur < full ? q.hurtHow : q.fineHow); }
    }
    else item_ = ask_ = 0;
    if (t != want_) { want_ = t; wantMs_ = 0; } else if (wantMs_ < 1000) wantMs_++;
    if (want_ == hint_ || (!want_.empty() && hint_.empty() && notice_.empty() && wantMs_ < rest)) return false; // passing by shows nothing
    hint_ = want_; hintX_ = at.x; hintY_ = at.y; hintH_ = at.h; hintWrap_ = wrap; hintSide_ = side; return true;
}
void Machine::drawHint() {
    if (hint_.empty() || frameH != 200) return; struct Line { string s; char kind; }; std::vector<Line> ls; int wrap = hintWrap_, w = 0; do { ls.clear();
    for (size_t p = 0; p <= hint_.size();) { size_t e = hint_.find('\n', p); if (e == string::npos) e = hint_.size(); string l = hint_.substr(p, e - p), cur; p = e + 1; char head = !l.empty() && (l[0] == '*' || l[0] == '~') ? l[0] : ' '; if (head != ' ') l.erase(0, 1);
        for (size_t i = 0; i < l.size();) { size_t k = l.find(' ', i); if (k == string::npos) k = l.size(); string word = l.substr(i, k - i); bool cut = false; if (text_.width(word) > wrap) for (size_t m = word.size() - 1; m > 1 && !cut; m--) if (word[m - 1] == '-' && text_.width(word.substr(0, m)) <= wrap) { word.resize(m); k = i + m; cut = true; }
            string next = cur.empty() ? word : cur + " " + word; i = cut ? k : k + 1; if (!cur.empty() && text_.width(next) > wrap) { ls.push_back({cur, head}); cur = word; } else cur = next; if (cut) { ls.push_back({cur, head}); cur.clear(); } } ls.push_back({cur, head}); } wrap += 40; } while (ls.size() > 20 && wrap < 320);
    const int step = 9; for (auto& l : ls) w = std::max(w, text_.width(l.s)); w += 11; int h = int(ls.size()) * step + 8, x = std::clamp(hintX_ - 4, 3, 317 - w), y = hintY_ + hintH_ + 3; if (hintSide_) y = std::clamp(hintY_ - 4, 1, std::max(1, 197 - h)); else if (y + h > 198) y = std::max(1, hintY_ - h - 3);
    auto dot = [&](int px, int py, uint32_t c) { if (px >= 0 && py >= 0 && px < 320 && py < 200) picture[size_t(py * 320 + px)] = 0xFF000000 | c; };
    for (int j = 0; j < h + 2; j++) for (int i = 0; i < w + 2; i++) { if (i >= w || j >= h) { if (i > 1 && j > 1) dot(x + i, y + j, 0); continue; } bool lt = !i || !j, rb = i == w - 1 || j == h - 1; dot(x + i, y + j, lt ? 0xBEBEBE : rb ? 0x6E6E6E : 0x303038); }
    for (size_t k = 0; k < ls.size(); k++) text_.draw(x + 6, y + 4 + int(k) * step, ls[k].s, [&](int px, int py) { dot(px, py, ls[k].kind == '*' ? 0xFFFF00 : ls[k].kind == '~' ? 0x9CCBFF : 0xFFFFFF); });
}
