#include "update.h"
#include "net.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(void*, wchar_t*, unsigned long);
#endif
namespace fs = std::filesystem; using std::string;
static string u8(const fs::path& p) { auto s = p.u8string(); return string(s.begin(), s.end()); }
string sha256File(const fs::path& p) {
    static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::ifstream f(p, std::ios::binary); if (!f) return {}; uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; uint64_t total = 0; bool last = false, pad = false;
    auto R = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    while (!last) {
        unsigned char b[64] = {}; size_t n = 0; if (!pad) { f.read(reinterpret_cast<char*>(b), 64); n = size_t(f.gcount()); total += n; }
        if (n < 64) { if (!pad) b[n] = 0x80; if (pad || n < 56) { uint64_t bits = total * 8; for (int i = 0; i < 8; i++) b[63 - i] = (unsigned char)(bits >> (8 * i)); last = true; } pad = true; }
        uint32_t w[64]; for (int i = 0; i < 16; i++) w[i] = uint32_t(b[i * 4]) << 24 | uint32_t(b[i * 4 + 1]) << 16 | uint32_t(b[i * 4 + 2]) << 8 | b[i * 4 + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (R(w[i - 15], 7) ^ R(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (R(w[i - 2], 17) ^ R(w[i - 2], 19) ^ w[i - 2] >> 10);
        uint32_t v[8]; memcpy(v, h, sizeof v);
        for (int i = 0; i < 64; i++) { uint32_t t = v[7] + (R(v[4], 6) ^ R(v[4], 11) ^ R(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], q = (R(v[0], 2) ^ R(v[0], 13) ^ R(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])); memmove(v + 1, v, 28); v[4] += t; v[0] = t + q; }
        for (int i = 0; i < 8; i++) h[i] += v[i]; }
    string s; char t[9]; for (uint32_t x : h) { snprintf(t, 9, "%08x", x); s += t; } return s;
}
static string field(const string& j, const char* k, size_t from, size_t to) { size_t p = j.find("\"" + string(k) + "\"", from); if (p == string::npos || p >= to) return {}; p = j.find(':', p); p = j.find_first_not_of(" \t\r\n", p + 1); if (p == string::npos || j[p] != '"') return {}; size_t e = j.find('"', p + 1); return e == string::npos ? string() : j.substr(p + 1, e - p - 1); }
static bool command(std::initializer_list<const char*> l, string* out = nullptr) { std::vector<const char*> a(l); a.push_back(nullptr); SDL_Process* p = SDL_CreateProcess(a.data(), true); if (!p) return false; size_t n = 0; int ec = -1; void* q = SDL_ReadProcess(p, &n, &ec); if (out && q) out->assign(static_cast<char*>(q), n); SDL_free(q); SDL_DestroyProcess(p); return ec == 0; }
bool Updater::newer(const string& a, const string& b) { int x[3] = {}, y[3] = {}; if (sscanf(a.c_str(), "%d.%d.%d", x, x + 1, x + 2) < 2) return false; sscanf(b.c_str(), "%d.%d.%d", y, y + 1, y + 2); for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i]; return false; }
Updater::Updater(fs::path pref, string version, bool enabled) : pref_(std::move(pref)), version_(std::move(version)) {
    std::error_code ec; api_ = "https://api.github.com/repos/Schnubbirunkel/hoboken-engine/releases/latest"; const char* t = SDL_getenv("HOBOKEN_UPDATE_TEST_URL"); if (t && !strncmp(t, "http://127.0.0.1:", 17)) api_ = t;
    // what can be replaced: the .app bundle, the .exe or the AppImage
#if defined(__APPLE__)
    const char* b = SDL_GetBasePath(); if (b) { string s = b; size_t p = s.find(".app/"); if (p != string::npos && s.find("/AppTranslocation/") == string::npos) target_ = fs::u8path(s.substr(0, p + 4)); }
#elif defined(_WIN32)
    wchar_t w[1024]; if (GetModuleFileNameW(nullptr, w, 1024)) target_ = w; if (!target_.empty()) fs::remove(fs::path(target_) += ".old", ec);
#else
    if (const char* i = SDL_getenv("APPIMAGE")) target_ = i;
#endif
    if (enabled) { wantCheck_ = true; state_ = Checking; th_ = std::thread([this] { run(); }); }
}
Updater::~Updater() { stop_ = true; if (th_.joinable()) th_.join(); }
string Updater::latest() { std::lock_guard<std::mutex> l(mx_); return latest_; }
void Updater::check() { if (th_.joinable() && state_ != Loading && state_ != Ready) { state_ = Checking; wantCheck_ = true; } }
void Updater::install() { if (state_ == Available && canInstall()) { state_ = Loading; wantInstall_ = true; } }
void Updater::run() {
    uint64_t next = 0;
    while (!stop_) { SDL_Delay(100); uint64_t t = SDL_GetTicks();
        if (wantInstall_) { wantInstall_ = false; state_ = doInstall() ? Ready : Failed; continue; }
        if (state_ != Ready && (wantCheck_ || t > next)) { wantCheck_ = false; next = t + 6 * 3600 * 1000ull; doCheck(); } }
}
void Updater::doCheck() {
    NetRequest q; q.url = api_; q.headers = {"Accept: application/vnd.github+json"}; NetReply r = netFetch(q); if (r.status != 200) { state_ = Failed; return; }
    const string& j = r.body; string tag = field(j, "tag_name", 0, j.size()); if (!tag.empty() && tag[0] == 'v') tag.erase(0, 1);
#if defined(__APPLE__)
    const char* end = "-Mac.dmg";
#elif defined(_WIN32)
    const char* end = "-Windows.exe";
#else
    const char* end = "-Linux.AppImage";
#endif
    string url, sum; size_t p = j.find("\"assets\""); // every asset: name ... digest ... browser_download_url
    while (p != string::npos && (p = j.find("\"name\"", p)) != string::npos) { size_t e = j.find("\"browser_download_url\"", p); if (e == string::npos) break; size_t stop = j.find("\"name\"", e); if (stop == string::npos) stop = j.size(); string n = field(j, "name", p, stop); size_t l = strlen(end); if (n.size() > l && !n.compare(n.size() - l, l, end)) { url = field(j, "browser_download_url", p, stop); sum = field(j, "digest", p, stop); } p = e + 10; }
    bool safe = url.rfind("https://github.com/Schnubbirunkel/hoboken-engine/releases/download/", 0) == 0 || (api_.rfind("http://127", 0) == 0 && url.rfind("http://127.0.0.1:", 0) == 0);
    { std::lock_guard<std::mutex> l(mx_); latest_ = tag; asset_ = url; digest_ = sum; } state_ = newer(tag, version_) && safe && sum.rfind("sha256:", 0) == 0 ? Available : Current;
}
bool Updater::doInstall() {
    std::error_code ec; fs::path dl = pref_ / "update.download"; fs::remove(dl, ec); NetRequest q; q.url = asset_; q.download = dl; q.maxSeconds = 900; q.maxBytes = 300000000; q.redirects = true;
    if (netFetch(q).status != 200 || "sha256:" + sha256File(dl) != digest_) { fs::remove(dl, ec); return false; }
    fs::path fresh = target_, old = target_; fresh += ".new"; old += ".old"; fs::remove_all(fresh, ec); fs::remove_all(old, ec); ec.clear();
#if defined(__APPLE__)
    string mnt = u8(pref_ / "update.mount"), app; fs::create_directories(mnt, ec); if (!command({"/usr/bin/hdiutil", "attach", "-nobrowse", "-readonly", "-noautoopen", "-mountpoint", mnt.c_str(), u8(dl).c_str()})) return false;
    for (auto& e : fs::directory_iterator(mnt, ec)) if (e.path().extension() == ".app") app = u8(e.path());
    bool ok = !app.empty() && command({"/usr/bin/ditto", app.c_str(), u8(fresh).c_str()}) && command({"/usr/bin/codesign", "--verify", "--deep", "--strict", u8(fresh).c_str()}); command({"/usr/bin/hdiutil", "detach", "-force", mnt.c_str()}); if (!ok) { fs::remove_all(fresh, ec); return false; }
#else
    fs::copy_file(dl, fresh, fs::copy_options::overwrite_existing, ec); if (ec) return false;
#ifndef _WIN32
    fs::permissions(fresh, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
#endif
#endif
    fs::remove(dl, ec); ec.clear(); fs::rename(target_, old, ec); if (ec) { fs::remove_all(fresh, ec); return false; } fs::rename(fresh, target_, ec); if (ec) { std::error_code e2; fs::rename(old, target_, e2); return false; }
#ifndef _WIN32
    fs::remove_all(old, ec); // Windows keeps the running file until the next start
#endif
    return true;
}
bool Updater::relaunch() {
    if (state_ != Ready) return false; string t = u8(target_);
#if defined(__APPLE__)
    const char* a[] = {"/usr/bin/open", "-n", t.c_str(), "--args", "--after-update", nullptr};
#else
    const char* a[] = {t.c_str(), "--after-update", nullptr};
#endif
    SDL_PropertiesID p = SDL_CreateProperties(); SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(a)); SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true); SDL_Process* q = SDL_CreateProcessWithProperties(p); SDL_DestroyProperties(p); return q != nullptr;
}
