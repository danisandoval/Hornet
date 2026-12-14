#include "app/presenter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include <windows.h>
#include <timeapi.h>
#if defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>  // _mm_pause (the steady present's spin)
#endif

#include "app/widescreen.h"
#include "game/fine.h"
#include "game/wide.h"
#include "sat/devices.h"

namespace spe::app {

namespace {

constexpr std::uint32_t kVdp1Regs = 0x05D00000, kVdp2Regs = 0x05F80000;
constexpr std::size_t kFbWords = std::size_t(gfx::kVdp1FbWidth) * gfx::kVdp1FbHeight;

// The analog stick's X byte as the SMPC reports it (0 full left, 0x80 at rest, 0xff full right) from SDL's left stick
// x: past a dead zone of 3000 (about 9%) the rest of its travel spans the byte's; within it the pad's Left / Right
// (the d-pad, the arrow keys) steer at full lock.
std::uint8_t steer_byte(std::int16_t x, std::uint16_t pad) {
    constexpr int kDead = 3000;
    constexpr std::uint16_t kRight = 1u << 15, kLeft = 1u << 14;
    const int v = x;
    if (std::abs(v) <= kDead) return (pad & kLeft) != 0 ? 0x00 : (pad & kRight) != 0 ? 0xff : 0x80;
    const double t = std::min(1.0, double(std::abs(v) - kDead) / double(32767 - kDead));
    return v < 0 ? std::uint8_t(0x80 - int(std::lround(t * 128.0))) : std::uint8_t(0x80 + int(std::lround(t * 127.0)));
}

std::vector<std::uint8_t> read_all(const std::string& path, std::size_t size) {
    std::vector<std::uint8_t> data(size);
    std::ifstream in(path, std::ios::binary);
    in.read(reinterpret_cast<char*>(data.data()), std::streamsize(size));
    return in ? data : std::vector<std::uint8_t>{};
}

bool write_all(const std::filesystem::path& path, const std::vector<std::uint8_t>& data) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    return bool(f);
}

// The VDP1 start state as `vdp1` / `compose` options.
std::string state_args(const gfx::Vdp1State& s) {
    const auto n = [](std::int32_t v) { return std::to_string(v); };
    return "--local " + n(s.local_x) + "," + n(s.local_y) + " --sysclip " + n(s.sys_clip_x) + "," + n(s.sys_clip_y) +
           " --userclip " + n(s.user_clip[0]) + "," + n(s.user_clip[1]) + "," + n(s.user_clip[2]) + "," +
           n(s.user_clip[3]);
}

// Integers separated by commas, exactly `count` of them.
bool parse_ints(const std::string& text, std::int32_t* out, int count) {
    std::size_t pos = 0;
    for (int i = 0; i < count; ++i) {
        if (i > 0) {
            if (pos >= text.size() || text[pos] != ',') return false;
            ++pos;
        }
        try {
            std::size_t used = 0;
            out[i] = std::int32_t(std::stol(text.substr(pos), &used, 0));
            pos += used;
        } catch (...) {
            return false;
        }
    }
    return pos == text.size();
}

// One VDP1 start-state option at args[i] (--local X,Y | --sysclip X,Y | --userclip X0,Y0,X1,Y1), its value taken:
// 1 taken, 0 not one of them, -1 malformed.
int state_option(const std::vector<std::string>& args, std::size_t& i, gfx::Vdp1State& s) {
    const std::string& a = args[i];
    if (a != "--local" && a != "--sysclip" && a != "--userclip") return 0;
    if (i + 1 >= args.size()) return -1;
    const std::string& v = args[++i];
    std::int32_t two[2];
    if (a == "--local") {
        if (!parse_ints(v, two, 2)) return -1;
        s.local_x = two[0], s.local_y = two[1];
    } else if (a == "--sysclip") {
        if (!parse_ints(v, two, 2)) return -1;
        s.sys_clip_x = two[0], s.sys_clip_y = two[1];
    } else if (!parse_ints(v, s.user_clip, 4)) {
        return -1;
    }
    return 1;
}

}  // namespace

const std::uint16_t* SpriteLayer::get(sat::Machine& m, gfx::Renderer& renderer) {
    auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(kVdp1Regs));
    if (!vdp1) return nullptr;
    const auto& shown = vdp1->shown();
    if (shown.pixels.size() == kFbWords) return shown.pixels.data();  // (kept by the rasterizer)
    if (shown.vram.empty()) return nullptr;
    if (drawn_for != shown.revision) {
        std::string error;
        ok = renderer.draw_vdp1({shown.vram.data(), shown.erase_word, shown.start}, fb, error);
        drawn_for = shown.revision;
    }
    return ok ? fb.data() : nullptr;
}

void attach_rasterizer(sat::Machine& m, gfx::Renderer& renderer, bool keep_under) {
    m.vdp1_rasterize = [&renderer, keep_under](sat::Vdp1Frame& f) {
        const bool over = f.pixels.size() == kFbWords;  // (the device keeps them: erased, kept, CPU-written)
        if (keep_under && over) f.under = f.pixels;
        else f.under.clear();
        std::string error;
        if (!renderer.draw_vdp1({f.vram.data(), f.erase_word, f.start, over ? f.pixels.data() : nullptr}, f.pixels,
                                error)) {
            std::fprintf(stderr, "vdp1: list not drawn: %s\n", error.c_str());
            f.pixels.clear();
        }
    };
}

void detach_rasterizer(sat::Machine& m) { m.vdp1_rasterize = nullptr; }

gfx::Vdp2View field_picture(sat::Machine& m, SpriteLayer& sprites, gfx::Renderer* renderer) {
    // Before the first vblank-out (no field has run) there is no latch yet: the live state.
    const bool latched = !m.display.vram.empty();
    return {latched ? m.display.regs.data() : m.mem.device_at(kVdp2Regs)->regs().data(),
            latched ? m.display.vram.data() : m.mem.vdp2_vram.data(),
            latched ? m.display.cram.data() : m.mem.vdp2_cram.data(),
            renderer ? sprites.get(m, *renderer) : nullptr};
}

