#pragma once
#include <filesystem>
#include <string>
#include <vector>
// HTTPS through the system's curl (part of macOS, Windows 10+ and practically every Linux).
struct NetReply { int status = 0; std::string body; };
struct NetRequest { std::string method = "GET", url; std::vector<std::string> headers; std::string data; std::filesystem::path upload, download; int maxSeconds = 25; long long maxBytes = 4000000; bool redirects = false; };
NetReply netFetch(const NetRequest& r);
