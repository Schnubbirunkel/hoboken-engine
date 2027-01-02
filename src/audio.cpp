#include "audio.h"
#include "ymfm_opl.h"
#define MT32EMU_API_TYPE 1
#include <mt32emu.h>
#include <algorithm>
#include <filesystem>
struct Audio::Opl : ymfm::ymfm_interface { ymfm::ym3812 chip{*this}; Opl() { chip.reset(); } };
struct Audio::Mt { mt32emu_context c = nullptr; ~Mt() { if (c) { if (mt32emu_is_open(c)) mt32emu_close_synth(c); mt32emu_free_context(c); } } };
bool Audio::mt32() const { return mt_ != nullptr; }
bool Audio::mt32Open(const std::string& dir) {
    namespace fs = std::filesystem; std::error_code ec; std::vector<std::string> files; if (dir.empty()) return false;
    for (auto& e : fs::directory_iterator(fs::u8path(dir), ec)) if (e.is_regular_file(ec) && e.file_size(ec) >= 32768 && e.file_size(ec) <= 1048576) files.push_back(e.path().string()); std::sort(files.begin(), files.end());
    if (files.empty() || files.size() > 200) return false;
    // The first machine (MT-32 before CM-32L) with a complete ROM set wins, partial dumps are merged.
    for (const char* id : {"mt32_1_07", "mt32_1_06", "mt32_1_05", "mt32_1_04", "mt32_bluer", "mt32_2_07", "mt32_2_06", "mt32_2_04", "mt32_2_03", "cm32l_1_02", "cm32l_1_00", "cm32ln_1_00"}) {
        auto m = std::make_unique<Mt>(); mt32emu_report_handler_i h = {nullptr}; m->c = mt32emu_create_context(h, nullptr); if (!m->c) return false; for (auto& f : files) mt32emu_add_machine_rom_file(m->c, id, f.c_str());
        mt32emu_set_stereo_output_samplerate(m->c, kRate); if (mt32emu_open_synth(m->c) != MT32EMU_RC_OK) continue;
        mt32emu_rom_info ri; mt32emu_get_rom_info(m->c, &ri); mt32Name = ri.control_rom_description ? ri.control_rom_description : id; mt_ = std::move(m); return true; }
    return false;
}
Audio::Audio() : opl_(new Opl) {} Audio::~Audio() = default;
void Audio::oplWrite(int p, uint8_t v) {
    if (!(p & 1)) { reg_ = v; return; }
    if (reg_ >= 2 && reg_ <= 4) {
        if (reg_ == 4) { if (v & 0x80) { st_ = 0; return; } if ((v & 1) && !(tr_[4] & 1)) t1_ = us_; if ((v & 2) && !(tr_[4] & 2)) t2_ = us_; }
        tr_[reg_] = v; return;
    }
    if ((reg_ & 0xF0) == 0xB0 && (v & 0x20)) oplKeyOns++;
    quiet_ = 0; opl_->chip.write_address(reg_); opl_->chip.write_data(v);
}
uint8_t Audio::oplStatus(uint64_t us) {
    us_ = us;
    if ((tr_[4] & 1) && us - t1_ >= (256u - tr_[2]) * 80) { t1_ = us; if (!(tr_[4] & 0x40)) st_ |= 0xC0; }
    if ((tr_[4] & 2) && us - t2_ >= (256u - tr_[3]) * 320) { t2_ = us; if (!(tr_[4] & 0x20)) st_ |= 0xA0; }
    return st_ | 0x06;
}
void Audio::dspReset(uint8_t v) { if (rst_ && !v) { out_.assign(1, 0xAA); need_ = 0; on_ = paused_ = irqReq_ = false; cur_ = 0; } rst_ = v; }
uint8_t Audio::dspRead() { if (out_.empty()) return 0xff; uint8_t v = out_[0]; out_.erase(out_.begin()); return v; }
void Audio::dspWrite(uint8_t v) {
    if (need_) { arg_[got_++] = v; if (got_ == need_) { need_ = 0; exec(); } return; }
    cmd_ = v; got_ = 0;
    switch (v) { case 0x10: case 0x40: case 0xE0: case 0xE4: need_ = 1; break; case 0x14: case 0x48: case 0x80: need_ = 2; break; default: exec(); }
}
void Audio::exec() {
    uint32_t n = (arg_[0] | arg_[1] << 8) + 1u;
    switch (cmd_) {
    case 0x10: cur_ = (arg_[0] - 128) / 128.f * voiceVol; break; case 0x14: left_ = n; on_ = true; autoI_ = paused_ = false; break; case 0x48: block_ = n; break;
    case 0x1C: case 0x90: left_ = block_; on_ = autoI_ = true; paused_ = false; break; case 0x91: left_ = block_; on_ = true; autoI_ = paused_ = false; break;
    case 0x40: rate_ = 1000000 / (256 - arg_[0]); break; case 0x80: break; case 0xD0: paused_ = true; break; case 0xD4: paused_ = false; break; case 0xDA: autoI_ = false; break;
    case 0xD1: spk_ = true; break; case 0xD3: spk_ = false; break; case 0xD8: out_.push_back(spk_ ? 255 : 0); break;
    case 0xE0: out_.push_back(~arg_[0]); break; case 0xE1: out_.push_back(2); out_.push_back(1); break; case 0xE4: test_ = arg_[0]; break; case 0xE8: out_.push_back(test_); break; case 0xF2: irqReq_ = true; break;
    }
}
void Audio::dmaWrite(int p, uint8_t v) {
    switch (p) {
    case 2: if (ff_) bAddr_ = (bAddr_ & 0xff) | v << 8; else bAddr_ = (bAddr_ & 0xff00) | v; dAddr_ = bAddr_; ff_ = !ff_; break;
    case 3: if (ff_) bCnt_ = (bCnt_ & 0xff) | v << 8; else bCnt_ = (bCnt_ & 0xff00) | v; dCnt_ = bCnt_; ff_ = !ff_; break;
    case 0x0A: if ((v & 3) == 1) dMask_ = v & 4; break; case 0x0B: if ((v & 3) == 1) dMode_ = v; break; case 0x0C: ff_ = false; break; case 0x83: dPage_ = v; break;
    }
}
void Audio::loaded(uint32_t at, uint32_t n, bool fx, float gain) {
    for (auto& b : blocks_) if (b.at < at + n && at < b.at + b.n) b.n = 0;
    blocks_[nextBlock_] = {at, n, fx, gain}; nextBlock_ = (nextBlock_ + 1) % 8;
}
uint8_t Audio::dmaRead(int p) { uint16_t v = p == 2 ? dAddr_ : dCnt_; ff_ = !ff_; return ff_ ? v : v >> 8; }
bool Audio::tick(const uint8_t* mem) {
    bool irq = irqReq_; irqReq_ = false; frac_ += kRate / 1000.0; int n = int(frac_); frac_ -= n;
    mpu.advance(1000); auto& md = mpu.midi; midiSent = !md.empty(); if (midiLog) midiLog->insert(midiLog->end(), md.begin(), md.end());
    if (mt_) { if (!md.empty()) mt32emu_parse_stream(mt_->c, md.data(), uint32_t(md.size())); mtBuf_.assign(size_t(n) * 2, 0.f); if (!md.empty() || mt32emu_is_active(mt_->c)) mt32emu_render_float(mt_->c, mtBuf_.data(), uint32_t(n)); } md.clear();
    for (int i = 0; i < n; i++) {
        opos_ += opl_->chip.sample_rate(3579545) / double(kRate);
        while (opos_ >= 1) { ymfm::ym3812::output_data o; if (quiet_ < 100000) { opl_->chip.generate(&o); quiet_ = o.data[0] ? 0 : quiet_ + 1; } else o.data[0] = 0; // silent for two seconds and nobody touches it
            o0_ = o1_; o1_ = o.data[0] / 32768.f; opos_ -= 1; }
        if (on_ && !paused_ && !dMask_) {
            dpos_ += double(rate_) / kRate;
            while (dpos_ >= 1 && on_) {
                dpos_ -= 1; uint32_t a = (dPage_ << 16 | dAddr_) & 0xFFFFF; cur_ = (mem[a] - 128) / 128.f * level(a); dspBytes++; dAddr_++;
                if (dCnt_-- == 0) { if (dMode_ & 0x10) { dAddr_ = bAddr_; dCnt_ = bCnt_; } else dMask_ = true; }
                if (--left_ == 0) { irq = true; if (autoI_) left_ = block_; else on_ = false; }
            }
        } else if (!on_) cur_ *= 0.995f;
        lp_ += (cur_ - lp_) * 0.6f;
        if (keep) { float o = (o0_ + (o1_ - o0_) * float(opos_)) * 0.8f * musicVol + lp_ * 0.7f, l = mt_ ? mtBuf_[size_t(i) * 2] * 1.4f * musicVol : 0, r = mt_ ? mtBuf_[size_t(i) * 2 + 1] * 1.4f * musicVol : 0; mix.push_back(std::clamp(o + l, -1.f, 1.f)); mix.push_back(std::clamp(o + r, -1.f, 1.f)); }
    }
    return irq;
}
