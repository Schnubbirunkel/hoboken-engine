#include "net.h"
#include <SDL3/SDL.h>
#include <cstdlib>
static std::string quote(const std::string& s) { std::string o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c == '\n' || c == '\r') continue; o += c; } return o + "\""; }
static std::string u8(const std::filesystem::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
// Options go through stdin so that tokens never show up in the process list.
NetReply netFetch(const NetRequest& r) {
    const char* proto = r.url.rfind("http://127.0.0.1:", 0) == 0 ? "=http" : "=https"; // plain http only for the automated tests
    std::string c = std::string("silent\nconnect-timeout = 10\nuser-agent = \"hoboken-engine\"\nproto = ") + quote(proto) + "\nproto-redir = " + quote(proto) + "\nmax-time = " + std::to_string(r.maxSeconds) + "\nmax-filesize = " + std::to_string(r.maxBytes) + "\nrequest = " + quote(r.method) + "\nurl = " + quote(r.url) + "\nwrite-out = \"\\n%{http_code}\"\n";
    if (r.redirects) c += "location\n";
    for (auto& h : r.headers) c += "header = " + quote(h) + "\n";
    if (!r.upload.empty()) c += "data-binary = " + quote("@" + u8(r.upload)) + "\n"; else if (!r.data.empty()) c += "data-raw = " + quote(r.data) + "\n"; else if (r.method == "POST") c += "data-raw = \"\"\n";
    if (!r.download.empty()) c += "output = " + quote(u8(r.download)) + "\n";
    const char* a[] = {"curl", "-q", "-K", "-", nullptr}; SDL_PropertiesID w = SDL_CreateProperties(); SDL_SetPointerProperty(w, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<char**>(a));
    // A window program on Windows has no standard error to pass on, and curl must not open a console window.
    SDL_SetNumberProperty(w, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_APP); SDL_SetNumberProperty(w, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP); SDL_SetNumberProperty(w, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
#ifdef _WIN32
    SDL_SetBooleanProperty(w, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
#endif
    SDL_Process* p = SDL_CreateProcessWithProperties(w); SDL_DestroyProperties(w); if (!p) return {};
    if (SDL_IOStream* in = SDL_GetProcessInput(p)) { size_t o = 0; while (o < c.size()) { size_t n = SDL_WriteIO(in, c.data() + o, c.size() - o); if (!n && SDL_GetIOStatus(in) != SDL_IO_STATUS_NOT_READY) break; o += n; if (!n) SDL_Delay(1); } SDL_CloseIO(in); }
    size_t n = 0; int ec = -1; void* q = SDL_ReadProcess(p, &n, &ec); std::string s(q ? static_cast<char*>(q) : "", q ? n : 0); SDL_free(q); SDL_DestroyProcess(p);
    size_t nl = s.rfind('\n'); if (nl == std::string::npos || ec) return {}; return {atoi(s.c_str() + nl + 1), s.substr(0, nl)};
}
