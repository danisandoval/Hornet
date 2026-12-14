#include "app/host_audio.h"

#include <windows.h>
#include <wrl/client.h>
#include <xaudio2.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace spe::app {

namespace {

constexpr std::uint32_t kAhead = snd::Driver::kCddaAhead;  // CD-DA sectors queued ahead of the drive
constexpr std::uint32_t kResync = 5;    // drive further than this from the queue: it seeked

class XAudio2Audio final : public HostAudio {
public:
    explicit XAudio2Audio(cd::ChdDisc& disc) : disc_(disc) {}

    ~XAudio2Audio() override {
        if (driver_voice_) driver_voice_->DestroyVoice();
        if (master_) master_->DestroyVoice();
        xaudio_.Reset();
        if (com_) CoUninitialize();
    }

    bool init(std::string& error) {
        com_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        HRESULT hr = XAudio2Create(&xaudio_, 0, XAUDIO2_DEFAULT_PROCESSOR);
        if (FAILED(hr)) return error = "XAudio2Create failed", false;
        hr = xaudio_->CreateMasteringVoice(&master_);
        if (FAILED(hr)) return error = "no audio output device", false;
        WAVEFORMATEX wf{};
        wf.wFormatTag = WAVE_FORMAT_PCM;
        wf.nChannels = 2;
        wf.nSamplesPerSec = 44100;
        wf.wBitsPerSample = 16;
        wf.nBlockAlign = 4;
        wf.nAvgBytesPerSec = 44100 * 4;
        hr = xaudio_->CreateSourceVoice(&driver_voice_, &wf);
        if (FAILED(hr)) return error = "CreateSourceVoice failed", false;
        driver_voice_->Start(0);
        return true;
    }

    void field(sat::Machine& m) override {
        driver_output(m.sound);
        cd_field(m.cd, m.sound);
    }

    void hold(bool on) override {
        if (!driver_voice_) return;
        if (on) driver_voice_->Stop(0);
        else driver_voice_->Start(0);
    }

    void set_rate(double ratio) override {
        if (driver_voice_) driver_voice_->SetFrequencyRatio(float(ratio));
    }

    Stats stats() const override { return stats_; }

private:
    // The driver's samples rendered since the last field, as one buffer; dropped while XAudio2 is behind.
    void driver_output(snd::Driver& d) {
        auto& buf = driver_ring_[driver_next_];
        const std::size_t n = d.take(buf.data(), buf.size() / 2);
        if (n == 0) return;
        XAUDIO2_VOICE_STATE vs{};
        driver_voice_->GetState(&vs, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        stats_.driver_queued = vs.BuffersQueued;
        if (vs.BuffersQueued >= kDriverRing - 1) {
            ++stats_.driver_dropped;
            return;
        }
        if (vs.BuffersQueued == 0 && submitted_) ++stats_.driver_empty;
        XAUDIO2_BUFFER xb{};
        xb.AudioBytes = UINT32(n * 4);
        xb.pAudioData = reinterpret_cast<const BYTE*>(buf.data());
        driver_voice_->SubmitSourceBuffer(&xb);
        driver_next_ = (driver_next_ + 1) % kDriverRing;
        submitted_ = true;
        stats_.driver_queued = vs.BuffersQueued + 1;
    }

    // The CD-DA the drive plays next, queued into the sound chip's CD-DA inputs (snd::Driver::cdda_push): the chip
    // mixes it at the driver's EFSDL/EFPAN of slots 16/17 and its DSP reads it as EXTS0/1 (D0003). The machine
    // renders a field's sound before this runs, so the sectors from the drive's position up to kAhead past it are
    // queued for the next field (the drive and the chip both take 588 frames a sector, 75 sectors a second).
    void cd_field(const sat::Machine::CdDrive& cd, snd::Driver& d) {
        const bool playing = cd.state == 3;
        if (!playing || cd.fad + kResync < cursor_ || cd.fad > cursor_ + kResync) {
            if (d.cdda_queued() || queued_) {
                d.cdda_flush();
                if (playing && queued_) ++stats_.cd_resyncs;
                queued_ = false;
            }
            cursor_ = cd.fad;
            if (!playing) {
                stats_.cd_queued = 0;
                return;
            }
        }
        std::array<std::uint8_t, 2352> raw{};
        std::array<std::int16_t, 2 * 588> pcm{};
        while (cursor_ < cd.fad + kAhead && cursor_ < cd.play_end) {
            if (!read_sector(cd, cursor_, raw)) raw.fill(0);
            for (std::size_t i = 0; i < pcm.size(); ++i)  // little-endian 16-bit, L then R
                pcm[i] = std::int16_t(std::uint16_t(raw[2 * i] | raw[2 * i + 1] << 8));
            d.cdda_push(pcm.data(), 588);
            queued_ = true;
            ++cursor_;
        }
        stats_.cd_queued = std::uint32_t(d.cdda_queued() / 588);
    }

    // The 2352 bytes of CD-DA at disc frame address `fad`.
    bool read_sector(const sat::Machine::CdDrive& cd, std::uint32_t fad, std::array<std::uint8_t, 2352>& out) {
        const std::uint8_t n = cd.track_at(fad);
        for (const cd::Track& t : disc_.tracks()) {
            if (t.number != n || !t.is_audio()) continue;
            const std::uint32_t first = cd.toc[n].start - t.stored_pregap();  // FAD of the track's first stored frame
            if (fad < first || fad - first >= t.frames) return false;
            return disc_.read_track_raw(t, fad - first, out);
        }
        return false;
    }

    cd::ChdDisc& disc_;
    bool com_ = false;
    Microsoft::WRL::ComPtr<IXAudio2> xaudio_;
    IXAudio2MasteringVoice* master_ = nullptr;
    std::uint32_t cursor_ = 0;
    bool queued_ = false;
    static constexpr std::size_t kDriverRing = 8;  // driver buffers XAudio2 may hold (a field each)
    IXAudio2SourceVoice* driver_voice_ = nullptr;
    std::array<std::array<std::int16_t, 2 * 2048>, kDriverRing> driver_ring_{};
    std::size_t driver_next_ = 0;
    bool submitted_ = false;
    Stats stats_;
};

}  // namespace

std::unique_ptr<HostAudio> HostAudio::create(cd::ChdDisc& disc, std::string& error) {
    auto a = std::make_unique<XAudio2Audio>(disc);
    if (!a->init(error)) return nullptr;
    return a;
}

}  // namespace spe::app
