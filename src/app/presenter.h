// The field's picture (from Stratos's src/app/presenter.h): the helpers `run`'s frames use, and `play`'s presenter
// (Presenter below; the original mode only so far, Hornet D0004).
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/settings_menu.h"
#include "gfx/renderer.h"
#include "gfx/vdp1_list.h"
#include "host/beam_clock.h"
#include "host/field_pacer.h"
#include "host/frame_log.h"
#include "sat/machine.h"

namespace spe::app {

// The VDP1 framebuffer the VDP2 shows: the device's kept pixels when a rasterizer is attached (attach_rasterizer),
// else drawn by the renderer from the snapshot the VDP1 device took when drawing started (from the erase word; redrawn
// only when the shown buffer changes). Null when nothing has been drawn yet.
struct SpriteLayer {
    std::vector<std::uint16_t> fb;
    std::uint64_t drawn_for = ~0ull;
    bool ok = false;
    const std::uint16_t* get(sat::Machine& m, gfx::Renderer& renderer);
};

// The VDP1 keeps a buffer's pixels until it erases it (kit fix 2026-12-10, sat::Vdp1Device): with the rasterizer
// attached, `renderer` draws every list as the device starts it, over the pixels its buffer kept (draw_vdp1 with
// Vdp1View::base), into the frame's pixels, which the sprite layer then shows. `renderer` must outlive the
// attachment (detach_rasterizer).
// With `keep_under` each frame also keeps its pixels from before the list (sat::Vdp1Frame::under), which shown_vdp1
// passes as the scaled list's underlay (Vdp1View::base; the enhanced picture, Hornet D0005).
void attach_rasterizer(sat::Machine& m, gfx::Renderer& renderer, bool keep_under = false);
void detach_rasterizer(sat::Machine& m);

// The picture of the field that has just run (Stratos decision 0002, "Presentation phase"): the VDP2 state latched
// at the field's vblank-out (sat::Machine::display) over the VDP1 framebuffer that the frame change at the same
// vblank-out made the shown one.
gfx::Vdp2View field_picture(sat::Machine& m, SpriteLayer& sprites, gfx::Renderer* renderer);

// The VDP1 snapshot the shown framebuffer was drawn from and its frame-change count; false when nothing has been
// drawn yet.
bool shown_vdp1(sat::Machine& m, gfx::Vdp1View& vdp1, std::uint64_t& key);

// `run`'s frames: frame_<field>.ppm of the field's picture (original mode, WARP: the same output on every machine),
// and the video memories at dump fields (vdp1_, vdp2_, cram_, vdp2regs_, vdp1regs_ as after the field's vblank-in;
// vdp2disp_, cramdisp_, vdp2regsdisp_ = the latch frame_<field>.ppm shows; vdp1state_<field>.txt = the VDP1 local
// coordinates and clips carried into the shown list and the next one, as `vdp1` options), for `compose` and the
// oracle tools.
class FieldShots {
public:
    explicit FieldShots(std::string out_dir) : out_(std::move(out_dir)) {}
    ~FieldShots();
    FieldShots(const FieldShots&) = delete;
    FieldShots& operator=(const FieldShots&) = delete;
    // Draws every VDP1 list from now on (attach_rasterizer), so that the frames show the pixels the VDP1 kept:
    // call before the run when it will write frames.
    void attach(sat::Machine& m);
    void shoot(sat::Machine& m);
    void dump_video(sat::Machine& m);
    int written() const { return written_; }

private:
    std::string out_;
    std::unique_ptr<gfx::Renderer> renderer_;
    sat::Machine* attached_ = nullptr;
    bool failed_ = false;
    SpriteLayer sprites_;
    gfx::Image image_;
    int written_ = 0;
};

// The presenter of `play` (Stratos's Presenter, its original-mode path; Hornet D0004). It runs inside
// sat::Machine::on_field, the game's frame wait, so there is no game thread. Each field: window events, the field's
// sound, the field's picture (field_picture: the VDP2 state latched at its vblank-out over the VDP1 framebuffer it
// shows, the same view `run`'s frames compose) presented in the window, the pads for the next field, then the wait for
// the field's deadline (host::FieldPacer: 60000/1001 fields a second, as the Saturn).
// The steady present (Stratos D0005): the picture is drawn as soon as the field has run and handed to the display
// kPresentOffsetNs after the field's deadline, so pictures reach the display 1001/60 ms apart whatever the work took.
// The VDP1 keeps a buffer's pixels until it erases it (Daytona never erases after boot): the presenter attaches its
// renderer as the machine's rasterizer (attach_rasterizer), so every list is drawn over the kept pixels, as in `run`.
// The enhanced picture (Hornet D0005, from Stratos D0005): with a resolution other than original the field's picture is
// drawn at that scale on the GPU (Renderer::present_scaled: the VDP1 list at scale, the VDP2 per dot, no read-back),
// sharp (a box resample) or as a CRT (scanlines, a mask, glow; with crt_beam the beam simulation, below). Not here yet:
// the widescreen picture and the modern renderer (later steps of D0005).
// The settings menu (Hornet D0006, from Stratos's): see set_settings_menu.
//
// The beam simulation (Stratos D0005 "CRT beam, rework" and "integer lock"; ported as is): the display is the only
// clock. One vsynced present a refresh (Renderer::wait_refresh's return is the flip of the present before);
// host::BeamClock starts a field every Nf = T_field / T_refresh refreshes (fields stay 59.94 a second on average). Start
// check over the first 120 single-refresh flip spacings: within 0.5% of the display mode's period and Nf >= 1.9, else
// off (said once). With Nf within 0.3% of a whole N the clock locks to N refreshes a field and both sound voices are
// pitched to match. Missed refreshes over 2% of the beam's fields 601-1200 turn it off. The exit lines print the rate,
// the lock and the sound.
// The full draw distance's reach (D0005 step 5): course cells (2^21 units, 32 of the camera's) each way from the view's
// cell; the game draws 5 (its 4:3 cone) and 1 all round. 63: the whole 64 x 64 course, no pop-in (owner, 2026-12-11).
inline constexpr int kFarCells = 63;

class Presenter {
public:
    struct Options {
        // The picture at a whole multiple of its size, square dots (--pixel-exact); else as the TV shows it (240
        // lines fill 4:3, so a 224-line picture is fitted at 4:3 x 240 / 224).
        bool whole = false;
        bool paced = true;     // false (--unpaced, checks): no waits, every picture presented at once
        int resolution = gfx::kResolutionOriginal;  // host::play_resolution: original, 1..8 or window (D0005)
        gfx::Display display;  // sharp or crt (only with a resolution other than original)
        bool crt_beam = false;  // the beam simulation (display crt only)
        // Widescreen (D0005 step 3, enhanced only): the display aspect (0: fill the window) and the HUD rule
        // (host::Settings::hud).
        double aspect = 4.0 / 3.0;
        int hud = 0;
        // The modern renderer (D0005 step 4, enhanced only): the 3D scene as float triangles with depth, the 2D screens
        // as quads; `depth` its depth path (gfx::kDepth*).
        bool modern = false;
        int depth = 0;
        // Full draw distance (D0005 step 5, modern only): the course cells within kFarCells of the view.
        bool draw_distance_full = false;
        // Best level of detail (D0005 step 5, modern only): every car at its near model; on with the full draw distance.
        bool best_lod = false;
        // The steering (host::Settings::steering): 1 makes port 1 a 3D pad in analog mode, the left stick its stick.
        int steering = 0;
    };
    // `audio` and `log` may be null.
    Presenter(sat::Machine& m, HostWindow& window, gfx::Renderer& renderer, HostAudio* audio, host::FrameLog* log,
              Options options);
    ~Presenter();
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;