bool shown_vdp1(sat::Machine& m, gfx::Vdp1View& vdp1, std::uint64_t& key) {
    auto* dev = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(kVdp1Regs));
    if (!dev || dev->shown().vram.empty()) return false;
    const auto& shown = dev->shown();
    vdp1 = {shown.vram.data(), shown.erase_word, shown.start,
            shown.under.size() == kFbWords ? shown.under.data() : nullptr};
    key = shown.revision;
    return true;
}

FieldShots::~FieldShots() {
    if (attached_) detach_rasterizer(*attached_);
}

void FieldShots::attach(sat::Machine& m) {
    std::string error;
    if (!renderer_) renderer_ = gfx::Renderer::create(true, error);  // WARP: the same frames on every machine
    if (!renderer_) {
        std::fprintf(stderr, "run: no renderer, no frames: %s\n", error.c_str());
        failed_ = true;
        return;
    }
    attach_rasterizer(m, *renderer_);
    attached_ = &m;
}

void FieldShots::shoot(sat::Machine& m) {
    if (failed_) return;
    std::string error;
    if (!renderer_) {
        renderer_ = gfx::Renderer::create(true, error);  // WARP: the same frames on every machine
        if (!renderer_) {
            std::fprintf(stderr, "run: no renderer, no frames: %s\n", error.c_str());
            failed_ = true;
            return;
        }
    }
    if (!renderer_->compose(field_picture(m, sprites_, renderer_.get()), image_, error)) {
        std::fprintf(stderr, "run: no frame at field %llu: %s\n", static_cast<unsigned long long>(m.field),
                     error.c_str());
        return;
    }
    const std::string path = (std::filesystem::path(out_) / ("frame_" + std::to_string(m.field) + ".ppm")).string();
    if (gfx::write_ppm(path, image_)) ++written_;
    else std::fprintf(stderr, "run: cannot write %s\n", path.c_str());
}

void FieldShots::dump_video(sat::Machine& m) {
    const std::filesystem::path out(out_);
    const std::string f = std::to_string(m.field);
    write_all(out / ("vdp1_" + f + ".bin"), m.mem.vdp1_vram);
    write_all(out / ("vdp2_" + f + ".bin"), m.mem.vdp2_vram);
    write_all(out / ("cram_" + f + ".bin"), m.mem.vdp2_cram);
    write_all(out / ("vdp2regs_" + f + ".bin"), m.mem.device_at(kVdp2Regs)->regs());
    write_all(out / ("vdp1regs_" + f + ".bin"), m.mem.device_at(kVdp1Regs)->regs());
    // The VDP2 state frame_<field>.ppm shows: latched at the field's vblank-out (sat::Machine::display). The files
    // above are the state after the field's vblank-in, which the next field's picture starts from.
    write_all(out / ("vdp2disp_" + f + ".bin"), m.display.vram);
    write_all(out / ("cramdisp_" + f + ".bin"), m.display.cram);
    write_all(out / ("vdp2regsdisp_" + f + ".bin"), m.display.regs);
    // The VDP1 state carried into the lists (kit fix 2026-12-10), as `vdp1` / `compose` options: the shown list's
    // start (frame_<field>.ppm's sprite layer) and the state the next list drawn from vdp1_<field>.bin starts from.
    if (auto* dev = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(kVdp1Regs))) {
        std::ofstream txt(out / ("vdp1state_" + f + ".txt"));
        txt << "shown " << state_args(dev->shown().start) << "\nnext " << state_args(dev->carried()) << "\n";
        // The kept framebuffers (with the rasterizer; kit fix 2026-12-10), as the oracle's vdp1fb_<frame>.bin: two
        // 512 x 256 buffers of big-endian words, here the shown one first, then the one being drawn.
        if (dev->shown().pixels.size() == kFbWords && dev->drawn().pixels.size() == kFbWords) {
            std::vector<std::uint8_t> both(4 * kFbWords);
            const std::uint16_t* src[2] = {dev->shown().pixels.data(), dev->drawn().pixels.data()};
            for (std::size_t b = 0; b < 2; ++b)
                for (std::size_t w = 0; w < kFbWords; ++w) {
                    both[(b * kFbWords + w) * 2] = std::uint8_t(src[b][w] >> 8);
                    both[(b * kFbWords + w) * 2 + 1] = std::uint8_t(src[b][w]);
                }
            write_all(out / ("vdp1fb_" + f + ".bin"), both);
        }
    }
}

Presenter::Presenter(sat::Machine& m, HostWindow& window, gfx::Renderer& renderer, HostAudio* audio,
                     host::FrameLog* log, Options options)
    : machine_(m), window_(window), renderer_(renderer), audio_(audio), log_(log), options_(options),
      epoch_(Clock::now()) {
    steering_next_ = options_.steering;
    timeBeginPeriod(1);  // 1 ms sleep granularity for the field pacing
    if (options_.paced) host_raise_thread_priority();  // (the steady present's sleeps end on time)
    epoch_ns_ = std::chrono::duration_cast<std::chrono::nanoseconds>(epoch_.time_since_epoch()).count();
    const bool enhanced = options_.resolution != gfx::kResolutionOriginal;
    display_ = options_.display;
    display_.subframes = 0;
    if (!enhanced) display_.mode = gfx::kDisplaySharp;
    beam_asked_ = options_.crt_beam && display_.mode == gfx::kDisplayCrt && options_.paced;
    if (options_.crt_beam && !beam_asked_) std::fprintf(stderr, "play: crt_beam needs display = crt (enhanced): off\n");
    if (beam_asked_) {
        // Until the start check, Nf from the display mode's rate (240 Hz when SDL cannot say).
        const double hz = window_.refresh_hz();
        mode_period_ns_ = hz > 0 ? 1e9 / hz : 0.0;
        clock_.set_refreshes_per_field(kFieldNs / (mode_period_ns_ > 0 ? mode_period_ns_ : 1e9 / 240.0));
        beam_ = true;
        display_.subframes = float(clock_.refreshes_per_field());
        steps_.assign(240, 0);
    }
    renderer_.set_display(display_);
    renderer_.set_deferred_present(options_.paced && !beam_);
    // The original picture and `run`'s frames need the pixels the VDP1 keeps (Daytona never erases); the enhanced
    // picture draws the shown list at scale from its erase word (B0004). The saturn renderer also takes each buffer's
    // pixels from before its list, the scaled list's underlay (B0004). The modern renderer does not need them (D0005
    // "Steam Deck performance"), and the rasterizer is a GPU round trip a list (draw_vdp1 waits for the GPU and reads
    // the buffer back), so it is attached only for the original picture and the saturn renderer.
    attach_kept_pixels(m);
    // Widescreen (D0005 step 3): the game's capture keeps what the wider race screen (352 dots) shows past its edges;
    // the modern renderer (step 4) also takes every polygon's camera corners.
    renderer_.set_modern_2d(enhanced && options_.modern);
    renderer_.set_depth_mode(options_.depth);
    // (the widest margin: the race screen with its 224 rows shown; a frame without its bands takes less of it)
    game::wide::set_capture(enhanced ? wide_margin(352, 224, aspect()) : 0, enhanced && options_.modern);
    game::wide::set_far(options_.draw_distance_full ? kFarCells : 0);  // full draw distance (step 5)
    game::wide::set_best_lod(options_.best_lod);
    game::fine::set_enabled(enhanced);  // exact angles in the enhanced picture's draw (smooth pans at 60)
}

