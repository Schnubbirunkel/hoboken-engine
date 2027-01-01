#pragma once
#include <filesystem>
#include <string>
// hoboken.log in the settings folder: when the program started and ended, and what happened if it did not end properly.
// A start without an end before the next start means that something outside stopped the program.
void logOpen(const std::filesystem::path& file, const char* version);  // also takes note of crashes of the program itself
void logLine(const std::string& text);
void logGame(const std::string& state);                                // what the emulated game is doing, written only in case of a crash
