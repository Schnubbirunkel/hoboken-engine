#include "langpack.h"
#include "sha256.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <queue>
#include <vector>
namespace fs = std::filesystem; using V = std::vector<uint8_t>;
namespace {
struct Tr { int g, i; std::string t; };
fs::path find(const fs::path& d, const std::string& n) { std::error_code ec; for (auto& e : fs::directory_iterator(d, ec)) { std::string s = e.path().filename().string(); for (auto& c : s) c = toupper((unsigned char)c); if (s == n) return e.path(); } return {}; }
V load(const fs::path& p) { std::ifstream f(p, std::ios::binary); return p.empty() ? V{} : V((std::istreambuf_iterator<char>(f)), {}); }
void store(const fs::path& p, const V& d) { std::ofstream f(p, std::ios::binary); f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size())); }
// The game's fonts are ASCII only; umlauts take the place of characters its texts never use.
struct Sub { const char* utf; char slot, base; }; const Sub kSub[] = {{"\xC3\xA4", '{', 'a'}, {"\xC3\xB6", '|', 'o'}, {"\xC3\xBC", '}', 'u'}, {"\xC3\x84", '^', 'A'}, {"\xC3\x96", '=', 'O'}, {"\xC3\x9C", '@', 'U'}, {"\xC3\x9F", '#', 's'}};
std::string encode(std::string s) { for (auto& u : kSub) for (size_t p; (p = s.find(u.utf)) != std::string::npos;) s.replace(p, 2, 1, u.slot); return s; }
struct Rd { const V& d; size_t p = 0; unsigned u16() { if (p + 2 > d.size()) throw 1; unsigned v = d[p] | d[p + 1] << 8; p += 2; return v; } };
V buildText(const V& in, const std::vector<Tr>& tr, const std::vector<std::string>& words) {
    Rd r{in}; unsigned ng = r.u16(); std::vector<unsigned> cnt(ng); for (auto& c : cnt) { c = r.u16(); r.u16(); r.u16(); }
    std::vector<std::vector<unsigned>> len(ng); size_t total = 0; unsigned maxLen = 0; for (unsigned g = 0; g < ng; g++) for (unsigned i = 0; i < cnt[g]; i++) { len[g].push_back(r.u16()); total += len[g].back(); maxLen = std::max(maxLen, len[g].back()); }
    std::vector<int> tree(r.u16()); for (auto& t : tree) t = int16_t(r.u16()); size_t dictAt = r.p; std::vector<unsigned> dof(r.u16()); for (auto& o : dof) o = r.u16(); size_t ds = r.p + 2, base = in.size() - total;
    std::vector<std::string> dict; for (unsigned o : dof) dict.push_back(reinterpret_cast<const char*>(&in.at(ds + o)));
    std::vector<std::vector<std::string>> txt(ng); size_t p = base; size_t maxOut = 0;
    for (unsigned g = 0; g < ng; g++) for (unsigned l : len[g]) {
        std::string s; int k = int(tree.size()) - 2; bool end = false;
        for (unsigned i = 0; i < l * 8 && !end; i++) { int v = tree.at(size_t(k + (in.at(p + i / 8) >> (i % 8) & 1))); if (v >= 0) { k = v; continue; } int c = -v - 1; k = int(tree.size()) - 2; if (!c) end = true; else if (c >= 128) s += dict.at(size_t(c - 128)); else s += char(c); }
        p += l; maxOut = std::max(maxOut, s.size()); txt[g].push_back(s); }
    for (auto& t : tr) if (t.g >= 0 && t.i >= 0 && t.g < int(ng) && t.i < int(txt[t.g].size())) { const std::string& s = t.t; if (s.size() <= maxOut) txt[t.g][t.i] = s; }
    V dictOut(in.begin() + long(dictAt), in.begin() + long(base)); // frequent letter groups of the new language replace the English ones if they fit
    size_t need = 0; for (auto& w : words) need += w.size() + 1; if (words.size() == dict.size() && ds + need <= base) { size_t head = ds - dictAt; unsigned at = 0; std::fill(dictOut.begin() + long(head), dictOut.end(), uint8_t(0)); for (size_t i = 0; i < words.size(); i++) { dictOut[2 + i * 2] = uint8_t(at); dictOut[3 + i * 2] = uint8_t(at >> 8); std::copy(words[i].begin(), words[i].end(), dictOut.begin() + long(head + at)); at += unsigned(words[i].size() + 1); } dict = words; }
    std::vector<bool> use(128, true); std::vector<int> order; for (int i = 0; i < int(dict.size()); i++) order.push_back(i); std::sort(order.begin(), order.end(), [&](int a, int b) { return dict[a].size() > dict[b].size(); });
    auto symbols = [&](const std::string& s) { std::vector<int> o; for (size_t i = 0; i < s.size();) { int hit = -1; for (int d : order) if (use[d] && dict[d].size() > 1 && !s.compare(i, dict[d].size(), dict[d])) { hit = d; break; } if (hit >= 0) { o.push_back(128 + hit); i += dict[hit].size(); } else o.push_back(uint8_t(s[i++])); } o.push_back(0); return o; };
    std::map<int, long> freq; for (;;) { // stay within the original number of codes
        freq.clear(); for (auto& g : txt) for (auto& s : g) for (int c : symbols(s)) freq[c]++;
        if (freq.size() * 2 - 2 <= tree.size()) break; int w = -1; for (auto& f : freq) if (f.first >= 128 && (w < 0 || f.second < freq[w])) w = f.first; if (w < 0) break; use[size_t(w - 128)] = false; }
    using N = std::pair<long, int>; std::priority_queue<N, std::vector<N>, std::greater<N>> q; for (auto& f : freq) q.push({f.second, -f.first - 1}); std::vector<int> nt;
    while (q.size() > 1) { N a = q.top(); q.pop(); N b = q.top(); q.pop(); int at = int(nt.size()); nt.push_back(a.second); nt.push_back(b.second); q.push({a.first + b.first, at}); }
    std::map<int, std::vector<bool>> code; struct St { int n; std::vector<bool> c; }; std::vector<St> st{{int(nt.size()) - 2, {}}};
    while (!st.empty()) { St s = st.back(); st.pop_back(); for (int b = 0; b < 2; b++) { auto c = s.c; c.push_back(b); int v = nt[size_t(s.n + b)]; if (v < 0) code[-v - 1] = c; else st.push_back({v, c}); } }
    bool bad = false; V out, lens, body; auto w16 = [](V& o, unsigned v) { o.push_back(uint8_t(v)); o.push_back(uint8_t(v >> 8)); }; w16(out, ng);
    for (unsigned g = 0; g < ng; g++) { size_t at = body.size(); for (auto& s : txt[g]) { size_t b0 = body.size(); int bit = 0; for (int c : symbols(s)) for (bool b : code[c]) { if (!bit) body.push_back(0); if (b) body.back() |= uint8_t(1 << bit); bit = (bit + 1) & 7; } if (body.size() - b0 > maxLen) { fprintf(stderr, "language pack: text %u:%d is too long (%zu of %u bytes)\n", g, int(&s - &txt[g][0]), body.size() - b0, maxLen); bad = true; } w16(lens, unsigned(body.size() - b0)); } unsigned long n = (unsigned long)(body.size() - at); w16(out, cnt[g]); w16(out, n & 0xffff); w16(out, unsigned(n >> 16)); }
    if (bad) throw 2; out.insert(out.end(), lens.begin(), lens.end()); w16(out, unsigned(nt.size())); for (int v : nt) w16(out, unsigned(v) & 0xffff); out.insert(out.end(), dictOut.begin(), dictOut.end()); out.insert(out.end(), body.begin(), body.end()); return out;
}
void patchFont(V& d) {
    if (d.size() < 20 || d[3] != 0x21 || d[4] != 0x7f) return; int bpr = d[2], h = d[6]; size_t hdr = 10 + (d[7] == 0xff ? 128 : 0) + (d[8] == 0xff ? 128 : 0); if (hdr + size_t(95 * bpr * h) != d.size()) return;
    auto at = [&](char c) { return hdr + size_t(uint8_t(c) - 33) * bpr * h; }; using G = std::vector<std::vector<bool>>;
    auto get = [&](char c) { G g(h, std::vector<bool>(bpr * 8)); for (int y = 0; y < h; y++) for (int x = 0; x < bpr * 8; x++) g[y][x] = d[at(c) + y * bpr + x / 8] >> (7 - x % 8) & 1; return g; };
    auto box = [&](const G& g, int& l, int& r, int& t, int& b) { l = t = 99; r = b = -1; for (int y = 0; y < h; y++) for (int x = 0; x < bpr * 8; x++) if (g[y][x]) { l = std::min(l, x); r = std::max(r, x); t = std::min(t, y); b = std::max(b, y); } };
    int al, ar, at_, base; G a0 = get('a'); box(a0, al, ar, at_, base);
    for (auto& u : kSub) {
        G g = get(u.base); int l, r, t, b; box(g, l, r, t, b); if (r < 0) continue;
        if (u.slot == '#') { static const char* const sz[] = {".##.", "#..#", "#.#.", "#..#", "#..#", "#.#."}; int n = std::min(6, base + 1); g = G(h, std::vector<bool>(bpr * 8)); for (int y = 0; y < n; y++) for (int x = 0; x < std::min(4, bpr * 8); x++) g[base - n + 1 + y][x] = sz[y + (n < 6 && y > 2 ? 1 : 0)][x] == '#'; }
        else {
            // u and U have open tops: without an empty row the dots would just make the strokes longer.
            int want = u.base == 'u' || u.base == 'U' ? 2 : b - t >= 4 ? (t == 0 ? 1 : 2) : t;
            while (t < want && b - t >= 3) { for (int y = t + 1; y > t; y--) g[y] = g[y - 1]; g[t] = std::vector<bool>(bpr * 8); t++; }
            int row = t >= 2 ? t - 2 : 0, w = r - l + 1, p = w > 4 ? l + 1 : l, q = w > 4 ? r - 1 : r; g[row][p] = g[row][q] = true; }
        for (int y = 0; y < h; y++) for (int k = 0; k < bpr; k++) { uint8_t v = 0; for (int x = 0; x < 8; x++) v = uint8_t(v << 1 | (g[y][k * 8 + x] ? 1 : 0)); d[at(u.slot) + y * bpr + k] = v; }
        for (size_t o = 10; o + 128 <= hdr; o += 128) d[o + uint8_t(u.slot)] = d[o + uint8_t(u.slot == '#' ? 'o' : u.base)];
    }
}
}
std::string langEncode(std::string s) { return encode(std::move(s)); }
static LangPack readPack(std::istream& f) {
    LangPack p; std::string l; if (!std::getline(f, l) || l.rfind("HOBOKEN-LANG 1", 0) != 0) return p;
    auto plain = [](const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '\r') continue; if (s[i] != '\\' || i + 1 >= s.size()) { o += s[i]; continue; } switch (s[++i]) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'v': o += '\x0b'; break; case 'p': o += '\x14'; break; case 'o': o += '\x01'; break; default: o += s[i]; } } return encode(o); };
    while (std::getline(f, l)) { size_t a = l.find('\t'), b = a == std::string::npos ? a : l.find('\t', a + 1); if (b == std::string::npos) continue; std::string kind = l.substr(0, a), key = l.substr(a + 1, b - a - 1), text = plain(l.substr(b + 1));
        if (kind == "T") { size_t c = key.find(':'); if (c != std::string::npos) p.texts.push_back({atoi(key.c_str()), atoi(key.c_str() + c + 1), text}); }
        else if (kind == "D") p.words.push_back(text); else if (kind == "S") p.strings[plain(key)] = text; else if (kind == "O") p.objects[key] = text; else if (kind == "V") p.verbs[key] = text; else if (kind == "C") p.commands[key] = text; }
    p.ok = !p.texts.empty(); return p;
}
LangPack loadLangPack(const fs::path& file) { std::error_code ec; auto n = fs::file_size(file, ec); if (ec || n > (8u << 20)) return {}; std::ifstream f(file, std::ios::binary); return readPack(f); }
LangPack openSealedPack(const unsigned char* d, size_t n, const fs::path& game) {
    fs::path t = find(game, "HOBOSTR.DAT"); if (t.empty()) return {}; std::ifstream g(t, std::ios::binary); const std::string key = sha256(g); std::string o(n, '\0');
    for (size_t i = 0; i < n; i += 32) { std::istringstream q("hoboken-lang:" + key + ":" + std::to_string(i / 32)); std::string h = sha256(q); for (size_t k = 0; k < 32 && i + k < n; k++) o[i + k] = char(d[i + k] ^ std::stoi(h.substr(k * 2, 2), nullptr, 16)); if (!i && o.compare(0, 14, "HOBOKEN-LANG 1")) return {}; }
    std::istringstream f(o); return readPack(f);
}
fs::path buildLangPack(const fs::path& game, const fs::path& cache, const LangPack& pack) {
    if (!pack.ok) return {}; std::error_code ec; fs::create_directories(cache, ec);
    std::vector<Tr> tr; for (auto& t : pack.texts) tr.push_back({t.group, t.index, t.text});
    try { V t = load(find(game, "HOBOSTR.DAT")); if (t.empty()) return {}; store(cache / "HOBOSTR.DAT", buildText(t, tr, pack.words)); } catch (...) { return {}; }
    { V e = load(find(game, "SLH.EXE")); static const uint8_t sig[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0E, 0x57, 0x56, 0x8B, 0x4E, 0x06}; // numbers in words live in an overlay
      if (e.size() > 0x56980 && std::equal(sig, sig + sizeof sig, e.begin() + 0x56968)) { e[0x56968] = 0xF1; e[0x56969] = 0xF7; e[0x5696A] = 0xCB;
        static const uint8_t cmd[] = {0xB8, 1, 0, 0x50, 0x9A}; if (std::equal(cmd, cmd + 5, e.begin() + 0x51B50)) { e[0x51B50] = 0xF1; e[0x51B51] = 0xF6; e[0x51B52] = 0x6A; e[0x51B53] = 1; } // end of the command line builder
        store(cache / "SLH.EXE", e); } }
    for (const char* n : {"HOBO_00.FNT", "HOBO_01.FNT", "HOBO_09.FNT", "HOBO_10.FNT", "HOBO_13.FNT", "HOBO_14.FNT", "HOBO_15.FNT", "HOBO_16.FNT"}) { V f = load(find(game, n)); if (f.empty()) continue; patchFont(f); store(cache / n, f); }
    return cache;
}