void Presenter::attach_kept_pixels(sat::Machine& m) {
    const bool enhanced = options_.resolution != gfx::kResolutionOriginal;
    if (enhanced && options_.modern) detach_rasterizer(m);
    else attach_rasterizer(m, renderer_, enhanced);
}

Presenter::~Presenter() {
    game::wide::set_capture(0);
    game::fine::set_enabled(false);
    detach_rasterizer(machine_);
    renderer_.set_deferred_present(false);
    timeEndPeriod(1);
    if (beam_asked_ && clock_.fields() > 0) print_beam();
}

void Presenter::print_beam() const {
    const double period = slope_ns_ > 0 ? slope_ns_ : beam_period_ns();
    std::printf("play: crt beam: %.3f Hz measured (mode %.3f Hz), %.4f refreshes a field; %llu fields, %llu refreshes "
                "presented, missed refreshes %llu, stalls %llu, 5-refresh fields %llu\n",
                period > 0 ? 1e9 / period : 0.0, mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0,
                clock_.refreshes_per_field(), (unsigned long long)clock_.fields(),
                (unsigned long long)clock_.refreshes(), (unsigned long long)clock_.missed(), (unsigned long long)stalls_,
                (unsigned long long)clock_.long_fields());
    const char* output = output_hdr_ == 1 ? "HDR" : output_hdr_ == 0 ? "SDR" : "unknown";
    if (lock_n_ > 0)
        std::printf("play: crt beam lock: locked at %d refreshes a field (fields started a refresh late %llu); output "
                    "%s; ", lock_n_, (unsigned long long)clock_.late_starts(), output);
    else
        std::printf("play: crt beam lock: fractional (%s); output %s; ",
                    lock_why_.empty() ? "no start check" : lock_why_.c_str(), output);
    if (rate_field_ > 0)
        std::printf("sound rate %.5f, measured %.4f fields/s against %.3f refreshes/s over %llu fields, set at field "
                    "%llu", audio_ratio_, rate_fields_hz_, rate_refresh_hz_, (unsigned long long)kRateFields,
                    (unsigned long long)rate_field_);
    else
        std::printf("sound rate %.5f (not measured)", audio_ratio_);
    if (off_field_ > 0) std::printf("; beam off at field %llu", (unsigned long long)off_field_);
    std::printf("\nplay: crt beam episodes %llu (fields started again %llu):", (unsigned long long)episodes_total_,
                (unsigned long long)clock_.restarts());
    for (const Episode& e : episodes_)
        std::printf(" %llu:%d%s", (unsigned long long)e.field, e.missed, e.stall ? "(stall)" : "");
    if (episodes_total_ > episodes_.size())
        std::printf(" ... %llu more", (unsigned long long)(episodes_total_ - episodes_.size()));
    std::printf("\n");
}

double Presenter::beam_period_ns() const { return median_ns_ > 0 ? median_ns_ : mode_period_ns_; }

void Presenter::set_audio_ratio(double ratio) {
    ratio = std::clamp(ratio, 1.0 - kLockBound, 1.0 + kLockBound);
    if (ratio == audio_ratio_) return;
    audio_ratio_ = ratio;
    if (audio_) audio_->set_rate(ratio);
}

void Presenter::beam_off(const char* why) {
    std::fprintf(stderr, "play: crt_beam off: %s\n", why);
    off_field_ = std::max<std::uint64_t>(field_now_, 1);
    set_audio_ratio(1.0);
    beam_ = false;
    display_.subframes = 0;
    renderer_.set_display(display_);
    renderer_.set_deferred_present(options_.paced);
    pacer_ = host::FieldPacer(now_ns());  // the steady present's field clock from now
    field_deadline_ns_ = -1;
}

void Presenter::add_episode(std::uint64_t field, int missed, bool stall) {
    ++episodes_total_;
    if (episodes_.size() < kEpisodesShown) episodes_.push_back({field, missed, stall});
}

host::BeamClock::Refresh Presenter::take_refresh(host::FrameLogRecord& row) {
    const host::BeamClock::Refresh r = clock_.take();
    if (row.span == 0) row.phase = r.phase;  // the field's first present
    row.span = std::max(row.span, r.span);
    return r;
}