    // The on_field hook: throws sat::Machine::StopRun once the window is closed (or Escape pressed).
    void field(sat::Machine& m);

    // Shots of the presented picture (Renderer::read_presented: the display-size picture the window's blit sampled)
    // as DIR/frame_<field>.ppm, at the fields of `at` and every `every` fields: the same names and the same fields as
    // `run --shot-at / --shot-every`, to compare.
    void set_shots(std::string dir, std::vector<std::uint64_t> at, std::uint64_t every);
    int shots_written() const { return shots_written_; }

    // The settings menu (Hornet D0006): F1 or a pad's Back opens it after any field's picture (and by itself once at
    // the first field when menu->wants_first_open()). While it is open the presenter holds: on_field does not return,
    // so no field runs; the sound is held; the last picture is shown again, darkened, with the menu over it. On close
    // the field clock starts again from then and the keys held stay away from the game until released. `start`: the
    // values the run started with; `start_again`: starts Hornet again (the menu's RESTART), then the run ends.
    // Developer's shots: with `shot_field` the menu opens at that field with selectable row `shot_row`, its picture is
    // written to `shot_path` (PPM) and the run ends.
    void set_settings_menu(SettingsMenu* menu, const host::Settings& start, std::function<bool()> start_again,
                           std::uint64_t shot_field = 0, std::string shot_path = {}, int shot_row = 0);

private:
    // The menu's hold (see set_settings_menu) and its live changes (host/settings_rows.h, SettingWhen::Now): the
    // display between sharp and CRT and its keys, the enhanced resolution, the window.
    void hold(sat::Machine& m, bool first_start);
    void apply_live(const host::Settings& s);
    // The VDP1 rasterizer (attach_rasterizer) for the original picture and the saturn renderer; none for the modern
    // renderer, which never reads the kept pixels (D0005 "Steam Deck performance").
    void attach_kept_pixels(sat::Machine& m);
    void take_pads(sat::Machine& m);  // the menu's check, then the pads for the next field (less the latched keys)
    double aspect() const;            // the display aspect in force (fill: the window's)
    gfx::Vdp1Wide wide_;              // the last picture's wide list (draw_picture), when wide_on_
    bool wide_on_ = false;
    int crop_top_ = 0, crop_bottom_ = 0;  // the letterbox rows the last picture left out (draw_picture)
    SettingsMenu* menu_ = nullptr;
    host::Settings menu_start_, menu_now_;
    std::function<bool()> start_again_;
    std::uint64_t menu_shot_field_ = 0;
    std::string menu_shot_path_;
    int menu_shot_row_ = 0;
    bool first_open_checked_ = false;
    std::array<std::uint16_t, 2> pad_latch_{};  // keys held when the menu closed: not passed on until released
    int steering_next_ = 0;  // the steering chosen (Options::steering, the menu), taken outside a race

