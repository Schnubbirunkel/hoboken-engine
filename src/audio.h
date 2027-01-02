#pragma once
#include "mpu.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
// OPL2 music (ymfm) and Sound Blaster 2.0 DSP with DMA channel 1.
class Audio {
public:
    static constexpr int kRate = 44100;
    Audio(); ~Audio();
    void oplWrite(int port, uint8_t v); uint8_t oplStatus(uint64_t us);
    void dspReset(uint8_t v); uint8_t dspRead(); void dspWrite(uint8_t v); bool dspHas() const { return !out_.empty(); }
    void dmaWrite(int port, uint8_t v); uint8_t dmaRead(int port);
    bool tick(const uint8_t* mem);                       // advance 1 ms, true = raise DSP IRQ
    std::vector<float> mix;                              // interleaved stereo, consumed by the front end
    bool mt32Open(const std::string& romDir);            // needs the user's own MT-32 or CM-32L ROM files
    bool mt32() const; std::string mt32Name;
    Mpu mpu; bool midiSent = false;                      // in the last millisecond
    void loaded(uint32_t at, uint32_t n, bool fx, float gain); // what the sound file put into memory there: speech or an effect, and how far to turn it down
    std::vector<uint8_t>* midiLog = nullptr;
    float musicVol = 1.0f, voiceVol = 1.0f, fxVol = 1.0f; bool keep = true; uint64_t dspBytes = 0; uint32_t oplKeyOns = 0;
private:
    struct Opl; std::unique_ptr<Opl> opl_; uint64_t us_ = 0, t1_ = 0, t2_ = 0; uint32_t quiet_ = 0; uint8_t reg_ = 0, tr_[5] = {}, st_ = 0;
    std::vector<uint8_t> out_; uint8_t cmd_ = 0, arg_[2] = {}; int need_ = 0, got_ = 0; uint8_t rst_ = 0, test_ = 0; bool irqReq_ = false;
    int rate_ = 11025; uint32_t block_ = 0, left_ = 0; bool on_ = false, autoI_ = false, paused_ = false, spk_ = true; float cur_ = 0, lp_ = 0; double dpos_ = 0, opos_ = 0, frac_ = 0; float o0_ = 0, o1_ = 0;
    uint16_t dAddr_ = 0, dCnt_ = 0, bAddr_ = 0, bCnt_ = 0; uint8_t dPage_ = 0, dMode_ = 0; bool ff_ = false, dMask_ = true;
    struct Mt; std::unique_ptr<Mt> mt_; std::vector<float> mtBuf_;
    struct Block { uint32_t at = 0, n = 0; bool fx = false; float gain = 1; } blocks_[8]; int nextBlock_ = 0;
    float level(uint32_t a) const { for (auto& b : blocks_) if (a - b.at < b.n) return b.gain * (b.fx ? fxVol : voiceVol); return voiceVol; }
    void exec();
};