void Presenter::beam_wait(host::FrameLogRecord& row) {
    std::int64_t ret = 0;
    bool blocked = false;
    const std::int64_t before = now_ns();
    if (!renderer_.wait_refresh(ret, blocked) || !blocked) return;  // the frame was taken earlier: no flip time
    const std::int64_t flip = ret - epoch_ns_;
    field_blocked_ = true;
    field_wait_ns_ += std::max<std::int64_t>(0, flip - before);
    if (refresh0_ns_ < 0) refresh0_ns_ = flip;
    if (last_flip_ns_ >= 0) {
        const std::int64_t gap = flip - last_flip_ns_;
        const std::uint64_t k = queued_ - last_flip_q_;  // presents flipped since the last flip seen
        const double period = beam_period_ns();
        if (gap > host::FieldPacer::kStallNs) {
            // A stall (loading, the window moved): the field starts again at the next refresh.
            clock_.restart();
            ++stalls_;
            row.resync = true;
            anchor_ns_ = -1;
            add_episode(row.field, period > 0 ? std::max(0, int(std::lround(double(gap) / period)) - int(k)) : 0, true);
        } else if (k > 0) {
            int missed = 0;
            if (period > 0) missed = std::max(0, int(std::lround(double(gap) / period)) - int(k));
            if (missed > 0) {
                clock_.miss(missed);
                row.missed += missed;
                add_episode(row.field, missed, false);
                if (double(gap) > 1.5 * kFieldNs) ++stalls_;
                else if (beam_fields_ > 600 && beam_fields_ <= 1200) rule_missed_ += std::uint64_t(missed);
            }
            refresh_index_ += double(k + std::uint64_t(missed));
            if (k == 1) {  // a single-refresh spacing: the period's median
                steps_[step_at_] = gap;
                step_at_ = (step_at_ + 1) % steps_.size();
                if (++step_count_ % 60 == 0 || step_count_ == 120) {
                    std::vector<std::int64_t> s(steps_.begin(),
                                                steps_.begin() + std::min<std::size_t>(step_count_, steps_.size()));
                    std::nth_element(s.begin(), s.begin() + s.size() / 2, s.end());
                    median_ns_ = double(s[s.size() / 2]);
                }
            }
            // The slope over about 10 s of flips: the refresh period that keeps fields at 59.94 a second.
            if (beam_checked_) {
                if (anchor_ns_ < 0) {
                    anchor_ns_ = flip, anchor_index_ = refresh_index_;
                } else if (refresh_index_ - anchor_index_ >= 10.0 * 1e9 / std::max(period, 1e6)) {
                    slope_ns_ = double(flip - anchor_ns_) / (refresh_index_ - anchor_index_);
                    anchor_ns_ = flip, anchor_index_ = refresh_index_;
                }
            }
        }
    }
    last_flip_ns_ = flip;
    last_flip_q_ = queued_;
}

void Presenter::beam_field_end(host::FrameLogRecord& row) {
    ++beam_fields_;
    if (beam_fields_ > 600 && beam_fields_ <= 1200) rule_refreshes_ += std::uint64_t(row.presents);
    if (!beam_checked_ && step_count_ >= 120) {  // the start check
        beam_checked_ = true;
        const double nf = kFieldNs / median_ns_;
        const bool agree = mode_period_ns_ <= 0 || std::abs(median_ns_ - mode_period_ns_) / mode_period_ns_ < 0.005;
        if (!agree || nf < 1.9) {
            char why[160];
            std::snprintf(why, sizeof why, "the display flips at %.3f Hz (mode %.3f Hz): %s", 1e9 / median_ns_,
                          mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0,
                          nf < 1.9 ? "under 2 refreshes a field (120 Hz or more needed)"
                                   : "not the mode's rate (vsync off?)");
            beam_off(why);
            return;
        }
        clock_.set_refreshes_per_field(nf);
        std::printf("play: crt beam: %.3f Hz (mode %.3f Hz), %.4f refreshes a field", 1e9 / median_ns_,
                    mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0, nf);
        const int n = int(std::lround(nf));
        const double off = n >= 2 ? nf / double(n) - 1.0 : 1.0;
        if (n >= 2 && std::abs(off) < kLockBound) {
            lock_n_ = n;
            clock_.lock(n);  // the next field starts at phase 0
            set_audio_ratio(nf / double(n));
            std::printf(": locked at %d a field (sound rate %.5f until measured)\n", n, audio_ratio_);
        } else {
            char why[160];
            std::snprintf(why, sizeof why, "%.4f refreshes a field is %.1f%% from %d, over the %.1f%% bound", nf,
                          100.0 * std::abs(off), std::max(n, 2), 100.0 * kLockBound);
            lock_why_ = why;
            std::printf(": not locked, %s: the fractional clock\n", why);
        }
        output_hdr_ = renderer_.output_hdr();
        if (output_hdr_ == 1)
            std::printf("play: crt beam: this display outputs HDR (Windows HDR is on): the beam's light no longer adds "
                        "up row by row; turn HDR off for this display for the beam\n");
    } else if (!beam_checked_ && beam_fields_ >= 600) {
        beam_off("the display does not pace the presents (no flip seen)");
        return;
    }
    // The sound's rate (locked): fields a second over kRateFields fields from the beam's field 600 on, on the flips'
    // clock, in a stretch with no stall, menu or late field start; set once.
    if (lock_n_ > 0 && rate_field_ == 0 && beam_fields_ >= 600 && field_blocked_) {
        const bool broken = row.resync || clock_.late_starts() != rate_late_starts_ || clock_.restarts() != rate_restarts_;
        if (rate_anchor_ns_ < 0 || broken) {
            rate_anchor_ns_ = last_flip_ns_, rate_anchor_fields_ = beam_fields_, rate_anchor_index_ = refresh_index_;
            rate_late_starts_ = clock_.late_starts(), rate_restarts_ = clock_.restarts();
        } else if (beam_fields_ - rate_anchor_fields_ >= kRateFields && last_flip_ns_ > rate_anchor_ns_) {
            rate_fields_hz_ = double(beam_fields_ - rate_anchor_fields_) * 1e9 / double(last_flip_ns_ - rate_anchor_ns_);
            rate_refresh_hz_ = (refresh_index_ - rate_anchor_index_) * 1e9 / double(last_flip_ns_ - rate_anchor_ns_);
            set_audio_ratio(rate_fields_hz_ * kFieldNs / 1e9);
            rate_field_ = row.field;
            std::printf("play: crt beam: %.4f fields a second against %.3f refreshes a second: sound rate %.5f\n",
                        rate_fields_hz_, rate_refresh_hz_, audio_ratio_);
        }
    }
    if (slope_ns_ > 0) clock_.set_refreshes_per_field(kFieldNs / slope_ns_);
    if (float(clock_.refreshes_per_field()) != display_.subframes) {
        display_.subframes = float(clock_.refreshes_per_field());
        renderer_.set_display(display_);
    }
    if (beam_fields_ == 1200 && rule_missed_ * 50 > rule_refreshes_) {  // the 2% rule, once
        char why[160];
        std::snprintf(why, sizeof why, "missed %llu of %llu refreshes over 600 fields (over 2%%)",
                      (unsigned long long)rule_missed_, (unsigned long long)rule_refreshes_);
        beam_off(why);
    }
}