    using Clock = std::chrono::steady_clock;
    std::int64_t now_ns() const;
    void wait_until(std::int64_t target_ns);
    void shoot(sat::Machine& m);
    // The field's picture: the original one (present) or the enhanced one (present_scaled). False on a failure.
    bool draw_picture(sat::Machine& m, std::string& err);

    // The beam simulation (see the class comment): the wait before a refresh's present; the end of a field (start
    // check, the 2% rule, the sound's rate); turning it off (said once).
    void beam_wait(host::FrameLogRecord& row);
    void beam_field_end(host::FrameLogRecord& row);
    void beam_off(const char* why);
    double beam_period_ns() const;  // the miss test's period: the median spacing, else the mode's
    void set_audio_ratio(double ratio);  // both voices' rate, clamped to the lock's bound
    host::BeamClock::Refresh take_refresh(host::FrameLogRecord& row);
    void add_episode(std::uint64_t field, int missed, bool stall);
    void print_beam() const;  // the exit lines

    static constexpr double kFieldNs = 50'050'000.0 / 3.0;  // 1001/60 ms
    static constexpr double kLockBound = 0.003;
    static constexpr std::uint64_t kRateFields = 1200;
    gfx::Display display_;
    bool beam_asked_ = false, beam_ = false, beam_checked_ = false;
    host::BeamClock clock_;
    double mode_period_ns_ = 0;           // from the display mode (SDL), 0 when unknown
    std::vector<std::int64_t> steps_;     // the last 240 single-refresh flip spacings (ns)
    std::size_t step_at_ = 0;
    std::uint64_t step_count_ = 0;
    double median_ns_ = 0;
    std::int64_t epoch_ns_ = 0;           // epoch_ on steady_clock's own timeline (the waits' returns)
    std::uint64_t queued_ = 0;            // presents queued
    std::int64_t last_flip_ns_ = -1;      // the last flip seen (a blocking wait's return), presenter clock
    std::uint64_t last_flip_q_ = 0;       // presents queued at that flip
    double refresh_index_ = 0;            // display refreshes at the last flip (presents and misses)
    std::int64_t anchor_ns_ = -1;         // the slope's start: a flip and its refresh index
    double anchor_index_ = 0, slope_ns_ = 0;
    std::uint64_t beam_fields_ = 0, stalls_ = 0;
    std::uint64_t rule_refreshes_ = 0, rule_missed_ = 0;  // the 2% rule's window (beam fields 601-1200)
    bool field_blocked_ = false;          // a blocking wait in the current field
    std::int64_t field_wait_ns_ = 0;      // time blocked in the current field's waits
    std::int64_t refresh0_ns_ = -1;       // the current field's refresh-0 wait return
    int lock_n_ = 0;                      // locked: refreshes a field; 0: the fractional clock
    int output_hdr_ = -1;
    std::string lock_why_;
    double audio_ratio_ = 1.0;
    std::int64_t rate_anchor_ns_ = -1;
    std::uint64_t rate_anchor_fields_ = 0, rate_late_starts_ = 0, rate_restarts_ = 0;
    std::uint64_t rate_field_ = 0;
    double rate_fields_hz_ = 0, rate_refresh_hz_ = 0, rate_anchor_index_ = 0;
    std::uint64_t field_now_ = 0, off_field_ = 0;
    struct Episode {
        std::uint64_t field = 0;
        int missed = 0;
        bool stall = false;
    };
    static constexpr std::size_t kEpisodesShown = 32;
    std::vector<Episode> episodes_;
    std::uint64_t episodes_total_ = 0;

