#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <mutex>
#include "cloud.h"
#include "feats.h"
#include "lang.h"
#include "langpack.h"
#include "log.h"
#include "machine.h"
#include "pad.h"
#include "scale.h"
#include "steps.h"
#include "update.h"
extern const unsigned char kLangDe[]; extern const size_t kLangDeSize; // lang/de.pack, sealed
struct Config { std::string game, roms; int mt32 = 0, full = 0, keepFull = -1, aspect = 0, filter = 0, scan = 0, music = 80, voice = 100, fx = -1, lang = -1; PadMap pad; };
static std::string gPref; static std::mutex gMx; static std::string gPicked; static int gHasPick = 0;
static std::string u8(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
static fs::path pth(const std::string& s) { return fs::u8path(s); }
static void loadCfg(Config& c) {
    std::ifstream f(pth(gPref) / "settings.ini"); std::string l;
    while (std::getline(f, l)) { auto e = l.find('='); if (e == std::string::npos) continue; std::string k = l.substr(0, e), v = l.substr(e + 1); if (k == "game") c.game = v; if (k == "mt32roms") c.roms = v; if (c.pad.load(k, v)) continue; for (auto& q : {std::pair<const char*, int*>{"fullscreen", &c.full}, {"aspect", &c.aspect}, {"filter", &c.filter}, {"scanlines", &c.scan}, {"music", &c.music}, {"voice", &c.voice}, {"effects", &c.fx}, {"lang", &c.lang}, {"mt32", &c.mt32}}) if (k == q.first) *q.second = atoi(v.c_str()); }
    c.pad.upgrade(); c.aspect = std::clamp(c.aspect, 0, 2); c.filter = std::clamp(c.filter, 0, 2); c.music = std::clamp(c.music, 0, 100); c.voice = std::clamp(c.voice, 0, 100); c.fx = c.fx < 0 ? c.voice : std::min(c.fx, 100); // one control for both until 0.8.4
    if (c.lang < 0 || c.lang > 3) { c.lang = 0; int n = 0; if (SDL_Locale** q = SDL_GetPreferredLocales(&n)) { if (n) { std::string s = q[0]->language; c.lang = s == "de" ? 1 : s == "fr" ? 2 : s == "es" ? 3 : 0; } SDL_free(q); } }
}
static void saveCfg(const Config& c) { std::ofstream f(pth(gPref) / "settings.ini"); f << "game=" << c.game << "\nmt32roms=" << c.roms << "\nmt32=" << c.mt32 << "\nfullscreen=" << (c.keepFull < 0 ? c.full : c.keepFull) << "\naspect=" << c.aspect << "\nfilter=" << c.filter << "\nscanlines=" << c.scan << "\nmusic=" << c.music << "\nvoice=" << c.voice << "\neffects=" << c.fx << "\nlang=" << c.lang << "\n" << c.pad.save(); }
static void SDLCALL picked(void* kind, const char* const* l, int) { if (l && l[0]) { std::lock_guard<std::mutex> g(gMx); gPicked = l[0]; gHasPick = kind ? 2 : 1; } }
// Accepts the folder itself or a parent (e.g. an unpacked archive or a .app bundle).
static fs::path findGame(const fs::path& d) {
    std::error_code ec; int n = 0;
    if (d.empty()) return {};
    for (fs::recursive_directory_iterator i(d, fs::directory_options::skip_permission_denied, ec), e; !ec && i != e && n++ < 20000; i.increment(ec)) { if (i.depth() > 6) { i.disable_recursion_pending(); continue; } std::string s = u8(i->path().filename()); for (auto& c : s) c = toupper((unsigned char)c); if (s == "SLH.EXE") return i->path().parent_path(); }
    return {};
}
static int scancode(SDL_Scancode s, bool& ext) {
    ext = false; if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) { static const uint8_t t[] = {0x1E,0x30,0x2E,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1F,0x14,0x16,0x2F,0x11,0x2D,0x15,0x2C}; return t[s - SDL_SCANCODE_A]; }
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_0) return 2 + s - SDL_SCANCODE_1; if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F10) return 0x3B + s - SDL_SCANCODE_F1;
    switch (s) {
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return 0x1C; case SDL_SCANCODE_ESCAPE: return 1; case SDL_SCANCODE_BACKSPACE: return 0x0E; case SDL_SCANCODE_TAB: return 0x0F; case SDL_SCANCODE_SPACE: return 0x39;
    case SDL_SCANCODE_MINUS: return 0x0C; case SDL_SCANCODE_EQUALS: return 0x0D; case SDL_SCANCODE_LEFTBRACKET: return 0x1A; case SDL_SCANCODE_RIGHTBRACKET: return 0x1B; case SDL_SCANCODE_BACKSLASH: return 0x2B; case SDL_SCANCODE_SEMICOLON: return 0x27; case SDL_SCANCODE_APOSTROPHE: return 0x28; case SDL_SCANCODE_GRAVE: return 0x29; case SDL_SCANCODE_COMMA: return 0x33; case SDL_SCANCODE_PERIOD: return 0x34; case SDL_SCANCODE_SLASH: return 0x35;
    case SDL_SCANCODE_LSHIFT: return 0x2A; case SDL_SCANCODE_RSHIFT: return 0x36; case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return 0x1D; case SDL_SCANCODE_LALT: case SDL_SCANCODE_RALT: return 0x38;
    case SDL_SCANCODE_KP_7: return 0x47; case SDL_SCANCODE_KP_8: return 0x48; case SDL_SCANCODE_KP_9: return 0x49; case SDL_SCANCODE_KP_4: return 0x4B; case SDL_SCANCODE_KP_6: return 0x4D; case SDL_SCANCODE_KP_1: return 0x4F; case SDL_SCANCODE_KP_2: return 0x50; case SDL_SCANCODE_KP_3: return 0x51;
    case SDL_SCANCODE_HOME: ext = true; return 0x47; case SDL_SCANCODE_UP: ext = true; return 0x48; case SDL_SCANCODE_PAGEUP: ext = true; return 0x49; case SDL_SCANCODE_LEFT: ext = true; return 0x4B; case SDL_SCANCODE_RIGHT: ext = true; return 0x4D; case SDL_SCANCODE_END: ext = true; return 0x4F; case SDL_SCANCODE_DOWN: ext = true; return 0x50; case SDL_SCANCODE_PAGEDOWN: ext = true; return 0x51; case SDL_SCANCODE_DELETE: ext = true; return 0x53;
    default: return 0; }
}
// SDL's debug font is ASCII only, so accented letters are composed from a base letter and a mark.
static void drawText(SDL_Renderer* r, float x, float y, float s, const char* t) {
    struct Acc { uint32_t cp; char base; char mark; };
    static const Acc k[] = {{0xE4,'a',':'},{0xF6,'o',':'},{0xFC,'u',':'},{0xC4,'A',':'},{0xD6,'O',':'},{0xDC,'U',':'},{0xE9,'e','/'},{0xE8,'e','\\'},{0xE0,'a','\\'},{0xC9,'E','/'},{0xE7,'c',','},{0xE1,'a','/'},{0xED,'i','/'},{0xF3,'o','/'},{0xFA,'u','/'},{0xF1,'n','~'},{0xEA,'e','^'}};
    static const uint8_t sz[8] = {0x38,0x6C,0x6C,0x78,0x6C,0x6C,0x78,0x60}; std::string base; struct M { size_t i; char m; bool up; }; std::vector<M> marks;
    while (uint32_t c = SDL_StepUTF8(&t, nullptr)) { if (c < 128) { base += char(c); continue; } char b = '?', m = 0; if (c == 0xDF) { b = ' '; m = 's'; } for (auto& a : k) if (a.cp == c) { b = a.base; m = a.mark; } if (m) marks.push_back({base.size(), m, b >= 'A' && b <= 'Z'}); base += b; }
    SDL_SetRenderScale(r, s, s); SDL_RenderDebugText(r, x / s, y / s, base.c_str()); SDL_SetRenderScale(r, 1, 1);
    for (auto& q : marks) {
        auto dot = [&](int px, int py) { SDL_FRect f{x + (q.i * 8 + px) * s, y + (py - (q.up ? 2 : 0)) * s, s, s}; SDL_RenderFillRect(r, &f); };
        switch (q.m) { case ':': dot(1, 0); dot(2, 0); dot(5, 0); dot(6, 0); break; case '/': dot(4, 0); dot(5, 0); dot(3, 1); break; case '\\': dot(2, 0); dot(3, 0); dot(4, 1); break; case '^': dot(3, 0); dot(2, 1); dot(4, 1); break; case '~': dot(2, 0); dot(3, 0); dot(4, 1); dot(5, 1); dot(6, 0); dot(1, 1); break; case ',': dot(3, 7); dot(2, 8); break;
        case 's': for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (sz[j] >> (7 - i) & 1) dot(i, j); break; }
    }
}
int main(int argc, char** argv) {
    SDL_SetAppMetadata("Hoboken Engine", HOBOKEN_VERSION, "hoboken-engine");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD) && !SDL_Init(SDL_INIT_VIDEO)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hoboken Engine", SDL_GetError(), nullptr); return 1; }
    // RecompLauncher keeps everything a game writes in a folder of its own, updates the program itself and has a full-screen mode.
    const char* rl = SDL_getenv("RECOMPLAUNCHER"); const bool launcher = rl && *rl && strcmp(rl, "0"); const char* own = SDL_getenv("RECOMPLAUNCHER_DATA"), *mode = SDL_getenv("RECOMPLAUNCHER_MODE");
    if (launcher && own && *own) { gPref = own; std::error_code ec; fs::create_directories(pth(gPref), ec); } else { char* pp = SDL_GetPrefPath(nullptr, "HobokenEngine"); gPref = pp ? pp : "./"; SDL_free(pp); }
    Config cfg; loadCfg(cfg); if (launcher && mode && !strcmp(mode, "bigpicture") && !cfg.full) { cfg.keepFull = 0; cfg.full = 1; } std::string auto_; int autoMs = 0, exitCode = 0; bool wantMenu = false, noUpdate = launcher || SDL_getenv("HOBOKEN_NO_UPDATE") != nullptr, updateNow = false, afterUpdate = false; // launchers that manage updates themselves can switch the check off // --shot file ms: render one frame and quit (used by CI)
    for (int i = 1; i < argc; i++) { std::string a = argv[i]; if (a == "--shot" && i + 2 < argc) { auto_ = argv[i + 1]; autoMs = atoi(argv[i + 2]); i += 2; } else if (a == "--menu") wantMenu = true; else if (a == "--no-update") noUpdate = true; else if (a == "--update-now") updateNow = true; else if (a == "--after-update") afterUpdate = true; else if (a[0] != '-') cfg.game = a; }
    if (afterUpdate && SDL_getenv("HOBOKEN_UPDATE_TEST_URL")) { std::ofstream(pth(gPref) / "updated.txt") << HOBOKEN_VERSION; return 0; } // automated test
    if (auto_.empty()) logOpen(pth(gPref) / "hoboken.log", HOBOKEN_VERSION);
    SDL_Window* win; SDL_Renderer* ren; if (!SDL_CreateWindowAndRenderer("Hoboken Engine", 1280, 960, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (cfg.full ? SDL_WINDOW_FULLSCREEN : 0), &win, &ren)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hoboken Engine", SDL_GetError(), nullptr); return 1; }
    SDL_SetWindowMinimumSize(win, 480, 360); SDL_SetRenderVSync(ren, 1);
    SDL_AudioSpec sp{SDL_AUDIO_F32, 2, Audio::kRate}; SDL_AudioStream* au = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sp, nullptr, nullptr); if (au) SDL_ResumeAudioStreamDevice(au);
    std::unique_ptr<Machine> m; bool bad = false, menu = wantMenu, run = true; int sel = 0, runLang = 0; SDL_Texture* tex = nullptr; int tw = 0; SDL_FRect dst{0, 0, 1, 1}; std::vector<SDL_FRect> rows;
    bool mtOk = false, packOk = false, packNew = false; int runMt = 0; std::error_code dec; fs::create_directories(pth(gPref) / "saves", dec); Cloud cloud(pth(gPref), pth(gPref) / "saves");
    enum Item { M_RESUME, M_FULL, M_ASPECT, M_FILTER, M_SCAN, M_SOUND, M_ROMS, M_MUSIC, M_VOICE, M_FX, M_PAD, M_ACH, M_CLOUD, M_LANG, M_FOLDER, M_UPDATE, M_RESTART, M_QUIT, M_COUNT }; int armed = -1;
    // The controller page below the menu: two sticks, then one row for each button of the connected controller.
    enum PadRow { P_TASKL, P_SPEEDL, P_TASKR, P_SPEEDR, P_DEAD, P_CURVE, P_BUTTON }; const int kPadRows = 15; bool padPage = false; int psel = 0, ptop = 0; std::vector<int> prow;
    Feats feats; feats.open(pth(gPref) / "achievements.txt"); bool achPage = false; int asel = 0, atop = 0; const int kAchRows = 9; uint64_t noteEnd = 0; bool noteOn = false; // the list of achievements, and the notice about a new one
    Updater upd(pth(gPref), HOBOKEN_VERSION, !noUpdate); uint64_t barUntil = 0;
    enum { O_NO, O_LOST, O_BROKE } over = O_NO; uint64_t overAt = 0; // the game ended by itself: say why instead of just closing
    auto start = [&](const std::string& dir) { over = O_NO;
        fs::path g = findGame(pth(dir)); if (g.empty()) { bad = !dir.empty(); m.reset(); return; }
        fs::path sv = pth(gPref) / "saves"; std::error_code ec; fs::create_directories(sv, ec);
        auto next = std::make_unique<Machine>(); mtOk = cfg.mt32 && next->audio.mt32Open(cfg.roms); runMt = cfg.mt32;
        { std::ofstream f(sv / "LEGEND.INI", std::ios::binary); f << (mtOk ? "MUSIC=MT32 2 330\r\n" : "MUSIC=MUSIC\r\n") << "SOUND=BLASTER 5 220\r\nGAMEDATA=C:\\\r\nVOCDATA=C:\\\r\nSAVEDATA=C:\\\r\n"; }
        m = std::move(next); m->onSaved = [&](const std::string&) { cloud.requestSync(); }; m->onDeleted = [&](const std::string& n) { cloud.deleted(n); }; m->onMusic = [](const std::string& s) { logLine(s); }; std::string e; runLang = cfg.lang; packNew = false; LangPack pk; if (cfg.lang) { std::string n = std::string("hoboken-") + kLangCode[cfg.lang] + ".lang"; const char* bp = SDL_GetBasePath(); for (auto& d : {pth(gPref), g, pth(bp ? bp : "")}) if (!pk.ok) pk = loadLangPack(d / n); if (cfg.lang == 1) { LangPack own = openSealedPack(kLangDe, kLangDeSize, g); if (own.texts.size() > pk.texts.size()) pk = std::move(own); } }
        packOk = pk.ok; m->german = pk.ok && cfg.lang == 1; feats.attach(*m); bad = !m->boot(g, sv, e, buildLangPack(g, pth(gPref) / "lang", pk), &pk); if (bad) { m.reset(); return; } cfg.game = u8(g); saveCfg(cfg); };
    if (!cfg.game.empty()) start(cfg.game);
    auto again = [&] { if (SDL_GetTicks() < overAt + 800) return; start(cfg.game); if (m) m->skipIntro = true; }; // not with the press that was still meant for the fight
    auto pick = [&] { SDL_ShowOpenFolderDialog(picked, nullptr, win, nullptr, false); };
    auto full = [&] { cfg.full = !cfg.full; cfg.keepFull = -1; SDL_SetWindowFullscreen(win, cfg.full); saveCfg(cfg); };
    auto pickRoms = [&] { SDL_ShowOpenFolderDialog(picked, reinterpret_cast<void*>(1), win, nullptr, false); };
    auto act = [&](int i, int d) {
        int was = armed; armed = -1;
        switch (i) { case M_RESUME: if (m) menu = false; break; case M_FULL: full(); break; case M_ASPECT: cfg.aspect = (cfg.aspect + d + 3) % 3; break; case M_FILTER: cfg.filter = (cfg.filter + d + 3) % 3; break; case M_SCAN: cfg.scan = !cfg.scan; break;
        case M_SOUND: cfg.mt32 = !cfg.mt32; if (cfg.mt32 && cfg.roms.empty()) pickRoms(); break; case M_ROMS: pickRoms(); break;
        case M_MUSIC: cfg.music = (cfg.music + d * 10 + 110) % 110; break; case M_VOICE: cfg.voice = (cfg.voice + d * 10 + 110) % 110; break; case M_FX: cfg.fx = (cfg.fx + d * 10 + 110) % 110; break;
        case M_CLOUD: if (cloud.signedIn()) { if (was == i) cloud.signOut(); else armed = i; } else if (cloud.state() == Cloud::WaitingForUser) cloud.cancel(); else cloud.signIn(); break;
        case M_LANG: cfg.lang = (cfg.lang + d + 4) % 4; break; case M_FOLDER: pick(); break;
        case M_UPDATE: switch (upd.state()) { case Updater::Available: if (upd.canInstall()) upd.install(); else SDL_OpenURL("https://github.com/Schnubbirunkel/hoboken-engine/releases/latest"); break; case Updater::Ready: if (!m || was == i) { if (upd.relaunch()) run = false; } else armed = i; break; case Updater::Current: case Updater::Failed: upd.check(); break; default: break; } break; case M_RESTART: if (!m && !over) break; if (was == i || !m) { std::string g = cfg.game; start(g); menu = false; } else armed = i; break; case M_QUIT: run = false; break; } saveCfg(cfg); };
    // Game controller: what sticks and buttons do is set in cfg.pad. held = pressed now, live = pressed in the game and not in the menu.
    SDL_Gamepad* pad = nullptr; uint32_t held = 0, live = 0; int navDir = 0; uint64_t navAt = 0; bool padMode = false; float gx = 160, gy = 100; Steps padSteps(70, 420, 220), arrows(50, 400, 90); int btn = 0, padBtn = 0; int romState = 0; float wheel = 0;
    auto tap = [&](int sc, uint8_t a = 0) { if (m) { m->key(uint8_t(sc), true, a); m->key(uint8_t(sc), false); } };
    auto type = [&](const char* t) { for (; *t; t++) tap(0x56, uint8_t(*t)); };
    auto listPad = [&] { // every controller has these; paddles and the like only appear when they exist
        prow = {P_TASKL, P_SPEEDL, P_TASKR, P_SPEEDR, P_DEAD, P_CURVE}; for (int b : {0, 1, 2, 3, 9, 10, 21, 22, 4, 6, 7, 8, 11, 12, 13, 14, 15, 17, 16, 19, 18, 20}) if (b < 15 || b > 20 || (pad && SDL_GamepadHasButton(pad, SDL_GamepadButton(b)))) prow.push_back(P_BUTTON + b);
        prow.push_back(-1); prow.push_back(-2); psel = std::clamp(psel, 0, int(prow.size()) - 1); }; // -1 defaults, -2 back
    auto showMenu = [&](bool on) { if (on && m) { btn = 0; m->release(); } menu = on; padPage = achPage = false; armed = -1; };
    auto canTurn = [&](int i) { return i == M_FULL || (i >= M_ASPECT && i <= M_LANG && i != M_ROMS && i != M_CLOUD && i != M_PAD && i != M_ACH && !(i == M_SOUND && cfg.roms.empty())); };
    auto actPad = [&](int i, int d, bool turn) {
        int was = armed; armed = -1; int r = prow[i]; PadMap& p = cfg.pad; if (turn && r < 0) return;
        if (r == -2) { padPage = false; return; } if (r == -1) { if (was == i) p.reset(); else armed = i; }
        else if (r >= P_BUTTON) { int& a = p.act[r - P_BUTTON]; a = (a + d + A_COUNT) % A_COUNT; } else switch (r) {
            case P_TASKL: case P_TASKR: { int& t = p.task[r == P_TASKR]; t = (t + d + K_COUNT) % K_COUNT; break; } case P_SPEEDL: case P_SPEEDR: { int& v = p.speed[r == P_SPEEDR]; v = turn ? std::clamp(v + d, 1, 20) : v % 20 + 1; break; }
            case P_DEAD: p.dead = turn ? std::clamp(p.dead + d * 5, 5, 50) : p.dead % 50 + 5; break; case P_CURVE: p.curve = !p.curve; break; }
        saveCfg(cfg); };
    auto choose = [&](int d) { if (achPage) { if (asel == kFeatCount) achPage = false; } else if (sel == M_ACH && !padPage) { armed = -1; achPage = true; asel = atop = 0; } else if (padPage) actPad(psel, d, false); else if (sel == M_PAD) { armed = -1; padPage = true; psel = ptop = 0; listPad(); } else act(sel, d); };
    auto navigate = [&](int dir) { // 1 up, 2 down, 4 left, 8 right
        if (achPage) { if (dir & 3) asel = (asel + (dir & 1 ? kFeatCount : 1)) % (kFeatCount + 1); } else if (dir & 3) { int n = padPage ? int(prow.size()) : int(M_COUNT), &i = padPage ? psel : sel; i = (i + (dir & 1 ? n - 1 : 1)) % n; armed = -1; } else if (padPage) actPad(psel, dir & 4 ? -1 : 1, true); else if (canTurn(sel)) act(sel, dir & 4 ? -1 : 1); };
    auto leave = [&] { armed = -1; if (padPage) padPage = false; else if (achPage) achPage = false; else if (m) menu = false; };
    auto toPad = [&] { if (!padMode && m) { float cx, cy, sx = 1, sy = 1; int ww, wh, pw, ph; SDL_GetWindowSize(win, &ww, &wh); SDL_GetCurrentRenderOutputSize(ren, &pw, &ph); if (ww && wh) { sx = float(pw) / ww; sy = float(ph) / wh; } SDL_GetMouseState(&cx, &cy); gx = std::clamp((cx * sx - dst.x) * 320 / dst.w, 0.f, 319.f); gy = std::clamp((cy * sy - dst.y) * m->frameH / dst.h, 0.f, float(m->frameH - 1)); } padMode = true; }; // the pointer goes on from where the mouse left it
    auto stick = [&](int i, float& x, float& y) { x = y = 0; if (pad) { x = SDL_GetGamepadAxis(pad, i ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX) / 32767.f; y = SDL_GetGamepadAxis(pad, i ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY) / 32767.f; } };
    auto walking = [&] { int d = cfg.pad.walking(live); for (int i = 0; i < 2; i++) if (cfg.pad.task[i] == K_WALK) { float x, y; stick(i, x, y); d |= PadMap::dirs(x, y, cfg.pad.dead / 100.f); } return d; };
    auto clicks = [&] { int n = (cfg.pad.holding(live, A_CLICK) ? 1 : 0) | (cfg.pad.holding(live, A_RCLICK) ? 2 : 0); if (n != padBtn) { btn = (btn & ~padBtn) | n; padBtn = n; if (m) m->mouse(int(gx), int(gy), btn); } };
    auto letGo = [&] { live = 0; clicks(); padSteps.change(0, 0); };
    uint64_t hintUntil = SDL_GetTicks() + 12000; bool hint = false, wasHint = false; SDL_FRect skipBox{}; uint64_t skipAt = 0; // the opening: button that skips it, comes back with every input
    auto skip = [&] { if (!m || !m->intro || menu) return false; m->skipIntro = true; return true; };
    auto button = [&](int b, bool dn) {
        if (b < 0 || b >= PadMap::kButtons || dn == bool(held >> b & 1)) return; held = dn ? held | 1u << b : held & ~(1u << b);
        int a = cfg.pad.act[b], nav = b == SDL_GAMEPAD_BUTTON_DPAD_UP ? 1 : b == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? 2 : b == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? 4 : b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? 8 : 0;
        if (!dn) { live &= ~(1u << b); clicks(); if (m && !menu) if (int k = padSteps.change(walking(), SDL_GetTicks())) tap(k); return; }
        toPad();
        if (menu) { // fixed here, so that the menu stays usable with every assignment
            if (nav) { navigate(nav); navDir = nav; navAt = SDL_GetTicks() + 400; } else if (b == SDL_GAMEPAD_BUTTON_SOUTH) choose(1); else if (b == SDL_GAMEPAD_BUTTON_EAST) leave();
            else if (padPage) { for (size_t i = 0; i < prow.size(); i++) if (prow[i] == P_BUTTON + b) { psel = int(i); armed = -1; } } else if (a == A_SETTINGS) leave(); return; }
        hintUntil = SDL_GetTicks() + 5000; if (b == PadMap::kStart && !PadMap::rescue(held, b) && skip()) return;
        if (a == A_SETTINGS || PadMap::rescue(held, b)) { letGo(); showMenu(true); return; }
        if (!m) { if (b == SDL_GAMEPAD_BUTTON_SOUTH) { if (over) again(); else pick(); } else if (over && b == SDL_GAMEPAD_BUTTON_EAST && SDL_GetTicks() > overAt + 800) run = false; return; }
        live |= 1u << b; clicks();
        switch (a) { case A_ENTER: tap(0x1C); break; case A_ESC: tap(1); break; case A_GAMEMENU: tap(0x3C); break; case A_PGUP: tap(0x49); break; case A_PGDN: tap(0x51); break; case A_AUTO: m->autoFight(false); break; case A_AUTOALL: m->autoFight(true); break;
        case A_UP: case A_DOWN: case A_LEFT: case A_RIGHT: if (int k = padSteps.change(walking(), SDL_GetTicks())) tap(k); break;
        case A_DATE: { SDL_Time t; SDL_DateTime q; char z[24]; if (SDL_GetCurrentTime(&t) && SDL_TimeToDateTime(t, &q, true)) { snprintf(z, 24, "%04d-%02d-%02d %02d.%02d", q.year, q.month, q.day, q.hour, q.minute); type(z); } break; } } }; // name for a saved game
    uint64_t last = SDL_GetTicks(), born = last; std::vector<uint32_t> px, a, b; uint32_t shown = ~0u; int lastFilter = -1; SDL_Cursor* cur = nullptr; Machine::Cursor curShape{}; int curPx = 0; bool usingCur = false, redraw = true, padSeen = false, wasPad = false, wasMenu = false; Machine::Cursor padShape{}; uint64_t drawn = 0, eased = 0; float load = 0; uint64_t spent = 0, played = 0, noted = 0;
    while (run) {
        SDL_Event e; float scx = 1, scy = 1; { int ww, wh, pw, ph; SDL_GetWindowSize(win, &ww, &wh); SDL_GetCurrentRenderOutputSize(ren, &pw, &ph); if (ww && wh) { scx = float(pw) / ww; scy = float(ph) / wh; } }
        auto toGame = [&](float x, float y) { if (m) m->mouse(int((x * scx - dst.x) * 320 / dst.w), int((y * scy - dst.y) * m->frameH / dst.h), btn); };
        while (SDL_PollEvent(&e)) { if ((e.type >= SDL_EVENT_DISPLAY_FIRST && e.type <= SDL_EVENT_WINDOW_LAST) || e.type == SDL_EVENT_RENDER_TARGETS_RESET || e.type == SDL_EVENT_RENDER_DEVICE_RESET) redraw = true; if (e.type == SDL_EVENT_RENDER_DEVICE_RESET) { tw = 0; shown = ~0u; } switch (e.type) {
            case SDL_EVENT_QUIT: run = false; break;
            case SDL_EVENT_GAMEPAD_ADDED: if (!pad) { pad = SDL_OpenGamepad(e.gdevice.which); if (padPage) listPad(); } break;
            case SDL_EVENT_GAMEPAD_REMOVED: if (pad && SDL_GetGamepadID(pad) == e.gdevice.which) { SDL_CloseGamepad(pad); pad = nullptr; held = 0; letGo(); padMode = false; int n = 0; if (SDL_JoystickID* q = SDL_GetGamepads(&n)) { if (n) pad = SDL_OpenGamepad(q[0]); SDL_free(q); } if (padPage) listPad(); } break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP: if (e.gbutton.button < PadMap::kLT && pad && SDL_GetGamepadID(pad) == e.gbutton.which) button(e.gbutton.button, e.gbutton.down); break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION: if (int b = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? PadMap::kLT : e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER ? PadMap::kRT : 0; b && pad && SDL_GetGamepadID(pad) == e.gaxis.which) { if (e.gaxis.value > 13000) button(b, true); else if (e.gaxis.value < 8000) button(b, false); } break;
            case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
                bool dn = e.key.down; if (dn && !e.key.repeat && (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)))) { full(); break; }
                if (dn && e.key.key == SDLK_F12) { letGo(); showMenu(!menu); break; }
                if (m) m->modifiers(e.key.mod & SDL_KMOD_SHIFT, e.key.mod & SDL_KMOD_CTRL, (e.key.mod & SDL_KMOD_LALT) != 0);
                if (int bit = e.key.scancode == SDL_SCANCODE_UP ? 1 : e.key.scancode == SDL_SCANCODE_DOWN ? 2 : e.key.scancode == SDL_SCANCODE_LEFT ? 4 : e.key.scancode == SDL_SCANCODE_RIGHT ? 8 : 0; bit && !(menu && dn)) { // arrows: two together = diagonal
                    if (e.key.repeat || (dn && (e.key.mod & SDL_KMOD_GUI))) break;
                    if (int k = arrows.change(dn ? arrows.dir | bit : arrows.dir & ~bit, SDL_GetTicks()); k && !menu) tap(k); break; }
                if (menu && dn) { switch (e.key.key) { case SDLK_ESCAPE: leave(); break; case SDLK_UP: navigate(1); break; case SDLK_DOWN: navigate(2); break; case SDLK_LEFT: navigate(4); break; case SDLK_RIGHT: navigate(8); break; case SDLK_RETURN: case SDLK_SPACE: choose(1); break; } break; }
                if (dn) { hintUntil = SDL_GetTicks() + 5000; if (e.key.key == SDLK_ESCAPE && skip()) break; }
                bool ext; SDL_Scancode sc = e.key.scancode; if (e.key.key >= SDLK_A && e.key.key <= SDLK_Z) sc = SDL_Scancode(SDL_SCANCODE_A + e.key.key - SDLK_A);
                SDL_Keycode ch = SDL_GetKeyFromScancode(e.key.scancode, e.key.mod & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS | SDL_KMOD_MODE | SDL_KMOD_RALT), false); uint8_t asc = ch > 32 && ch < 127 && !(e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_LALT | SDL_KMOD_GUI)) ? uint8_t(ch) : 0;
                int c = scancode(sc, ext); if (!c && asc && !ext) c = 0x56; bool isMod = c == 0x2A || c == 0x36 || c == 0x1D || c == 0x38;
                if (m && c && !isMod && !(dn && (e.key.mod & SDL_KMOD_GUI))) m->key(c, dn, dn ? asc : 0); else if (!m && dn && e.key.key == SDLK_RETURN) { if (over) again(); else pick(); } else if (over && dn && !e.key.repeat && e.key.key == SDLK_ESCAPE && SDL_GetTicks() > overAt + 800) run = false; break; }
            case SDL_EVENT_MOUSE_MOTION: if (padMode && std::fabs(e.motion.xrel) + std::fabs(e.motion.yrel) < 2) break; padMode = false; hintUntil = SDL_GetTicks() + 5000; if (menu) { for (size_t i = 0; i < rows.size(); i++) if (e.motion.y * scy >= rows[i].y && e.motion.y * scy < rows[i].y + rows[i].h) { int& q = padPage ? psel : achPage ? asel : sel; int n = int(i) + (padPage ? ptop : achPage ? atop : 0); if (q != n) armed = -1; q = n; } } else toGame(e.motion.x, e.motion.y); break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
                bool dn = e.button.down; if (menu) { if (dn) for (size_t i = 0; i < rows.size(); i++) if (SDL_FPoint p{e.button.x * scx, e.button.y * scy}; SDL_PointInRectFloat(&p, &rows[i])) { (padPage ? psel : achPage ? asel : sel) = int(i) + (padPage ? ptop : achPage ? atop : 0); choose(e.button.button == SDL_BUTTON_RIGHT ? -1 : 1); break; } break; }
                if (!m) { if (dn) { if (over) again(); else pick(); } break; }
                if (SDL_FPoint p{e.button.x * scx, e.button.y * scy}; dn && hint && SDL_PointInRectFloat(&p, &skipBox) && skip()) break;
                int bit = e.button.button == SDL_BUTTON_LEFT ? 1 : e.button.button == SDL_BUTTON_RIGHT ? 2 : 0; btn = dn ? btn | bit : btn & ~bit; toGame(e.button.x, e.button.y); break; }
            case SDL_EVENT_MOUSE_WHEEL: if (menu) { if ((padPage || achPage) && e.wheel.y) navigate(e.wheel.y > 0 ? 1 : 2); } else if (m) { wheel -= e.wheel.y * 3; int n = int(wheel); wheel -= float(n); if (n) m->wheel(n); } break; // three lines per notch, touchpads send fractions
            case SDL_EVENT_WINDOW_FOCUS_LOST: letGo(); if (m) { m->modifiers(false, false, false); m->release(); } btn = 0; break;
            case SDL_EVENT_DROP_FILE: if (e.drop.data) {
                std::string d = e.drop.data; if (d.size() > 5 && d.compare(d.size() - 5, 5, ".lang") == 0) { fs::path f = pth(d); std::error_code ec; if (loadLangPack(f).ok) { fs::copy_file(f, pth(gPref) / f.filename(), fs::copy_options::overwrite_existing, ec); packNew = !ec; } } else start(d); } break;
        } }
        { std::lock_guard<std::mutex> g(gMx); if (gHasPick == 1) { start(gPicked); if (m) menu = false; } else if (gHasPick == 2) { cfg.roms = gPicked; Audio probe; mtOk = probe.mt32Open(cfg.roms); romState = mtOk ? 1 : -1; saveCfg(cfg); } gHasPick = 0; }
        uint64_t now = SDL_GetTicks(); int dt = int(std::min<uint64_t>(now - last, 100)); last = now;
        if (pad && m && !menu) {
            float vx = 0, vy = 0; bool slow = cfg.pad.holding(live, A_SLOW); for (int i = 0; i < 2; i++) { float x, y; stick(i, x, y); cfg.pad.move(i, x, y, slow, vx, vy); }
            if (vx || vy) { toPad(); redraw = true; hintUntil = now + 5000; gx = std::clamp(gx + vx * dt / 1000, 0.f, 319.f); gy = std::clamp(gy + vy * dt / 1000, 0.f, float(m->frameH - 1)); m->mouse(int(gx), int(gy), btn); }
            uint64_t t = SDL_GetTicks(); if (int k = padSteps.change(walking(), t)) tap(k); if (int k = padSteps.tick(t, m->keysTaken())) tap(k);
        } else if (pad && menu) { // left stick and D-pad move through the menu and repeat while held
            float x, y; stick(0, x, y); int d = std::hypot(x, y) < 0.5f ? 0 : std::fabs(y) >= std::fabs(x) ? (y < 0 ? 1 : 2) : x < 0 ? 4 : 8; for (int i = 0; i < 4; i++) if (held >> (SDL_GAMEPAD_BUTTON_DPAD_UP + i) & 1) d = 1 << i;
            if (d != navDir) { navDir = d; navAt = now + 400; if (d) navigate(d); } else if (d && now >= navAt) { navAt = now + 90; navigate(d); }
        }
        if (menu || !m) arrows.change(0, now); else if (int k = arrows.tick(SDL_GetTicks(), m->keysTaken())) tap(k);
        if (m && m->intro && m->skipIntro && !menu && now >= skipAt && m->keysTaken()) { tap(1); skipAt = now + 150; } // every part of the opening ends with its own Esc
        hint = m && m->intro && !m->skipIntro && !menu && now < hintUntil; if (hint != wasHint) redraw = true; wasHint = hint;
        if (m && !menu) {
            m->audio.musicVol = cfg.music / 80.f; m->audio.voiceVol = cfg.voice / 100.f; m->audio.fxVol = cfg.fx / 100.f; uint64_t t0 = SDL_GetTicksNS(); m->runMs(dt); auto& x = m->audio.mix;
            spent += SDL_GetTicksNS() - t0; played += dt;
            if (dt) { // a computer that cannot keep up gets a slower emulated processor instead of a stuttering game
                load += (float(SDL_GetTicksNS() - t0) / (dt * 1e6f) - load) * std::min(1.f, dt / 60.f); uint32_t& c = m->cpu.cost; if (load > 0.6f && c < 4) { c++; load *= 0.6f; } else if (load < 0.15f && c > 1 && now - eased > 2000) { c--; eased = now; } if (load > 0.4f) eased = now; }
            if (au) { // keep about 70 ms queued: tiny speed corrections instead of gaps or growing delay
                int q = SDL_GetAudioStreamQueued(au) / 8, want = Audio::kRate * 70 / 1000; if (q > Audio::kRate * 3 / 10) { SDL_ClearAudioStream(au); q = 0; }
                if (q == 0) { std::vector<float> z(want, 0.f); SDL_PutAudioStreamData(au, z.data(), int(z.size() * 4)); }
                SDL_SetAudioStreamFrequencyRatio(au, std::clamp(1.f + (q - want) / float(want) * 0.01f, 0.99f, 1.01f)); SDL_PutAudioStreamData(au, x.data(), int(x.size() * 4)); }
            x.clear(); if (now - noted > 1000) { noted = now; logGame(m->status()); }
            if (m->finished() || m->cpu.fault) { // "Quit" in the game closes the program, everything else gets an explanation
                over = m->failed() ? O_BROKE : m->defeated() ? O_LOST : O_NO; logLine((over == O_BROKE ? "the game stopped with an error\n  " : over ? "the party was defeated and the game ended\n  " : "the game was quit\n  ") + m->report()); logGame("none");
                if (!over) run = false; else { letGo(); btn = 0; overAt = SDL_GetTicks(); m.reset(); redraw = true; } }
        }
        feats.tick(m && !menu ? m.get() : nullptr, now); if (bool on = !feats.notes.empty(); on != noteOn || (on && now >= noteEnd)) { if (on && noteOn) { feats.notes.pop_front(); on = !feats.notes.empty(); } noteOn = on; noteEnd = now + 6000; redraw = true; }
        auto pointer = [&] { Machine::Cursor c; if (padMode) {
            if (SDL_CursorVisible()) SDL_HideCursor();
        } else if (m && !menu && m->hostCursor()) {
            if (m->cursor(c)) {
                int k = std::clamp(int(std::lround(dst.w / 320 / scx)), 1, 8);
                if (!cur || !(c == curShape) || k != curPx) {
                    if (SDL_Surface* q = SDL_CreateSurface(16 * k, 16 * k, SDL_PIXELFORMAT_ARGB8888)) {
                        for (int y = 0; y < 16 * k; y++) for (int x = 0; x < 16 * k; x++) { int bit = 0x8000 >> (x / k); uint32_t v = c.ink[y / k] & bit ? 0xFFFFFFFFu : c.keep[y / k] & bit ? 0u : 0xFF000000u; reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(q->pixels) + y * q->pitch)[x] = v; }
                        SDL_Cursor* n = SDL_CreateColorCursor(q, std::clamp(c.hx, 0, 15) * k, std::clamp(c.hy, 0, 15) * k); SDL_DestroySurface(q);
                        if (n) { SDL_SetCursor(n); if (cur) SDL_DestroyCursor(cur); cur = n; curShape = c; curPx = k; usingCur = true; } } }
                if (cur && !usingCur) { SDL_SetCursor(cur); usingCur = true; }
                if (!SDL_CursorVisible()) SDL_ShowCursor();
            } else if (hint != SDL_CursorVisible()) { if (hint) SDL_ShowCursor(); else SDL_HideCursor(); } // the opening has no pointer, the button needs one
        } else if (m && !menu) { if (SDL_CursorVisible()) SDL_HideCursor(); }
        else { if (usingCur) { SDL_SetCursor(SDL_GetDefaultCursor()); usingCur = false; } if (!SDL_CursorVisible()) SDL_ShowCursor(); } };
        // Nothing new to see: rest instead of drawing the same picture again. Now and then it is drawn anyway.
        if (padMode && m && !menu) { Machine::Cursor c{}; bool on = m->hostCursor() && m->cursor(c); if (on != padSeen || (on && !(c == padShape))) redraw = true; padSeen = on; padShape = c; } // the pointer is part of the picture here
        if (padMode != wasPad || menu != wasMenu) redraw = true; wasPad = padMode; wasMenu = menu; // a controller reports all the time, that alone changes nothing on the screen
        if (m && !menu && auto_.empty() && !redraw && m->frameId == shown && now >= barUntil && !(upd.state() == Updater::Available && !barUntil) && !updateNow && now - drawn < 250) { pointer(); SDL_Delay(8); continue; }
        redraw = false; drawn = now;
        int pw, ph; SDL_GetCurrentRenderOutputSize(ren, &pw, &ph); SDL_Rect safe{0, 0, 0, 0}; SDL_GetWindowSafeArea(win, &safe); // keeps the picture below a notch
        SDL_FRect area{safe.x * scx, safe.y * scy, safe.w * scx, safe.h * scy}; if (safe.w <= 0) area = {0, 0, float(pw), float(ph)};
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
        if (m) {
            int h = m->frameH, f = 1; bool fresh = m->frameId != shown || !tex; shown = m->frameId; if (fresh || cfg.filter != lastFilter) px.assign(m->picture.begin(), m->picture.begin() + 320 * h); const std::vector<uint32_t>* src = &px;
            if (cfg.filter != lastFilter) { fresh = true; lastFilter = cfg.filter; }
            if (cfg.filter == 2) { if (fresh) { epx(px, 320, h, a); epx(a, 640, h * 2, b); } src = &b; f = 4; }
            if (!tex || tw != 320 * f * 10000 + h) { if (tex) SDL_DestroyTexture(tex); tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 320 * f, h * f); tw = 320 * f * 10000 + h; }
            if (fresh) SDL_UpdateTexture(tex, nullptr, src->data(), 320 * f * 4);
            float ar = cfg.aspect == 0 ? 4.f / 3 : cfg.aspect == 1 ? 1.6f : area.w / area.h; dst.w = std::min(area.w, area.h * ar); dst.h = dst.w / ar; if (cfg.aspect == 1) { float k = std::floor(std::min(area.w / 320, area.h / h)); if (k >= 1) { dst.w = 320 * k; dst.h = h * k; } } dst.x = std::floor(area.x + (area.w - dst.w) / 2); dst.y = std::floor(area.y + (area.h - dst.h) / 2);
            if (cfg.filter == 0) { // sharp: integer pre-scale, then linear to the final size
                int k = std::max(1, int(std::ceil(dst.w / 320))); k = std::min(k, 8); static SDL_Texture* big = nullptr; static int bk = 0; if (!big || bk != k * 1000 + h) { if (big) SDL_DestroyTexture(big); big = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 320 * k, h * k); bk = k * 1000 + h; }
                SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST); SDL_SetRenderTarget(ren, big); SDL_RenderTexture(ren, tex, nullptr, nullptr); SDL_SetRenderTarget(ren, nullptr); SDL_SetTextureScaleMode(big, SDL_SCALEMODE_LINEAR); SDL_RenderTexture(ren, big, nullptr, &dst);
            } else { SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR); SDL_RenderTexture(ren, tex, nullptr, &dst); }
            if (cfg.scan && dst.h / h >= 2) { SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, 80); float s = dst.h / h; for (int y = 0; y < h; y++) { SDL_FRect r{dst.x, dst.y + (y + 0.6f) * s, dst.w, s * 0.4f}; SDL_RenderFillRect(ren, &r); } }
        }
        const char* const* T = kText[cfg.lang]; float s = std::max(1.f, std::floor(std::min(area.w / 420, area.h / 310))); rows.clear();
        auto text = [&](float x, float y, const char* t, uint32_t c) { SDL_SetRenderDrawColor(ren, c >> 16, c >> 8, c, 255); drawText(ren, x, y, s, t); };
        auto width = [&](const char* t) { return SDL_utf8strlen(t) * 8 * s; };
        if (menu) {
            SDL_FRect box{area.x + (area.w - 400 * s) / 2, area.y + (area.h - 296 * s) / 2, 400 * s, 296 * s}; SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, 130); SDL_RenderFillRect(ren, nullptr); SDL_SetRenderDrawColor(ren, 24, 14, 52, 245); SDL_RenderFillRect(ren, &box); SDL_SetRenderDrawColor(ren, 190, 90, 255, 255); SDL_RenderRect(ren, &box);
            Cloud::State cs = cloud.state();
            if (cs == Cloud::WaitingForUser && !padPage && !achPage) { // sign-in: show page and code, any selection of the menu item cancels
                auto mid = [&](float y, const char* t, uint32_t c, float k) { SDL_SetRenderDrawColor(ren, c >> 16, c >> 8, c, 255); drawText(ren, box.x + (box.w - SDL_utf8strlen(t) * 8 * s * k) / 2, box.y + y * s, s * k, t); };
                mid(40, T[S_CLOUD], 0xFFD23C, 1); mid(80, T[S_CASK1], 0xFFFFFF, 1); mid(100, cloud.url().c_str(), 0x8CE6FF, 1); mid(135, T[S_CASK2], 0xFFFFFF, 1); mid(158, cloud.code().c_str(), 0xFFD23C, 3); mid(230, T[S_CWAIT], 0xA090C0, 1); sel = M_CLOUD; rows.assign(M_COUNT, SDL_FRect{0, 0, 0, 0}); rows[M_CLOUD] = box;
            } else {
            auto row = [&](int i, bool on) { const int h = padPage ? 15 : achPage ? 25 : 13; SDL_FRect r{box.x + 8 * s, box.y + (32 + i * h) * s, box.w - 16 * s, h * s}; rows.push_back(r); if (on) { SDL_SetRenderDrawColor(ren, 98, 44, 160, 255); SDL_RenderFillRect(ren, &r); } return r; };
            if (padPage) {
                text(box.x + 16 * s, box.y + 14 * s, T[S_PAD], 0xFFD23C); int n = int(prow.size()); ptop = std::clamp(ptop, std::max(0, psel - kPadRows + 1), std::min(psel, n - kPadRows)); const PadMap& p = cfg.pad;
                for (int i = ptop; i < std::min(n, ptop + kPadRows); i++) {
                    int q = prow[i], b = q - P_BUTTON; SDL_FRect r = row(i - ptop, i == psel); std::string l, v;
                    if (q == -1) { l = T[S_PRESET]; if (armed == i) v = T[S_PAGAIN]; } else if (q == -2) l = T[S_PBACK];
                    else if (b >= 0) { l = T[S_BTN + b]; v = T[S_ACT + p.act[b]]; if (b < 4 && pad) switch (SDL_GetGamepadButtonLabel(pad, SDL_GamepadButton(b))) { case SDL_GAMEPAD_BUTTON_LABEL_A: l = "A"; break; case SDL_GAMEPAD_BUTTON_LABEL_B: l = "B"; break; case SDL_GAMEPAD_BUTTON_LABEL_X: l = "X"; break; case SDL_GAMEPAD_BUTTON_LABEL_Y: l = "Y"; break; case SDL_GAMEPAD_BUTTON_LABEL_CROSS: l = T[S_FACE]; break; case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: l = T[S_FACE + 1]; break; case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: l = T[S_FACE + 2]; break; case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: l = T[S_FACE + 3]; break; default: break; } }
                    else switch (q) { case P_TASKL: case P_TASKR: { int t = p.task[q == P_TASKR]; l = T[q == P_TASKR ? S_STR : S_STL]; v = T[t == K_POINTER ? S_KPTR : t == K_WALK ? S_KWALK : S_OFF]; break; } case P_SPEEDL: l = T[S_SPL]; v = std::to_string(p.speed[0]) + " / 20"; break; case P_SPEEDR: l = T[S_SPR]; v = std::to_string(p.speed[1]) + " / 20"; break; case P_DEAD: l = T[S_DEAD]; v = std::to_string(p.dead) + "%"; break; case P_CURVE: l = T[S_CURVE]; v = T[p.curve ? S_CFINE : S_CLIN]; break; }
                    text(r.x + 8 * s, r.y + 4 * s, l.c_str(), 0xFFFFFF); if (!v.empty()) text(r.x + r.w - 8 * s - width(v.c_str()), r.y + 4 * s, v.c_str(), armed == i ? 0xFFB070 : 0x8CE6FF);
                }
                SDL_FRect bar{box.x + box.w - 5 * s, box.y + (32 + 225.f * ptop / n) * s, 2 * s, 225.f * kPadRows / n * s}; SDL_SetRenderDrawColor(ren, 190, 90, 255, 255); SDL_RenderFillRect(ren, &bar); // how far the list is scrolled
                text(box.x + 16 * s, box.y + 265 * s, T[S_PHELP], 0xA090C0); text(box.x + 16 * s, box.y + 280 * s, T[S_PHELP2], 0xA090C0);
            } else if (achPage) {
                const bool de = cfg.lang == 1; int pts = 0, all = 0; for (int i = 0; i < kFeatCount; i++) { all += kFeats[i].points; if (feats.has(i)) pts += kFeats[i].points; }
                text(box.x + 16 * s, box.y + 14 * s, T[S_ACH], 0xFFD23C); std::string sum = std::to_string(feats.count()) + " / " + std::to_string(kFeatCount) + "   " + std::to_string(pts) + " / " + std::to_string(all) + " " + T[S_POINTS]; text(box.x + box.w - 16 * s - width(sum.c_str()), box.y + 14 * s, sum.c_str(), 0x8CE6FF);
                const int n = kFeatCount + 1; atop = std::clamp(atop, std::max(0, asel - kAchRows + 1), std::min(asel, n - kAchRows));
                for (int i = atop; i < atop + kAchRows; i++) { SDL_FRect r = row(i - atop, i == asel); if (i == kFeatCount) { text(r.x + 8 * s, r.y + 8 * s, T[S_PBACK], 0xFFFFFF); continue; }
                    const Feat& f = kFeats[i]; bool has = feats.has(i); int at, of; SDL_FRect mark{r.x + 6 * s, r.y + 4 * s, 8 * s, 8 * s}; SDL_SetRenderDrawColor(ren, 255, 210, 60, 255); if (has) SDL_RenderFillRect(ren, &mark); else { SDL_SetRenderDrawColor(ren, 120, 105, 150, 255); SDL_RenderRect(ren, &mark); }
                    text(r.x + 20 * s, r.y + 4 * s, de ? f.de : f.en, has ? 0xFFD23C : 0xC8C0D8); text(r.x + 20 * s, r.y + 14 * s, de ? f.deHow : f.enHow, has ? 0xFFFFFF : 0xA090C0);
                    std::string v = std::to_string(f.points); text(r.x + r.w - 8 * s - width(v.c_str()), r.y + 4 * s, v.c_str(), has ? 0xFFD23C : 0xA090C0); if (!has && feats.goal(i, at, of)) { v = std::to_string(at) + "/" + std::to_string(of); text(r.x + r.w - 8 * s - width(v.c_str()), r.y + 14 * s, v.c_str(), 0x8CE6FF); } }
                SDL_FRect bar{box.x + box.w - 5 * s, box.y + (32 + 225.f * atop / n) * s, 2 * s, 225.f * kAchRows / n * s}; SDL_SetRenderDrawColor(ren, 190, 90, 255, 255); SDL_RenderFillRect(ren, &bar); text(box.x + 16 * s, box.y + 280 * s, T[S_ACHHELP], 0xA090C0);
            } else {
            text(box.x + 16 * s, box.y + 14 * s, T[S_TITLE], 0xFFD23C); static const int lab[] = {S_RESUME, S_FULL, S_ASPECT, S_FILTER, S_SCAN, S_SOUND, S_ROMS, S_MUSIC, S_VOICE, S_FX, S_PAD, S_ACH, S_CLOUD, S_LANG, S_FOLDER, S_UPD, S_AGAIN, S_QUIT};
            for (int i = 0; i < M_COUNT; i++) {
                SDL_FRect r = row(i, i == sel); text(r.x + 8 * s, r.y + 3 * s, T[lab[i]], 0xFFFFFF);
                std::string v; switch (i) { case M_FULL: v = T[cfg.full ? S_ON : S_OFF]; break; case M_ASPECT: v = T[S_A43 + cfg.aspect]; break; case M_FILTER: v = T[S_FSHARP + cfg.filter]; break; case M_SCAN: v = T[cfg.scan ? S_ON : S_OFF]; break; case M_SOUND: v = T[cfg.mt32 ? S_MT32 : S_ADLIB]; break; case M_ROMS: if (romState < 0 || (m && runMt && !mtOk && !romState)) v = T[S_NOROMS]; else if (romState > 0 || mtOk) v = "OK"; break; case M_MUSIC: v = std::to_string(cfg.music) + "%"; break; case M_VOICE: v = std::to_string(cfg.voice) + "%"; break; case M_FX: v = std::to_string(cfg.fx) + "%"; break; case M_ACH: v = std::to_string(feats.count()) + " / " + std::to_string(kFeatCount); break; case M_LANG: v = T[S_LNAME]; if (cfg.lang && m && cfg.lang == runLang && !packOk && !packNew) v += std::string(" (") + T[S_NOPACK] + ")"; break;
                    case M_CLOUD: v = armed == i ? T[S_CSURE] : T[cs == Cloud::Unavailable ? S_CNONE : cs == Cloud::SignedOut ? S_COUT : cs == Cloud::Starting ? S_CSTART : cs == Cloud::Syncing ? S_CSYNC : cs == Cloud::Failed ? S_CFAIL : S_CIDLE]; break; case M_RESTART: if (armed == i) v = T[S_AGAIN2]; break;
                    case M_UPDATE: { Updater::State u = upd.state(); v = armed == i ? T[S_AGAIN2] : u == Updater::Checking ? T[S_UCHECK] : u == Updater::Available ? T[upd.canInstall() ? S_UAVAIL : S_UPAGE] : u == Updater::Loading ? T[S_ULOAD] : u == Updater::Ready ? T[S_UREADY] : u == Updater::Failed ? T[S_UFAIL] : u == Updater::Current ? T[S_UCUR] : launcher ? T[S_ULAUNCH] : "-"; size_t p = v.find("%s"); if (p != std::string::npos) v.replace(p, 2, upd.latest()); break; } }
                if (!v.empty()) text(r.x + r.w - 8 * s - width(v.c_str()), r.y + 3 * s, v.c_str(), armed == i ? 0xFFB070 : 0x8CE6FF);
            }
            text(box.x + 16 * s, box.y + 280 * s, T[m && (cfg.lang != runLang || cfg.mt32 != runMt || packNew) ? S_RESTART : S_HELP], 0xA090C0); } }
        } else if (!m && over) {
            float cy = area.y + area.h / 2; auto mid = [&](float y, const char* t, uint32_t c) { text(area.x + (area.w - width(t)) / 2, y, t, c); }; auto key = [&](int i, const char* k) { std::string v = T[i]; v.replace(v.find("%s"), 2, k); return v; };
            mid(cy - 50 * s, "HOBOKEN ENGINE", 0xC060FF); mid(cy - 20 * s, T[over == O_LOST ? S_LOST : S_BROKE], 0xFFFFFF); mid(cy - 6 * s, T[over == O_LOST ? S_LOST2 : S_BROKE2], 0xA0A0A0);
            mid(cy + 20 * s, key(S_AGAINKEY, pad ? "A" : "Enter").c_str(), 0xFFD23C); mid(cy + 36 * s, key(S_QUITKEY, pad ? "B" : "Esc").c_str(), 0x8CE6FF); mid(cy + 64 * s, T[S_HELP], 0x8070A0);
        } else if (!m) {
            float cy = area.y + area.h / 2; auto mid = [&](float y, const char* t, uint32_t c) { text(area.x + (area.w - width(t)) / 2, y, t, c); };
            mid(cy - 40 * s, "HOBOKEN ENGINE", 0xC060FF); mid(cy - 10 * s, T[S_PICK], 0xFFFFFF); mid(cy + 4 * s, T[S_PICK2], 0xA0A0A0); if (bad) mid(cy + 28 * s, T[S_BAD], 0xFF7070); mid(cy + 60 * s, T[S_HELP], 0x8070A0);
        }
        if (upd.state() == Updater::Available && !barUntil) { barUntil = now + 12000; if (updateNow) upd.install(); }
        if (updateNow && upd.state() == Updater::Ready) { upd.relaunch(); run = false; } if (updateNow && (upd.state() == Updater::Failed || now - born > 120000)) { exitCode = 1; run = false; }
        if (!menu && now < barUntil) { std::string v = T[S_UBAR]; size_t p = v.find("%s"); if (p != std::string::npos) v.replace(p, 2, upd.latest()); float w = width(v.c_str()) + 16 * s; SDL_FRect r{area.x + area.w - w - 8 * s, area.y + 8 * s, w, 20 * s}; SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 24, 14, 52, 230); SDL_RenderFillRect(ren, &r); SDL_SetRenderDrawColor(ren, 190, 90, 255, 255); SDL_RenderRect(ren, &r); text(r.x + 8 * s, r.y + 6 * s, v.c_str(), 0xFFD23C); }
        if (!menu && noteOn) { // a new achievement: top centre, on the picture of the game
            const Feats::Note& q = feats.notes.front(); std::string a, b, c; if (q.feat >= 0) { const Feat& f = kFeats[q.feat]; a = std::string(T[S_ACHNEW]) + "   +" + std::to_string(f.points); b = cfg.lang == 1 ? f.de : f.en; c = cfg.lang == 1 ? f.deHow : f.enHow; } else { b = T[S_ACHOLD]; b.replace(b.find("%s"), 2, std::to_string(q.count)); c = T[S_HELP]; }
            float w = std::max({width(a.c_str()), width(b.c_str()), width(c.c_str())}) + 24 * s, h = (a.empty() ? 34 : 48) * s; SDL_FRect r{std::floor(dst.x + (dst.w - w) / 2), std::max(dst.y, area.y) + 8 * s, w, h}; SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 24, 14, 52, 240); SDL_RenderFillRect(ren, &r); SDL_SetRenderDrawColor(ren, 255, 210, 60, 255); SDL_RenderRect(ren, &r);
            float y = r.y + 7 * s; for (auto& l : {std::pair<std::string&, uint32_t>{a, 0xFFD23C}, {b, 0xFFFFFF}, {c, 0xA0A0C0}}) if (!l.first.empty()) { text(std::floor(r.x + (w - width(l.first.c_str())) / 2), y, l.first.c_str(), l.second); y += 13 * s; } }
        if (hint) {
            std::string v = T[S_INTRO]; v.replace(v.find("%s"), 2, pad ? T[S_BTN + PadMap::kStart] : "Esc"); float w = width(v.c_str()) + 16 * s; skipBox = {dst.x + dst.w - w - 8 * s, std::max(dst.y, area.y) + (now < barUntil ? 34 : 8) * s, w, 20 * s};
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 24, 14, 52, 200); SDL_RenderFillRect(ren, &skipBox); SDL_SetRenderDrawColor(ren, 190, 90, 255, 255); SDL_RenderRect(ren, &skipBox); text(skipBox.x + 8 * s, skipBox.y + 6 * s, v.c_str(), 0xFFFFFF);
        }
        if (Machine::Cursor c; padMode) {
            if (m && !menu && m->hostCursor() && m->cursor(c)) { float k = dst.w / 320, ky = dst.h / m->frameH; for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int bit = 0x8000 >> x; bool ink = c.ink[y] & bit; if (!ink && (c.keep[y] & bit)) continue; uint8_t v = ink ? 255 : 0; SDL_SetRenderDrawColor(ren, v, v, v, 255); SDL_FRect f{dst.x + (gx - c.hx + x) * k, dst.y + (gy - c.hy + y) * ky, k + 0.5f, ky + 0.5f}; SDL_RenderFillRect(ren, &f); } }
        }
        pointer();
        if (!auto_.empty() && now - born > uint64_t(autoMs)) { if (SDL_Surface* q = SDL_RenderReadPixels(ren, nullptr)) { SDL_SaveBMP(q, auto_.c_str()); SDL_DestroySurface(q); } run = false; }
        SDL_RenderPresent(ren); if (dt < 7) SDL_Delay(5);
    }
    if (const char* q = SDL_getenv("HOBOKEN_LOAD_FILE"); q && played) std::ofstream(pth(q)) << spent / 1e4 / played << "\n"; // percent of real time that the emulation took, for tests/load.py
    logLine("end"); saveCfg(cfg); m.reset(); feats.close(); cloud.finish(6000); Cloud::State fin = cloud.state(); if (fin == Cloud::Syncing || fin == Cloud::Starting) { SDL_HideWindow(win); std::_Exit(0); } // never hang on a dead network
    if (pad) SDL_CloseGamepad(pad); return exitCode;
}