bool Presenter::draw_picture(sat::Machine& m, std::string& err) {
    gfx::Output output;
    window_.size_in_pixels(output.width, output.height);
    if (options_.resolution == gfx::kResolutionOriginal) {
        const gfx::Vdp2View view = field_picture(m, sprites_, &renderer_);
        // The Saturn's TV: 240 lines fill a 4:3 frame, so a 224-line picture is 4:3 x 240 / 224 wide for its height (a
        // border above and below, as on the TV): in a 960 x 720 window it is 960 x 672, every line exactly 3 lines.
        int w = 0, h = 0;
        gfx::display_size(view.regs, w, h);
        output.aspect = 4.0 / 3.0 * 240.0 / double(h);
        output.whole = options_.whole;
        return renderer_.present(window_.handle(), view, output, err);
    }
    // The enhanced picture (D0005): the shown VDP1 list drawn at scale on the GPU, no read-back.
    gfx::Vdp1View vdp1;
    std::uint64_t key = 0;
    const bool has_vdp1 = shown_vdp1(m, vdp1, key);
    const gfx::Vdp2View view = field_picture(m, sprites_, nullptr);
    int w = 0, h = 0;
    gfx::display_size(view.regs, w, h);
    output.aspect = 4.0 / 3.0 * 240.0 / double(h);  // the TV's fit, as the original picture
    // Widescreen (D0005 step 3): a 3D frame the capture sealed is drawn m dots wider each side (Hor+); a 2D screen
    // stays 4:3 (pillarboxed). The capture's margin is the 352-dot race screen's. The modern renderer (step 4): the
    // frame's polygons as float triangles with depth, at any aspect.
    // The picture fills the window's height (owner, 2026-12-11): a 3D frame leaves out the game's letterbox bands
    // (rows the front layers cover edge to edge at the top and bottom) when the rest still fits the window's aspect,
    // and its margin is sized to the rows shown; the last part of a dot the even margin leaves is a stretch under 1%.
    const double target = aspect();
    int top = 0, bottom = 0;
    static thread_local HudScan scan;  // (one scan of the HUD layers a field, for both: Stratos's survey 2026-12-13)
    hud_scan(view, w, h, scan);
    letterbox_rows(scan, top, bottom);
    if (target < 4.0 / 3.0 * 240.0 / double(h - top - bottom)) top = bottom = 0;
    const int margin = wide_margin(w, h - top - bottom, target);
    wide_on_ = (margin > 0 || game::wide::modern()) && margin <= game::wide::margin() && has_vdp1 &&
               build_wide(vdp1.vram, view, w, h, margin, options_.hud, game::wide::modern(), wide_, &scan);
    crop_top_ = crop_bottom_ = 0;
    if (wide_on_) {
        crop_top_ = top, crop_bottom_ = bottom;
        wide_.skip_top = top, wide_.skip_bottom = bottom;
        output.aspect = margin > 0 ? target : 4.0 / 3.0 * 240.0 / double(h - top - bottom);
        output.crop_top = top, output.crop_bottom = bottom;
    }
    return renderer_.present_scaled(window_.handle(), view, has_vdp1 ? &vdp1 : nullptr, key, options_.resolution,
                                    output, err, wide_on_ ? &wide_ : nullptr);
}

std::int64_t Presenter::now_ns() const {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch_).count();
}

void Presenter::wait_until(std::int64_t target_ns) {
    const std::int64_t before = target_ns - now_ns();
    if (before > kSpinNs) host_sleep_ns(before - kSpinNs);
    while (now_ns() < target_ns) {
#if defined(_M_X64) || defined(_M_IX86)
        _mm_pause();
#endif
    }
}

void Presenter::set_shots(std::string dir, std::vector<std::uint64_t> at, std::uint64_t every) {
    shot_dir_ = std::move(dir);
    shot_at_ = std::move(at);
    shot_every_ = every;
    if (!shot_dir_.empty()) std::filesystem::create_directories(shot_dir_);
}

void Presenter::shoot(sat::Machine& m) {
    const std::uint64_t field = m.field;
    std::string error;
    bool ok = false;
    if (options_.resolution == gfx::kResolutionOriginal) {
        ok = renderer_.read_presented(shot_, error);
    } else {
        // The enhanced picture read back at its scaled size (compose_scaled: the pass present_scaled draws, before the
        // sharp or CRT output pass; `window` resolution shot at 3x).
        gfx::Vdp1View vdp1;
        std::uint64_t key = 0;
        const bool has_vdp1 = shown_vdp1(m, vdp1, key);
        const gfx::Vdp2View view = field_picture(m, sprites_, nullptr);
        int w = 0, h = 0;
        gfx::display_size(view.regs, w, h);
        const int n = options_.resolution > 0 ? options_.resolution : 3;
        // (the wide list of this field's picture, draw_picture's, when it was wide)
        const int W = wide_on_ ? w + 2 * wide_.margin : w;
        ok = renderer_.compose_scaled(view, has_vdp1 ? &vdp1 : nullptr, key, W * n, h * n, shot_, error,
                                      wide_on_ ? &wide_ : nullptr);
        // (the rows the window shows: the letterbox bands left out, as draw_picture's)
        if (ok && wide_on_ && (crop_top_ > 0 || crop_bottom_ > 0) && shot_.height == h * n) {
            const std::size_t row = std::size_t(shot_.width) * 3;
            shot_.rgb.erase(shot_.rgb.begin() + std::ptrdiff_t(row * std::size_t((h - crop_bottom_) * n)),
                            shot_.rgb.end());
            shot_.rgb.erase(shot_.rgb.begin(), shot_.rgb.begin() + std::ptrdiff_t(row * std::size_t(crop_top_ * n)));
            shot_.height = (h - crop_top_ - crop_bottom_) * n;
        }
    }
    if (!ok) {
        std::fprintf(stderr, "play: no shot at field %llu: %s\n", static_cast<unsigned long long>(field), error.c_str());
        return;
    }
    const std::string path = (std::filesystem::path(shot_dir_) / ("frame_" + std::to_string(field) + ".ppm")).string();
    if (gfx::write_ppm(path, shot_)) ++shots_written_;
    else std::fprintf(stderr, "play: cannot write %s\n", path.c_str());
}

