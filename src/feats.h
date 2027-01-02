#pragma once
#include "machine.h"
#include <array>
// Achievements. The game is only watched, never changed: numbers that it keeps anyway (Machine::progress) and texts that it is about to show.
struct Feat { int id; const char* event; int points; const char *en, *enHow, *de, *deHow; }; // number and event name are also in assets/recomplauncher.json and never change
extern const Feat kFeats[]; constexpr int kFeatCount = 20;
class Feats {
public:
    struct Note { int feat; int count; };               // feat = index in kFeats, or -1: count achievements came with a saved game
    void open(const fs::path& file);                    // what has been achieved so far; also connects to RecompLauncher when that started us
    void attach(Machine& m);                            // call for every new Machine before it runs
    void tick(Machine* m, uint64_t ms);
    bool has(int i) const { return when_[size_t(i)] != 0; } int count() const { int n = 0; for (auto t : when_) n += t != 0; return n; }
    bool goal(int i, int& now, int& of) const;          // how far a counted one is, false = nothing to count
    std::deque<Note> notes;                             // to be shown
    void close();
private:
    void reach(int i, bool live); void save() const;
    fs::path file_; std::array<int64_t, kFeatCount> when_{}; std::array<bool, kFeatCount> was_{}, maybe_{}; Machine::Progress last_; uint64_t next_ = 0; uint32_t loads_ = 0; bool fresh_ = false; std::vector<int> told_;
};
