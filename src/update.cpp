#include "update.h"
#include "net.h"
#include "sha256.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>
#if !defined(_WIN32) && !defined(__APPLE__)
#include <unistd.h>
#endif
#ifdef _WIN32
extern "C" __declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(void*, wchar_t*, unsigned long);
#endif
namespace fs = std::filesystem; using std::string;
static string u8(const fs::path& p) { auto s = p.u8string(); return string(s.begin(), s.end()); }
string sha256File(const fs::path& p) { std::ifstream f(p, std::ios::binary); return f ? sha256(f) : string(); }
static string field(const string& j, const char* k, size_t from, size_t to) { size_t p = j.find("\"" + string(k) + "\"", from); if (p == string::npos || p >= to) return {}; p = j.find(':', p); p = j.find_first_not_of(" \t\r\n", p + 1); if (p == string::npos || j[p] != '"') return {}; size_t e = j.find('"', p + 1); return e == string::npos ? string() : j.substr(p + 1, e - p - 1); }
static bool command(std::initializer_list<const char*> l, string* out = nullptr) { std::vector<const char*> a(l); a.push_back(nullptr); SDL_Process* p = SDL_CreateProcess(a.data(), true); if (!p) return false; size_t n = 0; int ec = -1; void* q = SDL_ReadProcess(p, &n, &ec); if (out && q) out->assign(static_cast<char*>(q), n); SDL_free(q); SDL_DestroyProcess(p); return ec == 0; }
bool Updater::newer(const string& a, const string& b) { int x[3] = {}, y[3] = {}; if (sscanf(a.c_str(), "%d.%d.%d", x, x + 1, x + 2) < 2) return false; sscanf(b.c_str(), "%d.%d.%d", y, y + 1, y + 2); for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] > y[i]; return false; }
Updater::Updater(fs::path pref, string version, bool enabled) : pref_(std::move(pref)), version_(std::move(version)) {
    std::error_code ec; api_ = "https://api.github.com/repos/Schnubbirunkel/hoboken-engine/releases/latest"; const char* t = SDL_getenv("HOBOKEN_UPDATE_TEST_URL"); if (t && !strncmp(t, "http://127.0.0.1:", 17)) api_ = t;
    // what can be replaced: the .app bundle, the .exe, the program of an unpacked .tar.gz or the AppImage
#if defined(__APPLE__)
    const char* b = SDL_GetBasePath(); if (b) { string s = b; size_t p = s.find(".app/"); if (p != string::npos && s.find("/AppTranslocation/") == string::npos) target_ = fs::u8path(s.substr(0, p + 4)); }
#elif defined(_WIN32)
    wchar_t w[1024]; if (GetModuleFileNameW(nullptr, w, 1024)) target_ = w; if (!target_.empty()) fs::remove(fs::path(target_) += ".old", ec);
#else
    fs::path exe = fs::read_symlink("/proc/self/exe", ec), dir = exe.parent_path(); const char *i = SDL_getenv("APPIMAGE"), *ad = SDL_getenv("APPDIR");
    if (exe.filename() == "hoboken-engine" && fs::exists(dir / "recomplauncher.json", ec) && fs::exists(dir / "THIRD-PARTY.txt", ec)) { tar_ = true; if (access(dir.c_str(), W_OK) == 0) target_ = exe; }
    else if (i && ad && *ad) { string d = u8(fs::weakly_canonical(ad, ec)) + "/"; if (u8(exe).rfind(d, 0) == 0) target_ = i; } // another AppImage that started this program leaves its own APPIMAGE behind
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
        if (wantInstall_) { wantInstall_ = false; bool ok = false; try { ok = doInstall(); } catch (const std::exception&) {} state_ = ok ? Ready : Failed; continue; }
        if (state_ != Ready && (wantCheck_ || t > next)) { wantCheck_ = false; next = t + 6 * 3600 * 1000ull; try { doCheck(); } catch (const std::exception&) { state_ = Failed; } } }
}
void Updater::doCheck() {
    NetRequest q; q.url = api_; q.headers = {"Accept: application/vnd.github+json"}; NetReply r = netFetch(q); if (r.status != 200) { state_ = Failed; return; }
    const string& j = r.body; string tag = field(j, "tag_name", 0, j.size()); if (!tag.empty() && tag[0] == 'v') tag.erase(0, 1);
#if defined(__APPLE__)
    const char* end = "-Mac.dmg";
#elif defined(_WIN32)
    const char* end = "-Windows.exe";
#else
    const char* end = tar_ ? "-Linux.tar.gz" : "-Linux.AppImage";
#endif
    string url, sum; size_t p = j.find("\"assets\""); // every asset: name ... digest ... browser_download_url
    while (p != string::npos && (p = j.find("\"name\"", p)) != string::npos) { size_t e = j.find("\"browser_download_url\"", p); if (e == string::npos) break; size_t stop = j.find("\"name\"", e); if (stop == string::npos) stop = j.size(); string n = field(j, "name", p, stop); size_t l = strlen(end); if (n.size() > l && !n.compare(n.size() - l, l, end)) { url = field(j, "browser_download_url", p, stop); sum = field(j, "digest", p, stop); } p = e + 10; }
    bool safe = url.rfind("https://github.com/Schnubbirunkel/hoboken-engine/releases/download/", 0) == 0 || (api_.rfind("http://127", 0) == 0 && url.rfind("http://127.0.0.1:", 0) == 0);
    { std::lock_guard<std::mutex> l(mx_); latest_ = tag; asset_ = url; digest_ = sum; } state_ = newer(tag, version_) && safe && sum.rfind("sha256:", 0) == 0 ? Available : Current;
}
bool Updater::doInstall() {
    std::error_code ec; fs::path dl = pref_ / "update.download"; fs::remove(dl, ec); NetRequest q; q.url = asset_; q.download = dl; q.maxSeconds = 900; q.maxBytes = 300000000; q.redirects = true;
    if (netFetch(q).status != 200 || "sha256:" + sha256File(dl) != digest_) { fs::remove(dl, ec); return false; }
    fs::path fresh = target_, old = target_; fresh += ".new"; old += ".old"; fs::remove_all(fresh, ec); fs::remove_all(old, ec); ec.clear(); fs::path unpacked = pref_ / "update.unpacked";
#if defined(__APPLE__)
    string mnt = u8(pref_ / "update.mount"), app; fs::create_directories(mnt, ec); if (!command({"/usr/bin/hdiutil", "attach", "-nobrowse", "-readonly", "-noautoopen", "-mountpoint", mnt.c_str(), u8(dl).c_str()})) return false;
    for (auto& e : fs::directory_iterator(mnt, ec)) if (e.path().extension() == ".app") app = u8(e.path());
    bool ok = !app.empty() && command({"/usr/bin/ditto", app.c_str(), u8(fresh).c_str()}) && command({"/usr/bin/codesign", "--verify", "--deep", "--strict", u8(fresh).c_str()}); command({"/usr/bin/hdiutil", "detach", "-force", mnt.c_str()}); if (!ok) { fs::remove_all(fresh, ec); return false; }
#else
    if (tar_) { fs::remove_all(unpacked, ec); fs::create_directories(unpacked, ec); if (!command({"tar", "-xzf", u8(dl).c_str(), "-C", u8(unpacked).c_str(), "--strip-components=1", "--no-same-owner"})) { fs::remove_all(unpacked, ec); return false; } ec.clear(); }
    fs::copy_file(tar_ ? unpacked / "hoboken-engine" : dl, fresh, fs::copy_options::overwrite_existing, ec); if (ec) { std::error_code e2; fs::remove(fresh, e2); fs::remove_all(unpacked, e2); return false; }
#ifndef _WIN32
    fs::permissions(fresh, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
#endif
#endif
    fs::remove(dl, ec); ec.clear(); fs::rename(target_, old, ec); if (ec) { fs::remove_all(fresh, ec); return false; } fs::rename(fresh, target_, ec); if (ec) { std::error_code e2; fs::rename(old, target_, e2); return false; }
    if (tar_) { for (auto& e : fs::directory_iterator(unpacked, ec)) if (e.is_regular_file(ec) && e.path().filename() != "hoboken-engine") fs::copy_file(e.path(), target_.parent_path() / e.path().filename(), fs::copy_options::overwrite_existing, ec); fs::remove_all(unpacked, ec); } // licences, icon, recomplauncher.json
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