double Presenter::aspect() const {
    if (options_.aspect > 0) return options_.aspect;
    int w = 0, h = 0;  // fill: the window's
    window_.size_in_pixels(w, h);
    return w > 0 && h > 0 ? double(w) / double(h) : 4.0 / 3.0;
}

void Presenter::set_settings_menu(SettingsMenu* menu, const host::Settings& start, std::function<bool()> start_again,
                                  std::uint64_t shot_field, std::string shot_path, int shot_row) {
    menu_ = menu;
    menu_start_ = menu_now_ = start;
    start_again_ = std::move(start_again);
    menu_shot_field_ = shot_field;
    menu_shot_path_ = std::move(shot_path);
    menu_shot_row_ = shot_row;
}

void Presenter::take_pads(sat::Machine& m) {
    // The settings menu (D0006): F1 / Back, the first start, or a developer's shot hold the game here, after this
    // field's picture.
    if (menu_ && menu_->available()) {
        const bool toggle = window_.take_menu_toggle();
        const bool first = !first_open_checked_ && menu_->wants_first_open();
        first_open_checked_ = true;
        const bool shot = menu_shot_field_ != 0 && m.field >= menu_shot_field_;
        if (toggle || first || shot) hold(m, first);
    }
    std::array<std::uint16_t, 2> pads = window_.pads();
    for (std::size_t i = 0; i < pads.size(); ++i) {
        pad_latch_[i] &= pads[i];  // a key let go is the game's again
        pads[i] &= std::uint16_t(~pad_latch_[i]);
    }
    // Analog steering (host::Settings::steering): port 1 is a 3D pad in analog mode, as the oracle's analog runs
    // (sat::Machine::AnalogPad): the stick from the gamepad's left stick, R / L (the view buttons) as the triggers at
    // full travel, the d-pad and the buttons as they are. The game keeps the pad's type from the car select (into the
    // car's +0x9e), so a change is taken only outside the race scenes (0x0e to 0x1d).
    const std::uint32_t scene = m.mem.r32(0x0605ad10);
    if (scene < 0x0e || scene > 0x1d) options_.steering = steering_next_;
    sat::Machine::AnalogPad& a = m.analog[0];
    a.on = options_.steering == 1;
    if (a.on) {
        a.axes = {steer_byte(window_.sticks()[0], pads[0]), 0x80, std::uint8_t((pads[0] & 0x80) != 0 ? 0xff : 0),
                  std::uint8_t((pads[0] & 0x08) != 0 ? 0xff : 0)};
        pads[0] = std::uint16_t(pads[0] & ~0x0088u);
    }
    m.pad = pads;
}

void Presenter::apply_live(const host::Settings& s) {
    steering_next_ = s.steering;  // (taken outside a race, take_pads)
    // The resolution between enhanced ones (original against enhanced changes the rasterizer's keeping: a restart).
    const int res = host::play_resolution(s);
    if ((res == gfx::kResolutionOriginal) == (options_.resolution == gfx::kResolutionOriginal)) options_.resolution = res;
    if (options_.resolution != gfx::kResolutionOriginal) {
        display_.mode = s.display;
        display_.mask = s.crt_mask;
        display_.strength = float(s.crt_strength) / 100.0f;
        display_.brightness = float(s.crt_beam_brightness) / 100.0f;
        if (beam_ && display_.mode != gfx::kDisplayCrt) beam_off("the settings menu chose the HD version");
        renderer_.set_display(display_);
        // The aspect and the HUD rule (D0005 step 3): the capture's margin follows from the next frame built.
        options_.aspect = s.aspect;
        options_.hud = s.hud;
        // The renderer and its texture filter (D0005 step 4); the depth path is the start's (restart).
        options_.modern = s.renderer == 1;
        attach_kept_pixels(sat::machine());  // (the saturn renderer keeps them, the modern one does not)
        options_.draw_distance_full = s.draw_distance == 1;
        game::wide::set_far(options_.draw_distance_full ? kFarCells : 0);
        options_.best_lod = s.draw_distance == 1;
        game::wide::set_best_lod(options_.best_lod);
        renderer_.set_modern_2d(options_.modern);
        renderer_.set_texture_filter(s.texture_filter, s.anisotropy);
        game::wide::set_capture(wide_margin(352, 224, aspect()), options_.modern);
    }
    // The logic rate (D0007): from the next race (game/rate.h enter_scene).
    if (host::play_tick(s) != sat::machine().rate.tick) sat::machine().rate.next_tick = std::uint8_t(host::play_tick(s));
    else sat::machine().rate.next_tick = 0;
    if (s.fullscreen != menu_now_.fullscreen) window_.set_fullscreen(s.fullscreen);
    if (!s.fullscreen && (s.scale != menu_now_.scale || s.fullscreen != menu_now_.fullscreen)) {
        int w = 0, h = 0;
        host::window_size(s, w, h);
        window_.set_window_size(w, h);
    }
    menu_now_ = s;
}

