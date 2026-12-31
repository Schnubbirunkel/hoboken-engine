#include "cloud.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
namespace fs = std::filesystem; using std::string;
#ifndef HOBOKEN_GOOGLE_ID
#define HOBOKEN_GOOGLE_ID ""
#endif
#ifndef HOBOKEN_GOOGLE_SECRET
#define HOBOKEN_GOOGLE_SECRET ""
#endif
string md5hex(const string& in) {
    static const uint32_t K[64] = {0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
    static const int R[16] = {7,12,17,22,5,9,14,20,4,11,16,23,6,10,15,21}; uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    string d = in; uint64_t bits = uint64_t(in.size()) * 8; d += char(0x80); while (d.size() % 64 != 56) d += '\0'; for (int i = 0; i < 8; i++) d += char(bits >> (8 * i));
    for (size_t o = 0; o < d.size(); o += 64) {
        uint32_t w[16]; for (int i = 0; i < 16; i++) { w[i] = 0; for (int j = 0; j < 4; j++) w[i] |= uint32_t(uint8_t(d[o + i * 4 + j])) << (8 * j); }
        uint32_t a = h[0], b = h[1], c = h[2], e = h[3];
        for (int i = 0; i < 64; i++) { uint32_t f; int g; switch (i / 16) { case 0: f = (b & c) | (~b & e); g = i; break; case 1: f = (e & b) | (~e & c); g = (5 * i + 1) % 16; break; case 2: f = b ^ c ^ e; g = (3 * i + 5) % 16; break; default: f = c ^ (b | ~e); g = 7 * i % 16; } f += a + K[i] + w[g]; a = e; e = c; c = b; int r = R[i / 16 * 4 + i % 4]; b += f << r | f >> (32 - r); }
        h[0] += a; h[1] += b; h[2] += c; h[3] += e; }
    string s; char t[3]; for (uint32_t v : h) for (int i = 0; i < 4; i++) { snprintf(t, 3, "%02x", v >> (8 * i) & 255); s += t; } return s;
}
namespace {
string u8(const fs::path& p) { auto s = p.u8string(); return string(s.begin(), s.end()); }
string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); return string((std::istreambuf_iterator<char>(f)), {}); }
int64_t now() { return int64_t(std::time(nullptr)); }
bool slot(const string& n) { return n.size() == 11 && n.compare(0, 4, "HOBO") == 0 && isdigit(uint8_t(n[4])) && isdigit(uint8_t(n[5])) && isdigit(uint8_t(n[6])) && n.compare(7, 4, ".SAV") == 0; }
// Enough JSON for the flat string/number fields used here.
string field(const string& j, const string& k, size_t from = 0) {
    size_t p = j.find("\"" + k + "\"", from); if (p == string::npos) return {}; p = j.find(':', p); if (p == string::npos) return {}; p = j.find_first_not_of(" \t\r\n", p + 1); if (p == string::npos) return {};
    if (j[p] != '"') return j.substr(p, j.find_first_of(",}] \r\n", p) - p);
    string o; for (p++; p < j.size() && j[p] != '"'; p++) { if (j[p] == '\\' && p + 1 < j.size()) p++; o += j[p]; } return o;
}
string enc(const string& s) { string o; char t[4]; for (uint8_t c : s) if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += char(c); else { snprintf(t, 4, "%%%02X", c); o += t; } return o; }
string quote(const string& s) { string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n' || c == '\r') continue; o += c; } return o + "\""; }
void privateFile(const fs::path& p, const string& d) { { std::ofstream f(p, std::ios::binary | std::ios::trunc); } std::error_code ec; fs::permissions(p, fs::perms::owner_read | fs::perms::owner_write, ec); std::ofstream f(p, std::ios::binary | std::ios::trunc); f << d; }
}
Cloud::Cloud(fs::path pref, fs::path saves) : pref_(std::move(pref)), saves_(std::move(saves)) {
    id_ = HOBOKEN_GOOGLE_ID; secret_ = HOBOKEN_GOOGLE_SECRET;
    std::ifstream f(pref_ / "google-client.ini"); for (string l; std::getline(f, l);) { while (!l.empty() && isspace(uint8_t(l.back()))) l.pop_back(); if (l.rfind("client_id=", 0) == 0) id_ = l.substr(10); if (l.rfind("client_secret=", 0) == 0) secret_ = l.substr(14); }
    if (const char* t = SDL_getenv("HOBOKEN_CLOUD_TEST_URL")) if (string(t).rfind("http://127.0.0.1:", 0) == 0) base_ = t; // automated tests
    refresh_ = slurp(pref_ / "cloud.token"); in_ = !refresh_.empty(); state_ = id_.empty() ? Unavailable : in_ ? Idle : SignedOut; wantSync_ = in_;
    if (!id_.empty()) th_ = std::thread([this] { run(); });
}
Cloud::~Cloud() { { std::lock_guard<std::mutex> l(mx_); stop_ = cancel_ = true; } cv_.notify_all(); if (th_.joinable()) th_.join(); }
void Cloud::signIn() { { std::lock_guard<std::mutex> l(mx_); if (id_.empty() || in_) return; wantIn_ = true; cancel_ = false; state_ = Starting; } cv_.notify_all(); }
void Cloud::signOut() { { std::lock_guard<std::mutex> l(mx_); wantOut_ = true; } cv_.notify_all(); }
void Cloud::cancel() { cancel_ = true; }
void Cloud::requestSync() { if (!in_) return; { std::lock_guard<std::mutex> l(mx_); wantSync_ = true; } cv_.notify_all(); }
void Cloud::deleted(const string& n) { if (!in_ || !slot(n)) return; { std::lock_guard<std::mutex> l(mx_); gone_.push_back(n); wantSync_ = true; } cv_.notify_all(); }
string Cloud::code() { std::lock_guard<std::mutex> l(mx_); return code_; } string Cloud::url() { std::lock_guard<std::mutex> l(mx_); return url_; }
void Cloud::finish(int maxMs) { if (!in_) return; requestSync(); std::unique_lock<std::mutex> l(mx_); cv_.wait_for(l, std::chrono::milliseconds(maxMs), [&] { return !wantSync_ && !busy_; }); }
void Cloud::run() {
    auto last = std::chrono::steady_clock::now();
    while (!stop_) {
        bool si, so, sy; { std::unique_lock<std::mutex> l(mx_); cv_.wait_for(l, std::chrono::seconds(5), [&] { return stop_ || wantIn_ || wantOut_ || wantSync_; }); if (stop_) break;
            si = wantIn_; so = wantOut_; sy = wantSync_ || (in_ && std::chrono::steady_clock::now() - last > std::chrono::minutes(5)); wantIn_ = wantOut_ = wantSync_ = false; busy_ = si || so || sy; }
        if (so) doSignOut(); if (si) { doSignIn(); sy = in_; }
        if (sy && in_ && !so) { state_ = Syncing; bool ok = sync(); last = std::chrono::steady_clock::now(); state_ = !in_ ? SignedOut : ok ? Idle : Failed; }
        { std::lock_guard<std::mutex> l(mx_); busy_ = false; } cv_.notify_all();
    }
}
// Uses the system's curl (part of macOS, Windows 10+ and practically every Linux). Options go through stdin so that tokens never show up in the process list.
Cloud::Resp Cloud::http(const string& method, const string& url, const std::vector<string>& headers, const string& data, const fs::path& upload, const fs::path& download) {
    string u = url; if (!base_.empty()) { size_t p = u.find('/', 8); u = base_ + u.substr(p); }
    string c = "silent\nmax-time = 25\nconnect-timeout = 10\nmax-filesize = 4000000\nproto = " + quote(base_.empty() ? "=https" : "=http") + "\nrequest = " + quote(method) + "\nurl = " + quote(u) + "\nwrite-out = \"\\n%{http_code}\"\n"; for (auto& h : headers) c += "header = " + quote(h) + "\n";
    if (!upload.empty()) c += "data-binary = " + quote("@" + u8(upload)) + "\n"; else if (!data.empty()) c += "data-raw = " + quote(data) + "\n"; else if (method == "POST") c += "data-raw = \"\"\n"; if (!download.empty()) c += "output = " + quote(u8(download)) + "\n";
    const char* a[] = {"curl", "-q", "-K", "-", nullptr}; SDL_Process* p = SDL_CreateProcess(a, true); if (!p) return {};
    if (SDL_IOStream* in = SDL_GetProcessInput(p)) { size_t o = 0; while (o < c.size()) { size_t n = SDL_WriteIO(in, c.data() + o, c.size() - o); if (!n && SDL_GetIOStatus(in) != SDL_IO_STATUS_NOT_READY) break; o += n; if (!n) SDL_Delay(1); } SDL_CloseIO(in); }
    size_t n = 0; int ec = -1; void* q = SDL_ReadProcess(p, &n, &ec); string s(q ? static_cast<char*>(q) : "", q ? n : 0); SDL_free(q); SDL_DestroyProcess(p); Resp r; size_t nl = s.rfind('\n'); if (nl == string::npos || ec) return {}; r.status = atoi(s.c_str() + nl + 1); r.body = s.substr(0, nl); return r;
}
void Cloud::saveToken() { privateFile(pref_ / "cloud.token", refresh_); }
void Cloud::doSignIn() {
    const std::vector<string> form = {"Content-Type: application/x-www-form-urlencoded"};
    Resp r = http("POST", "https://oauth2.googleapis.com/device/code", form, "client_id=" + enc(id_) + "&scope=" + enc("https://www.googleapis.com/auth/drive.appdata")); string dc = field(r.body, "device_code");
    if (r.status != 200 || dc.empty()) { state_ = Failed; return; }
    int wait = std::clamp(atoi(field(r.body, "interval").c_str()), 1, 30); int64_t end = now() + std::max(60, atoi(field(r.body, "expires_in").c_str()));
    { std::lock_guard<std::mutex> l(mx_); code_ = field(r.body, "user_code"); url_ = field(r.body, "verification_url"); } state_ = WaitingForUser;
    while (!stop_ && !cancel_ && now() < end) {
        for (int i = 0; i < wait * 10 && !stop_ && !cancel_; i++) SDL_Delay(100); if (stop_ || cancel_) break;
        r = http("POST", "https://oauth2.googleapis.com/token", form, "client_id=" + enc(id_) + "&client_secret=" + enc(secret_) + "&device_code=" + enc(dc) + "&grant_type=" + enc("urn:ietf:params:oauth:grant-type:device_code"));
        if (r.status == 200) { refresh_ = field(r.body, "refresh_token"); access_ = field(r.body, "access_token"); accessEnd_ = now() + atoi(field(r.body, "expires_in").c_str()) - 60; if (refresh_.empty()) break; saveToken(); in_ = true; state_ = Idle; return; }
        string e = field(r.body, "error"); if (e == "slow_down") wait += 5; else if (e != "authorization_pending" && r.status) { state_ = Failed; return; }
    }
    state_ = cancel_ ? SignedOut : Failed;
}
void Cloud::doSignOut() { if (!refresh_.empty()) http("POST", "https://oauth2.googleapis.com/revoke", {"Content-Type: application/x-www-form-urlencoded"}, "token=" + enc(refresh_)); refresh_.clear(); access_.clear(); in_ = false; std::error_code ec; fs::remove(pref_ / "cloud.token", ec); fs::remove(pref_ / "cloud.state", ec); state_ = SignedOut; }
bool Cloud::token() {
    if (!access_.empty() && now() < accessEnd_) return true;
    Resp r = http("POST", "https://oauth2.googleapis.com/token", {"Content-Type: application/x-www-form-urlencoded"}, "client_id=" + enc(id_) + "&client_secret=" + enc(secret_) + "&refresh_token=" + enc(refresh_) + "&grant_type=refresh_token");
    if (r.status == 200) { access_ = field(r.body, "access_token"); accessEnd_ = now() + atoi(field(r.body, "expires_in").c_str()) - 60; return !access_.empty(); }
    if (field(r.body, "error") == "invalid_grant") { refresh_.clear(); access_.clear(); in_ = false; std::error_code ec; fs::remove(pref_ / "cloud.token", ec); } return false;
}
bool Cloud::sync() {
    if (!token()) return false; const string api = "https://www.googleapis.com/drive/v3/files", up = "https://www.googleapis.com/upload/drive/v3/files/", auth = "Authorization: Bearer " + access_; std::error_code ec;
    struct Rem { string id, md5; }; std::map<string, Rem> rem; std::map<string, string> base, loc;
    Resp r = http("GET", api + "?spaces=appDataFolder&pageSize=1000&orderBy=" + enc("modifiedTime desc") + "&fields=" + enc("files(id,name,md5Checksum)"), {auth}, ""); size_t p = r.body.find("\"files\""); if (r.status != 200 || p == string::npos) return false;
    while ((p = r.body.find('{', p)) != string::npos) { size_t e = r.body.find('}', p); if (e == string::npos) break; string o = r.body.substr(p, e - p + 1), n = field(o, "name"); if (slot(n) && !rem.count(n)) rem[n] = {field(o, "id"), field(o, "md5Checksum")}; p = e; }
    { std::ifstream f(pref_ / "cloud.state"); string n, m; while (f >> n >> m) base[n] = m; }
    for (auto& e : fs::directory_iterator(saves_, ec)) { string n = u8(e.path().filename()); if (slot(n)) loc[n] = md5hex(slurp(e.path())); }
    auto store = [&] { std::ofstream f(pref_ / "cloud.state", std::ios::trunc); for (auto& b : base) f << b.first << ' ' << b.second << '\n'; };
    auto put = [&](const string& n) { // create an empty entry first, then send the content
        string id = rem.count(n) ? rem[n].id : ""; if (id.empty()) { Resp q = http("POST", api + "?fields=id", {auth, "Content-Type: application/json"}, "{\"name\":\"" + n + "\",\"parents\":[\"appDataFolder\"]}"); id = field(q.body, "id"); if (q.status != 200 || id.empty()) return false; }
        Resp q = http("PATCH", up + enc(id) + "?uploadType=media&fields=" + enc("id,md5Checksum"), {auth, "Content-Type: application/octet-stream"}, "", saves_ / n); if (q.status != 200 || field(q.body, "md5Checksum") != loc[n]) return false; rem[n] = {id, loc[n]}; base[n] = loc[n]; store(); return true; };
    auto keep = [&](const string& n) { fs::path b = pref_ / "save-backups"; fs::create_directories(b, ec); fs::copy_file(saves_ / n, b / (std::to_string(now()) + "-" + n), fs::copy_options::overwrite_existing, ec); return !ec; };
    auto get = [&](const string& n) {
        fs::path t = pref_ / "cloud.download"; Resp q = http("GET", api + "/" + enc(rem[n].id) + "?alt=media", {auth}, "", {}, t); if (q.status != 200 || md5hex(slurp(t)) != rem[n].md5) { fs::remove(t, ec); return false; }
        if (loc.count(n) && md5hex(slurp(saves_ / n)) != loc[n]) return false; // the game just wrote it, look again next time
        if (loc.count(n) && !keep(n)) return false; fs::path s = saves_ / (n + ".part"); fs::copy_file(t, s, fs::copy_options::overwrite_existing, ec); if (ec) return false; fs::rename(s, saves_ / n, ec); if (ec) return false; fs::remove(t, ec); loc[n] = base[n] = rem[n].md5; store(); return true; };
    bool ok = true; std::vector<string> gone; { std::lock_guard<std::mutex> l(mx_); gone.swap(gone_); }
    for (auto& n : gone) if (!loc.count(n) && rem.count(n) && base.count(n) && rem[n].md5 == base[n]) { Resp q = http("DELETE", api + "/" + enc(rem[n].id), {auth}, ""); if (q.status == 204 || q.status == 200 || q.status == 404) { rem.erase(n); base.erase(n); store(); } else { ok = false; std::lock_guard<std::mutex> l(mx_); gone_.push_back(n); } }
    std::map<string, int> all; for (auto& x : loc) all[x.first]; for (auto& x : rem) all[x.first];
    for (auto& x : all) {
        const string n = x.first; bool L = loc.count(n), C = rem.count(n), B = base.count(n);
        if (C && rem[n].md5.empty()) { if (L) ok &= put(n); continue; }                                        // interrupted upload
        if (L && C && loc[n] == rem[n].md5) { base[n] = loc[n]; continue; }
        if (!L) { ok &= get(n); continue; }
        if (!C) { if (B && base[n] == loc[n]) { if (keep(n)) { fs::remove(saves_ / n, ec); base.erase(n); } } else ok &= put(n); continue; } // deleted on another device / new here
        if (B && base[n] == loc[n]) { ok &= get(n); continue; } if (B && base[n] == rem[n].md5) { ok &= put(n); continue; }
        int i = 0; char t[16]; do snprintf(t, 16, "HOBO%03d.SAV", i++); while (i < 1000 && (loc.count(t) || rem.count(t))); // both changed: keep both, ours moves to a free slot
        if (i >= 1000) { ok = false; continue; } fs::copy_file(saves_ / n, saves_ / t, ec); if (ec) { ok = false; continue; } loc[t] = loc[n]; ok &= put(t); ok &= get(n);
    }
    for (auto i = base.begin(); i != base.end();) if (!loc.count(i->first) && !rem.count(i->first)) i = base.erase(i); else ++i; store(); return ok;
}
