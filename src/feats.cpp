#include "feats.h"
#include "log.h"
#include <fstream>
#include <rl_achievements.h>
const Feat kFeats[kFeatCount] = {
    {1, "first_mission", 5, "Fourth-Rate but Willing", "Complete your first mission", "Viertklassig, aber willig", "Erste Mission geschafft"},
    {2, "limburger_bomb", 10, "All Stink, No Bang", "Defuse the Limburger Bomb", "Stinkt gewaltig, knallt aber nicht", "Limburger-Bombe entschärft"},
    {3, "longjohns", 10, "Long Johns for Everyone", "Bring Mineola its lead-lined longjohns", "Warme Unterhosen für alle", "Mineola mit Blei-Unterwäsche versorgt"},
    {4, "league_level_2", 10, "Off the Bottom Rung", "Lead the League to Level 2", "Raus aus dem Tabellenkeller", "Liga auf Stufe 2 gebracht"},
    {5, "league_level_4", 10, "A League of Some Standing", "Lead the League to Level 4", "Liga mit Niveau", "Liga auf Stufe 4 gebracht"},
    {6, "last_mission", 25, "One for the Road", "Only the very last mission is left", "Einer geht noch", "Nur noch die letzte Mission übrig"},
    {7, "the_end", 50, "Well-Deserved Retirement", "Finish the game", "Wohlverdienter Ruhestand", "Spiel durchgespielt"},
    {8, "first_win", 5, "They Only Wanted to Play", "Win your first fight", "Die wollten doch nur spielen", "Ersten Kampf gewonnen"},
    {9, "foes_250", 10, "Pest Control", "Defeat 250 opponents", "Kammerjäger", "250 Gegner besiegt"},
    {10, "wins_100", 25, "The Full Hundred", "Win 100 fights", "Das volle Hundert", "100 Kämpfe gewonnen"},
    {11, "sector_cleared", 10, "Swept Clean", "Rid a sector of every nasty element", "Besenrein", "Einen Sektor von allem Gesindel befreit"},
    {12, "all_cleared", 50, "Spring Cleaning", "Rid all 24 sectors of every nasty element", "Großputz", "Alle 24 Sektoren von Gesindel befreit"},
    {13, "sector_explored", 10, "Local Knowledge", "Visit every location in a sector", "Ortskundig", "Einen Sektor komplett erkundet"},
    {14, "all_explored", 50, "Who Needs a Map?", "Visit every location in all 24 sectors", "Navi? Brauch ich nicht", "Alle 24 Sektoren komplett erkundet"},
    {15, "all_heroes", 25, "Lunch Room Overflow", "Have all 14 superheroes in the League", "Kantine überfüllt", "Alle 14 Helden in der Liga"},
    {16, "irradiated", 5, "Glowing Personality", "Get a superhero irradiated", "Strahlemann", "Ein Held wurde verstrahlt"},
    {17, "pizza_box", 5, "X-Ray Pepperoni", "Let Mlle Pepperoni look into a pizza box", "Durchblick mit Käse", "Mlle Pepperoni prüft eine Pizzaschachtel"},
    {18, "talk_to_self", 5, "My Own Best Listener", "Talk to yourself", "Ich, mein bester Zuhörer", "Ein Selbstgespräch geführt"},
    {19, "defeated", 5, "Evil-Doers Rejoice", "Lose a fight for the first time", "Die Schurken lassen die Korken knallen", "Zum ersten Mal verloren"},
    {20, "million", 50, "Experience Millionaire", "Get a superhero to 1 million experience", "Erfahrungsmillionär", "Ein Held hat 1 Million Erfahrungspunkte"}};