void Presenter::hold(sat::Machine& m, bool first_start) {
    if (audio_) audio_->hold(true);
    window_.set_menu_mode(true);
    window_.take_menu_toggle();  // (the press that opened it)
    menu_->open(first_start);
    if (menu_shot_field_) menu_->select(menu_shot_row_);
    Canvas canvas;
    bool reported = false;
    while (menu_->is_open()) {
        const std::int64_t start = now_ns();
        MenuInput in;
        if (!window_.pump()) {
            in.back = true;  // the window closed: the menu closes (and writes), then the run ends
            menu_->input(in);
            window_.set_menu_mode(false);
            throw sat::Machine::StopRun{};
        }
        in.pads = window_.pads();
        in.toggle = window_.take_menu_toggle();
        in.back = window_.take_menu_back();
        if (!menu_shot_field_) menu_->input(in);
        host::Settings now;
        if (menu_->take_change(now)) apply_live(now);
        if (!menu_->is_open()) break;
        menu_->draw(canvas);
        gfx::Output output{0, 0, 4.0 / 3.0};
        window_.size_in_pixels(output.width, output.height);
        const gfx::Renderer::Overlay overlay{canvas.width, canvas.height, canvas.rgba.data(), 0.55f};
        gfx::Image shot;
        std::string err;
        if (!renderer_.present_held(window_.handle(), output, overlay, err, menu_shot_field_ ? &shot : nullptr) &&
            !reported) {
            std::fprintf(stderr, "play: settings menu: %s\n", err.c_str());
            reported = true;
        }
        if (menu_shot_field_) {
            if (!shot.rgb.empty() && !gfx::write_ppm(menu_shot_path_, shot))
                std::fprintf(stderr, "play: cannot write %s\n", menu_shot_path_.c_str());
            else if (!shot.rgb.empty())
                std::printf("play: settings menu shot at field %llu: %s\n", (unsigned long long)m.field,
                            menu_shot_path_.c_str());
            window_.set_menu_mode(false);
            throw sat::Machine::StopRun{};
        }
        // The present waits for the display; without vsync (a hidden window) at most 120 pictures a second.
        host_sleep_ns(start + 8'000'000 - now_ns());
    }
    window_.set_menu_mode(false);
    if (audio_) audio_->hold(false);
    // The field clock starts again from now: no catch-up burst, the game sees no time pass.
    pacer_ = host::FieldPacer(now_ns());
    field_deadline_ns_ = -1;
    if (beam_) {
        clock_.rebase();  // the next field starts at phase 0 at the next refresh
        last_flip_ns_ = -1;
        anchor_ns_ = -1;
        rate_anchor_ns_ = -1;
    }
    pad_latch_ = window_.pads();
    if (menu_->take_restart() && start_again_) {
        if (start_again_()) throw sat::Machine::StopRun{};
        std::fprintf(stderr, "play: Hornet could not be started again\n");
    }
}

void Presenter::field(sat::Machine& m) {
    host::FrameLogRecord row;
    row.field = m.field;
    row.start_ns = now_ns();
    row.game_ns = last_return_ns_ < 0 ? 0 : row.start_ns - last_return_ns_;
    if (!window_.pump()) throw sat::Machine::StopRun{};
    if (audio_) audio_->field(m);
    field_now_ = m.field;
    // The beam simulation: the field starts Nf refreshes after the last one; refresh 0 waits for the display, then the
    // whole picture is drawn. A field a miss jumped past draws nothing (the game catches up).
    bool draw = true;
    if (beam_) {
        field_blocked_ = false, field_wait_ns_ = 0, refresh0_ns_ = -1;
        clock_.start_field();
        draw = clock_.has_refresh();
        if (draw) {
            beam_wait(row);
            const host::BeamClock::Refresh r = take_refresh(row);
            renderer_.set_beam_refresh({float(r.phase), float(r.span), r.repeat, std::uint32_t(r.index)});
        }
    }
    const std::int64_t present_start = now_ns();
    std::string err;
    const bool ok = draw && draw_picture(m, err);
    if (draw && !ok && !reported_) {
        std::fprintf(stderr, "play: %s\n", err.c_str());
        reported_ = true;
    }
    if (ok && !shot_dir_.empty() &&
        ((shot_every_ && m.field % shot_every_ == 0) ||
         std::find(shot_at_.begin(), shot_at_.end(), m.field) != shot_at_.end()))
        shoot(m);
    const std::int64_t present_end = now_ns();
    row.present_ns = present_end - present_start;
    if (beam_) {
        // The field's other refreshes: each waits for the flip of the one before, then the CRT pass alone.
        row.shown_ns = present_end;
        if (ok) {
            ++queued_;
            row.presents = 1;
            while (clock_.has_refresh()) {
                beam_wait(row);
                const host::BeamClock::Refresh r = take_refresh(row);
                if (!renderer_.present_subframe({float(r.phase), float(r.span), r.repeat, std::uint32_t(r.index)}, err))
                    break;
                ++queued_;
                ++row.presents;
            }
        }
        while (clock_.has_refresh()) clock_.take();  // (a picture that failed: its refreshes pass unshown)
        row.spin_ns = field_wait_ns_;
        row.lock = lock_n_;
        row.restart = row.restart || clock_.restarted();
        if (audio_) row.audio_queued = int(audio_->stats().driver_queued);
        const bool blocked = field_blocked_;
        beam_field_end(row);
        // No blocking wait in the whole field (a hidden window, vsync forced off): the field sleeps out its 1001/60 ms.
        if (beam_ && !blocked) host_sleep_ns(row.start_ns + std::int64_t(kFieldNs) - now_ns());
        take_pads(m);
        row.deadline_ns = refresh0_ns_ >= 0 ? refresh0_ns_ : row.start_ns;
        row.wake_ns = now_ns();
        row.late_ns = 0;
        row.interval_ns = last_wake_ns_ < 0 ? 0 : row.wake_ns - last_wake_ns_;
        last_wake_ns_ = row.wake_ns;
        if (log_) log_->append(row);
        last_return_ns_ = now_ns();
        return;
    }
    if (options_.paced) {
        // The steady present: the picture handed over at a fixed time after the field's deadline.
        if (field_deadline_ns_ >= 0) {
            adapt_present_offset(now_ns() - field_deadline_ns_);
            const std::int64_t target = field_deadline_ns_ + present_offset_ns_;
            if (now_ns() > target) row.missed = 1;
            else {
                const std::int64_t from = now_ns();
                wait_until(target);
                row.spin_ns = now_ns() - from;
            }
        }
        row.shown_ns = now_ns();
        if (!renderer_.present_pending(err) && !reported_) {
            std::fprintf(stderr, "play: %s\n", err.c_str());
            reported_ = true;
        }
    } else {
        row.shown_ns = present_end;
    }
    row.presents = ok ? 1 : 0;
    const std::int64_t after_present = now_ns();
    take_pads(m);
    row.events_ns = (present_start - row.start_ns) + (now_ns() - after_present);
    if (options_.paced) {
        const host::FieldPacer::Step step = pacer_.next(now_ns());
        host_sleep_ns(step.deadline_ns - now_ns());  // (no spin: the present above is what must be exact)
        field_deadline_ns_ = step.deadline_ns;
        row.deadline_ns = step.deadline_ns;
        row.resync = step.resync;
    } else {
        row.deadline_ns = now_ns();
    }
    row.wake_ns = now_ns();
    row.late_ns = row.wake_ns - row.deadline_ns;
    row.interval_ns = last_wake_ns_ < 0 ? 0 : row.wake_ns - last_wake_ns_;
    last_wake_ns_ = row.wake_ns;
    if (log_) log_->append(row);
    last_return_ns_ = now_ns();
}

