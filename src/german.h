#pragma once
#include <cstring>
#include <string>
// Grammar for the object names of a German language pack. A name is "m Schrank", "f rostig~ Kette",
// "n ...", "p ..." (plural) or "- Name" / "w Name" (no article, he / she); "~" takes the adjective ending.
namespace german {
enum Mode { Verb = 0, Bare, The, A, Subject, Possessive, Object, Reflexive };
enum Case { Acc, Nom, Dat };
inline std::string name(const std::string& entry, int mode, int cs) {
    if (entry.size() < 3 || entry[1] != ' ') return entry;
    char g = entry[0]; std::string n = entry.substr(2), art, end; int i = g == 'm' ? 0 : g == 'f' ? 1 : g == 'n' ? 2 : 3;
    static const char* const the[3][4] = {{"den", "die", "das", "die"}, {"der", "die", "das", "die"}, {"dem", "der", "dem", "den"}}; static const char* const an[3][4] = {{"einen", "eine", "ein", ""}, {"ein", "eine", "ein", ""}, {"einem", "einer", "einem", ""}};
    static const char* const bare[3][4] = {{"en", "e", "es", "e"}, {"er", "e", "es", "e"}, {"em", "er", "em", "en"}}; static const char* const eThe[3][4] = {{"en", "e", "e", "en"}, {"e", "e", "e", "en"}, {"en", "en", "en", "en"}}; static const char* const eA[3][4] = {{"en", "e", "es", "e"}, {"er", "e", "es", "e"}, {"en", "en", "en", "en"}};
    if (g == '-' || g == 'w') art = ""; else if (mode == The) art = the[cs][i]; else if (mode == A) art = an[cs][i];
    end = art.empty() ? bare[mode == Bare ? int(Nom) : cs][i] : mode == The ? eThe[cs][i] : eA[cs][i];
    for (size_t p; (p = n.find('~')) != std::string::npos;) n.replace(p, 1, end);
    if (cs == Dat && g == 'p' && mode != Bare && !n.empty() && !strchr("nsa", n.back())) n += 'n';
    return art.empty() ? n : art + " " + n;
}
inline std::string pronoun(char g, int mode, bool you) {
    int i = you ? 4 : g == 'm' ? 0 : g == 'f' || g == 'w' ? 1 : g == 'p' ? 3 : g == '-' ? 0 : 2;
    static const char* const t[4][5] = {{"er", "sie", "es", "sie", "du"}, {"sein", "ihr", "sein", "ihr", "dein"}, {"ihn", "sie", "es", "sie", "dich"}, {"sich", "sich", "sich", "sich", "dich"}}; return t[mode - Subject][i];
}
inline std::string number(int n) { static const char* const t[] = {"null", "eins", "zwei", "drei", "vier", "fünf", "sechs", "sieben", "acht", "neun", "zehn", "elf", "zwölf"}; return n >= 0 && n < 13 ? t[n] : std::to_string(n); }
}