namespace {
struct Told { int group, index, id; };                  // texts of HOBOSTR.DAT that only appear when it happens
const Told kTold[] = {{15, 24, 2}, {15, 149, 3}, {9, 289, 7}, {24, 3, 16}, {2, 40, 17}, {21, 3, 18}, {2, 104, 19}, {2, 56, 20}};
struct Count { int id; int Machine::Progress::*value; int of; };
const Count kCount[] = {{1, &Machine::Progress::missions, 1}, {2, &Machine::Progress::bomb, 1}, {3, &Machine::Progress::longjohns, 1}, {4, &Machine::Progress::level, 2}, {5, &Machine::Progress::level, 4}, {6, &Machine::Progress::level, 7}, {7, &Machine::Progress::level, 8}, {8, &Machine::Progress::wins, 1}, {9, &Machine::Progress::foes, 250}, {10, &Machine::Progress::wins, 100},
    {11, &Machine::Progress::cleared, 1}, {12, &Machine::Progress::cleared, 24}, {13, &Machine::Progress::explored, 1}, {14, &Machine::Progress::explored, 24}, {15, &Machine::Progress::heroes, 14}, {16, &Machine::Progress::glowing, 1}, {20, &Machine::Progress::xp, 1000000}};
}
void Feats::open(const fs::path& file) {
    file_ = file; std::ifstream f(file); std::string l;
    while (std::getline(f, l)) { size_t e = l.find('='); if (e == std::string::npos) continue; int id = atoi(l.c_str()); int64_t t = atoll(l.c_str() + e + 1); if (id >= 1 && id <= kFeatCount && t > 0) when_[size_t(id - 1)] = t; }
    rl_ach_set_info("hoboken-engine", HOBOKEN_VERSION); rl_ach_init("", nullptr, nullptr);
    for (int i = 0; i < kFeatCount; i++) if (has(i)) rl_ach_event_earlier(kFeats[i].event);
}
void Feats::save() const { // first beside the old file, so that it is never lost half-written
    fs::path t = file_; t += ".part"; { std::ofstream f(t); for (int i = 0; i < kFeatCount; i++) if (has(i)) f << kFeats[i].id << '=' << when_[size_t(i)] << '\n'; f.flush(); if (!f) return; } std::error_code ec; fs::rename(t, file_, ec);
}
void Feats::attach(Machine& m) {
    told_.clear(); was_ = maybe_ = {}; last_ = {}; loads_ = 0; fresh_ = false; next_ = 0;
    m.onText = [this](int g, int i) { for (auto& t : kTold) if (t.group == g && t.index == i) told_.push_back(t.id - 1); };
}
void Feats::reach(int i, bool live) {
    if (live) rl_ach_event(kFeats[i].event); else rl_ach_event_earlier(kFeats[i].event); // RecompLauncher keeps its own list and sorts out repetitions
    if (has(i)) return; when_[size_t(i)] = int64_t(time(nullptr)); logLine(std::string("achievement ") + kFeats[i].event + (live ? "" : " (saved game)"));
    if (live) { if (!rl_ach_quiet_toasts()) notes.push_back({i, 1}); } else if (!rl_ach_quiet_toasts()) { if (notes.empty() || notes.back().feat >= 0) notes.push_back({-1, 0}); notes.back().count++; }
}
void Feats::tick(Machine* m, uint64_t ms) {
    rl_ach_frame(); if (!m) return; int had = count();
    for (int i : told_) reach(i, true); told_.clear();
    if (ms >= next_) { next_ = ms + 500; Machine::Progress p = m->progress();
        if (p.loads != loads_) { loads_ = p.loads; fresh_ = true; maybe_ = {}; rl_ach_save_loaded(); } // what a saved game brings along was not achieved just now
        else if (p.valid) { std::array<bool, kFeatCount> is{}; for (auto& c : kCount) is[size_t(c.id - 1)] = p.*c.value >= c.of;
            for (size_t i = 0; i < is.size(); i++) { bool sure = is[i] && maybe_[i]; if (sure && !was_[i]) reach(int(i), !fresh_); was_[i] = sure; } // seen twice: never a number that is just being written
            if (is == maybe_) fresh_ = false; maybe_ = is; last_ = p; } }
    if (count() != had) save();
}
bool Feats::goal(int i, int& now, int& of) const { for (auto& c : kCount) if (c.id == kFeats[i].id && c.of > 8 && last_.valid) { now = std::min(last_.*c.value, c.of); of = c.of; return true; } return false; }
void Feats::close() { rl_ach_shutdown(); }
