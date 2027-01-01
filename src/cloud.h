#pragma once
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
// Saved games in the player's own Google Drive (folder "Hoboken Engine", scope drive.file). All network work runs on one thread.
class Cloud {
public:
    enum State { Unavailable, SignedOut, Starting, WaitingForUser, Syncing, Idle, Failed };
    Cloud(std::filesystem::path pref, std::filesystem::path saves); ~Cloud();
    void signIn(); void signOut(); void cancel();
    void requestSync(); void deleted(const std::string& name);  // the player deleted a slot in the game
    void finish(int maxMs);                                      // last sync before the program ends
    State state() const { return state_; } std::string code(), url(); bool signedIn() const { return in_; }
private:
    struct Resp { int status = 0; std::string body; };
    std::filesystem::path pref_, saves_; std::string id_, secret_, refresh_, access_, base_, code_, url_; int64_t accessEnd_ = 0;
    std::atomic<State> state_{SignedOut}; std::atomic<bool> in_{false}, stop_{false}, cancel_{false}; bool wantSync_ = false, wantIn_ = false, wantOut_ = false, busy_ = false; std::vector<std::string> gone_;
    std::mutex mx_; std::condition_variable cv_; std::thread th_;
    void run(); void doSignIn(); void doSignOut(); bool sync(); bool token(); void saveToken();
    Resp http(const std::string& method, const std::string& url, const std::vector<std::string>& headers, const std::string& data, const std::filesystem::path& upload = {}, const std::filesystem::path& download = {});
};
std::string md5hex(const std::string& data);