// The steady present's offset follows when this machine's picture is ready: once a window of kReadyWindow fields is
// full, its 98th percentile plus 1 ms (within kPresentOffsetNs..kPresentOffsetMaxNs). It rises as soon as a window asks
// for more and falls only when a window asks for 2 ms less, so the present keeps one phase (each change moves every
// picture once). The 2% left over (a load, a scene's first field) is presented when ready, as before.
void Presenter::adapt_present_offset(std::int64_t ready_ns) {
    if (ready_ns > kPresentOffsetMaxNs) return;  // (a load or a hitch: no offset meets it, it does not count)
    if (ready_ns_.size() < kReadyWindow) ready_ns_.push_back(ready_ns);
    else ready_ns_[ready_next_] = ready_ns;
    ready_next_ = (ready_next_ + 1) % kReadyWindow;
    if (ready_ns_.size() < kReadyWindow || ready_next_ != 0) return;
    std::vector<std::int64_t> sorted = ready_ns_;
    const std::size_t k = kReadyWindow * 98 / 100;
    std::nth_element(sorted.begin(), sorted.begin() + std::ptrdiff_t(k), sorted.end());
    const std::int64_t want = std::clamp<std::int64_t>(sorted[k] + 1'000'000, kPresentOffsetNs, kPresentOffsetMaxNs);
    if (want > present_offset_ns_ || want < present_offset_ns_ - 2'000'000) present_offset_ns_ = want;
}

int compose(const std::vector<std::string>& args) {
    if (args.size() < 5) return 2;
    auto regs = read_all(args[1], 0x120);
    const auto vram = read_all(args[2], 0x80000), cram = read_all(args[3], 0x1000);
    if (regs.empty() || vram.empty() || cram.empty()) {
        std::fputs("hornet: compose: cannot read the snapshot files\n", stderr);
        return 1;
    }
    std::vector<std::uint8_t> vdp1;
    std::vector<std::uint16_t> fb_words;
    bool hardware = false;
    gfx::Vdp1State start;
    for (std::size_t i = 5; i < args.size(); ++i) {
        if (const int taken = state_option(args, i, start); taken != 0) {
            if (taken < 0) return 2;
        } else if (args[i] == "--no-offset") regs[0x110] = regs[0x111] = 0;
        else if (args[i] == "--vdp1" && i + 1 < args.size()) vdp1 = read_all(args[++i], 0x80000);
        else if (args[i] == "--fb" && i + 2 < args.size()) {
            // An oracle framebuffer dump (two 512 x 256 buffers, big-endian words): the sprite layer is buffer N as
            // it is, to see which buffer a picture shows.
            const auto both = read_all(args[i + 1], 0x80000);
            const std::size_t n = std::stoul(args[i + 2]);
            i += 2;
            if (both.empty() || n > 1) {
                std::fputs("hornet: compose: cannot read the framebuffer dump\n", stderr);
                return 1;
            }
            fb_words.resize(std::size_t(gfx::kVdp1FbWidth) * gfx::kVdp1FbHeight);
            for (std::size_t w = 0; w < fb_words.size(); ++w)
                fb_words[w] = std::uint16_t(both[n * 0x40000 + 2 * w] << 8 | both[n * 0x40000 + 2 * w + 1]);
        } else if (args[i] == "--hw") hardware = true;
        else return 2;
    }
    std::string error;
    auto renderer = gfx::Renderer::create(!hardware, error);
    std::vector<std::uint16_t> fb = fb_words;
    if (renderer && !vdp1.empty() && !renderer->draw_vdp1({vdp1.data(), 0, start}, fb, error)) renderer.reset();
    gfx::Image image;
    const gfx::Vdp2View view{regs.data(), vram.data(), cram.data(), fb.empty() ? nullptr : fb.data()};
    if (!renderer || !renderer->compose(view, image, error)) {
        std::fprintf(stderr, "hornet: compose: %s\n", error.c_str());
        return 1;
    }
    if (!gfx::write_ppm(args[4], image)) {
        std::fprintf(stderr, "hornet: compose: cannot write %s\n", args[4].c_str());
        return 1;
    }
    return 0;
}

int vdp1(const std::vector<std::string>& args) {
    if (args.size() < 3) return 2;
    const auto vram = read_all(args[1], 0x80000);
    if (vram.empty()) {
        std::fprintf(stderr, "hornet: vdp1: cannot read %s\n", args[1].c_str());
        return 1;
    }
    std::uint16_t erase = 0;
    gfx::Vdp1State start;  // (an oracle list drawn with the oracle's carried state: --local, --sysclip, --userclip)
    for (std::size_t i = 3; i < args.size(); ++i) {
        if (const int taken = state_option(args, i, start); taken != 0) {
            if (taken < 0) return 2;
        } else if (args[i] == "--erase" && i + 1 < args.size()) erase = std::uint16_t(std::stoul(args[++i], nullptr, 0));
        else return 2;
    }
    std::string error;
    auto renderer = gfx::Renderer::create(true, error);
    std::vector<std::uint16_t> fb;
    int prims = 0;
    if (!renderer || !renderer->draw_vdp1({vram.data(), erase, start}, fb, error, &prims)) {
        std::fprintf(stderr, "hornet: vdp1: %s\n", error.c_str());
        return 1;
    }
    std::vector<std::uint8_t> out(fb.size() * 2);
    for (std::size_t i = 0; i < fb.size(); ++i) {
        out[2 * i] = std::uint8_t(fb[i] >> 8);
        out[2 * i + 1] = std::uint8_t(fb[i]);
    }
    if (!write_all(args[2], out)) {
        std::fprintf(stderr, "hornet: vdp1: cannot write %s\n", args[2].c_str());
        return 1;
    }
    std::printf("vdp1: %d primitives\n", prims);
    return 0;
}

}  // namespace spe::app
