#pragma once
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
// Roland MPU-401 including the "intelligent" mode, in which the interface itself times up to 8 tracks
// and asks the host for the next event.
class Mpu {
public:
    std::vector<uint8_t> midi;                           // bytes going to the synthesizer
    bool irq = false;                                    // data waiting for the host
    void write(int port, uint8_t v); uint8_t read(); uint8_t status() const { return in_.empty() ? 0x80 : 0x00; }
    void advance(double us);
    std::vector<uint8_t> unknown;
    int repeats = 0;                                     // requests that the host never answered and that were made again
    bool playing() const { return play_; } std::string state() const;
    // Three pieces of the game (the marketplaces among them) have more tracks than the interface can time, so the game never started them.
    // Drops empty tracks and joins the tempo track with the first one; returns false and leaves the file alone if that is not enough.
    static bool fitTracks(std::vector<uint8_t>& midi, std::size_t size);
private:
    struct Track { bool on = false, wait = false, full = false, end = false; int count = 0; uint8_t run = 0; std::vector<uint8_t> ev; } t_[9]; // [8] = conductor
    std::deque<uint8_t> in_; std::deque<int> ask_; int cur_ = -1; std::vector<uint8_t> buf_; bool uart_ = false, play_ = false, cond_ = false, toHost_ = false; int cmd_ = -1, wsd_ = 0; uint8_t mask_ = 0, run_ = 0, tempo_ = 100, rel_ = 0x40; int base_ = 120, hostRate_ = 60; double acc_ = 0; int hostAcc_ = 0; double open_ = 0; int played_[8] = {};
    void push(uint8_t v) { in_.push_back(v); irq = true; } void command(uint8_t c); void argument(uint8_t c, uint8_t v); void reset(); void withdraw(); void next(); void request(int t); void trackByte(uint8_t v); void tick(); void fire(int t); void notesOff();
    static int len(uint8_t st) { return (st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 ? 1 : 2; }
};
