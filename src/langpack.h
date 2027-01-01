#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>
// A language pack is a UTF-8 file: first line "HOBOKEN-LANG 1", then KIND<tab>KEY<tab>TEXT with
//   T  group:index   a text of HOBOSTR.DAT
//   S  original      an interface word of the program
//   O  original      an object name, with gender for the grammar in german.h
//   C  verb|prep     the command line, {1} {2} = objects (accusative), {1d} {2d} = dative
//   V  original      a verb form used after a subject: "du-form|er-form|sie-form"
//   D  number        (optional) 128 frequent letter groups that make the texts compress well
// Escapes: \n \t \v \p \\ ; %s %d ... placeholders keep their order.
struct LangPack { struct Text { int group, index; std::string text; }; bool ok = false; std::vector<Text> texts; std::vector<std::string> words; std::map<std::string, std::string> strings, objects, verbs, commands; };
LangPack loadLangPack(const std::filesystem::path& file);
// A sealed pack is the same file, encrypted with a key that is computed from the player's own
// HOBOSTR.DAT (tools/seal.py). Without the game it can neither be read nor loaded.
LangPack openSealedPack(const unsigned char* data, size_t size, const std::filesystem::path& game);
// Builds localized copies of HOBOSTR.DAT and the fonts from the player's own files. Returns the
// folder to search first, or an empty path without a usable pack.
std::filesystem::path buildLangPack(const std::filesystem::path& game, const std::filesystem::path& cache, const LangPack& pack);
std::string langEncode(std::string utf8);   // umlauts -> the characters that carry them in the patched fonts
