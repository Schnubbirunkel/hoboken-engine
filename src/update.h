#pragma once
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
// Looks for a newer release on GitHub at start and every six hours. Installing needs the player's click.
class Updater {
public:
    enum State { Off, Checking, Current, Available, Loading, Ready, Failed };
    Updater(std::filesystem::path pref, std::string version, bool enabled); ~Updater();
    void check(); void install();                        // install: download, verify, replace; then Ready
    bool relaunch();                                     // start the new version, the caller then quits
    State state() const { return state_; } std::string latest(); bool canInstall() const { return !target_.empty(); }
    static bool newer(const std::string& a, const std::string& b);
private:
    std::filesystem::path pref_, target_; std::string version_, latest_, asset_, digest_, api_; std::atomic<State> state_{Off}; std::atomic<bool> stop_{false}, wantCheck_{false}, wantInstall_{false}; std::mutex mx_; std::thread th_; bool tar_ = false; // tar_: runs from the unpacked .tar.gz
    void run(); void doCheck(); bool doInstall();
};
std::string sha256File(const std::filesystem::path& p);
