#include "log.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <mutex>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#if defined(__APPLE__) || defined(__GLIBC__)
#include <execinfo.h>
#define HAS_TRACE
#endif
#else
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif
namespace fs = std::filesystem;
static int gFile = -1; static char gGame[512]; static std::mutex gLock;
static void put(const char* s) { if (gFile < 0) return; size_t n = strlen(s); // nothing but plain system calls: also used while crashing
#ifdef _WIN32
    (void)_write(gFile, s, unsigned(n));
#else
    while (n) { ssize_t k = write(gFile, s, n); if (k <= 0) break; s += k; n -= size_t(k); }
#endif
}
static void crashed(int sig) {
    std::signal(sig, SIG_DFL); char b[3] = {char('0' + sig / 10 % 10), char('0' + sig % 10), 0}; put("CRASH signal "); put(b); put("\n  game: "); put(gGame); put("\n");
#ifdef HAS_TRACE
    void* a[40]; backtrace_symbols_fd(a, backtrace(a, 40), gFile);
#endif
    std::raise(sig);
}
static void unhandled() {
    put("CRASH unhandled error: "); if (auto e = std::current_exception()) { try { std::rethrow_exception(e); } catch (const std::exception& x) { put(x.what()); } catch (...) { put("unknown"); } } put("\n"); std::abort();
}
void logOpen(const fs::path& p, const char* version) {
    std::error_code ec; auto n = fs::file_size(p, ec); if (!ec && n > 200000) { fs::path old = p; old += ".old"; fs::rename(p, old, ec); }
#ifdef _WIN32
    gFile = _wopen(p.c_str(), _O_WRONLY | _O_CREAT | _O_APPEND | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
#else
    gFile = open(p.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
#endif
#ifdef HAS_TRACE
    void* a[2]; backtrace(a, 2); // loads what it needs now, not in the middle of a crash
#endif
    for (int s : {SIGSEGV, SIGABRT, SIGFPE, SIGILL}) std::signal(s, crashed);
#ifdef SIGBUS
    std::signal(SIGBUS, crashed);
#endif
    std::set_terminate(unhandled); logLine(std::string("start, version ") + version);
}
void logLine(const std::string& s) { std::lock_guard<std::mutex> l(gLock); char t[32]; time_t n = time(nullptr); tm* q = localtime(&n); if (!q || !strftime(t, sizeof t, "%Y-%m-%d %H:%M:%S ", q)) t[0] = 0; put((t + s + "\n").c_str()); }
void logGame(const std::string& s) { size_t n = s.size() < sizeof gGame - 1 ? s.size() : sizeof gGame - 1; memcpy(gGame, s.data(), n); gGame[n] = 0; }