    // After the deadline (Stratos D0005, measured at 4K 240 Hz: the picture is ready 1.4 ms after the deadline at the
    // median, 4.1 ms p99); the sleep stops kSpinNs short and spins the rest. Hornet's picture takes longer (full
    // screen 4K, RTX 5070 Ti, 2026-12-13: ready 8.9 ms after the deadline at the median, 9.9 ms p90), so a fixed 6 ms
    // missed every field and the presents followed the work's jitter (pictures 13-18 ms apart on a 240 Hz display:
    // the owner's "wobbly cars"). The offset follows the machine instead (adapt_present_offset): at least
    // kPresentOffsetNs, at most kPresentOffsetMaxNs (the next field's work must still start on time).
    static constexpr std::int64_t kPresentOffsetNs = 6'000'000;
    static constexpr std::int64_t kPresentOffsetMaxNs = 13'000'000;
    static constexpr std::int64_t kSpinNs = 500'000;
    // The ready times (now - the field's deadline, before the wait) of the last kReadyWindow fields.
    static constexpr std::size_t kReadyWindow = 240;
    void adapt_present_offset(std::int64_t ready_ns);
    std::int64_t present_offset_ns_ = kPresentOffsetNs;
    std::vector<std::int64_t> ready_ns_;
    std::size_t ready_next_ = 0;

    sat::Machine& machine_;
    HostWindow& window_;
    gfx::Renderer& renderer_;
    HostAudio* audio_;
    host::FrameLog* log_;
    Options options_;
    SpriteLayer sprites_;
    Clock::time_point epoch_;
    host::FieldPacer pacer_{0};
    std::int64_t field_deadline_ns_ = -1;  // the deadline the current field started at
    std::int64_t last_return_ns_ = -1, last_wake_ns_ = -1;
    bool reported_ = false;
    std::string shot_dir_;
    std::vector<std::uint64_t> shot_at_;
    std::uint64_t shot_every_ = 0;
    int shots_written_ = 0;
    gfx::Image shot_;
};

// hornet compose <vdp2regs.bin> <vdp2.bin> <cram.bin> <out.ppm> [--vdp1 <vdp1.bin> | --fb <vdp1fb.bin> <N>]
//     [--no-offset] [--hw]
// Renders a VDP2 snapshot from files (port dumps, or oracle VRAM with port registers), with the sprite layer drawn
// from a VDP1 VRAM image if given, or taken from buffer N of an oracle framebuffer dump (trace.lua's vdp1fb_<O>.bin);
// --no-offset turns colour offset off (to see through a fade); --hw uses the hardware adapter instead of WARP.
// `args[0]` is "compose". Returns the exit code (2 = usage).
int compose(const std::vector<std::string>& args);

// hornet vdp1 <vdp1.bin> <out.bin> [--erase WORD]: draws a VDP1 VRAM image's command list into a framebuffer
// (512 x 256 words, written big-endian like the Saturn's) on WARP, to compare with the oracle's framebuffer dump
// (tools/oracle/vdp1cmp.py, vdp1batch.py). Returns the exit code (2 = usage).
int vdp1(const std::vector<std::string>& args);

}  // namespace spe::app
