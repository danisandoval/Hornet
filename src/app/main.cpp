// spe.exe: the kit's disc tools and boot check. Reads the owner's CHD at run time; nothing from the disc is built in.
//   spe info                 tracks (with the CD block's FAD ranges) and the data track's file count
//   spe ls                   ISO9660 files: lba, size, path
//   spe sha1 <file|track:N>  SHA-1 of a file, or of track N as raw .bin bytes
//   spe extract <file> <out> copy one file out of the image
//   spe boot                 load IP.BIN and the first program file as the BIOS does (src/sat/bios.h) and print
//                            the IP.BIN header: the game's identity, its first program and where it loads
// Every command takes --disc <path.chd>; otherwise SPE_DISC, otherwise the first .chd in local/ of the current
// folder or of a parent of the exe's folder.
//
//   hornet run --fields N [--out DIR] [--dump-at F[,F...]] [--dump-at-event SCENE+K[,...]]
//                            runs the ported game headless for N fields (always give N). --out gets scenes.tsv (each
//                            change of the scene word 0x0605ad10, as the oracle's run_trace.ps1 -Scene 0605ad10:4)
//                            and wramh_<field>.bin / wraml_<field>.bin at each dump field, or K fields after the
//                            first entry into scene SCENE (hex), for tools/oracle/ramdiff.py. The backup memories
//                            start from --saveram (default local/oracle/saveram/baseline.bin, the oracle's).
//                            --shot-every K writes frame_<field>.ppm every K fields, --shot-range A,B every field
//                            from A to B, --shot-at F[,F...] at those fields (and every dump field gets one, with the
//                            video memories for `compose`): the frames draw every VDP1 list from the start (the VDP1
//                            keeps pixels until it erases them; about 45 ms a list on WARP), or from field
//                            --vdp1-from F on (faster, pixels kept before F missing; exact from a field before a
//                            course init, which clears both buffers, e.g. 7340 for course 2's demo). The
//                            original-mode picture, VDP1 + VDP2 by the GPU renderer on WARP (app/presenter.h).
//                            tools/oracle/imgdiff.py compares a frame with the oracle's dump_/shot_<frame>.png.
//                            --watch A,B,... (hex addresses) writes DIR/watch.tsv: each field's longwords at the
//                            field's start (from --watch-from F on), with no frames drawn. --saveram-out FILE
//                            writes the backup memories at the end in the --saveram layout (BizHawk's SaveRAM), to
//                            compare with an oracle run's saveram.bin.
//                            --input FILE.inp plays an oracle input script (tools/oracle/inputs, app/input_script.h)
//                            on the pads: script frame = field + --input-offset K (default 0), or with --input-align
//                            ORACLE/scenes.tsv the oracle frame the same fields after the same scene entry (the n-th
//                            entry into a scene in the port pairs with the n-th in the oracle).
//   hornet compose <vdp2regs> <vdp2> <cram> <out.ppm> [--vdp1 f | --fb vdp1fb N] [--no-offset] [--hw]
//                            renders a VDP2 snapshot from files (port or oracle dumps; app/presenter.h); no disc
//   hornet vdp1 <vdp1.bin> <out.bin> [--erase WORD] [--local X,Y] [--sysclip X,Y] [--userclip X0,Y0,X1,Y1]
//                            draws a VDP1 command list into a framebuffer file (tools/oracle/vdp1cmp.py); no disc.
//                            --local/--sysclip/--userclip: the state the list starts from (the VDP1 keeps it from
//                            the lists before; `run`'s dumps write it to vdp1state_<field>.txt). compose --vdp1 too.
//   hornet sound --bank NAME --out FILE.wav [--seconds S] [--post HEX[@T]]... [--sweep BASE,FROM,TO,SECONDS[,START]]
//                            [--bare] [--dry] [--cdda TRACK]
//                            the sound driver (Titan) headless with a bank, posting command longs, into a WAV;
//                            --cdda plays a disc audio track into the chip's CD-DA inputs (snd_tool.cpp)
//   hornet play              the game in a window (Hornet D0004; from Stratos's `play`): the picture as the TV shows it
//                            (240 lines fill 4:3: a 224-line picture is N x 224 lines high with a border) in a window
//                            of N x 320 x 240 (--scale N, default 3, or the ini's [window] scale; --window WxH;
//                            --fullscreen), the original mode's (D0004; resolution = original, or --pixel-exact at
//                            the largest whole multiple of its own size that fits, square dots) or the enhanced one
//                            (D0005: drawn at the ini's resolution, sharp or as a CRT, with the beam simulation),
//                            60000/1001 fields a second, sound with CD-DA. Esc or closing the window quits.
//                            F1 or a pad's Back opens the settings menu (D0006; by itself on the first start played
//                            by hand); --settings-shot F writes its picture at field F (row --settings-row N) and ends.
//                            Keyboard (port 1): arrows = d-pad, Enter = Start, Z X C = A B C, A S D = X Y Z,
//                            Q W = L R. In Daytona's default control TYPE A: C accelerates, X brakes, Up / Down
//                            shift up / down, Left / Right steer, Q / W step the view in / out; menus: arrows,
//                            Enter / Z / C confirm, X goes back.
//                            Gamepad (ports 1 and 2): right trigger = accelerate (C), left trigger = brake (B),
//                            right / left shoulder = gear up / down (Up / Down), south = A, east = B, west / north =
//                            view in / out (L / R), d-pad, left stick = steer, Start; stick clicks = X / Y, Share = Z.
//                            The game's options (key assignment) can rearrange the Saturn buttons as on the Saturn.
//                            Settings: hornet.ini beside the exe (made with defaults when missing; src/host/settings.h;
//                            not used yet: geometry, draw distance, tick; --aspect, --hud, --renderer and
//                            --texture-filter set those keys for one run). Saves: hornet.sav
//                            beside hornet.ini (--save FILE), written at every save the game makes; missing, the game
//                            starts with an empty backup memory (or --saveram SEED, read only). The disc: --disc,
//                            SPE_DISC, the ini's [game] disc, a .chd beside the exe, the dev tree's local/
//                            (src/host/disc_locate.h). Checks: --fields N stops there; --input FILE.inp
//                            [--input-offset K] plays a script as `run` does (keyboard and pads unused); --out DIR
//                            with --shot-at / --shot-every writes the presented pictures as frame_<field>.ppm, the
//                            same files `run` writes (tests/test_play_pixels.cpp compares them); --warp presents
//                            with WARP (as `run` composes), --unpaced runs as fast as it can, --hidden opens no
//                            visible window, --mute plays no sound; --frame-log FILE: per-field timings as CSV.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <windows.h>

#include "app/autodrive.h"
#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/input_script.h"
#include "app/presenter.h"
#include "app/update_launch.h"
#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "cd/sha1.h"
#include "core/crash.h"
#include "host/atomic_file.h"
#include "host/disc_locate.h"
#include "host/frame_log.h"
#include "host/port_identity.h"
#include "host/settings.h"
#include "host/update_install.h"
#include "sat/bios.h"
#include "sat/devices.h"
#include "game/fine.h"
#include "game/game.h"
#include "game/lib.h"
#include "sat/machine.h"
#include "sat/snapshot.h"

namespace fs = std::filesystem;
using namespace spe::cd;

int sound(spe::cd::ChdDisc& disc, const spe::cd::Iso9660& iso, const std::vector<std::string>& args);  // snd_tool.cpp

namespace {

fs::path exe_dir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path();
}

// The first .chd (by name) in `dir`/local, or empty.
fs::path chd_in_local(const fs::path& dir) {
    std::error_code ec;
    const fs::path local = dir / "local";
    if (!fs::is_directory(local, ec)) return {};
    std::vector<fs::path> found;
    for (const auto& e : fs::directory_iterator(local, ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) return {};
    std::sort(found.begin(), found.end());
    return found.front();
}

std::string find_disc(const std::string& given) {
    if (!given.empty()) return given;
    if (const char* env = std::getenv("SPE_DISC"); env && *env) return env;
    if (fs::path p = chd_in_local(fs::current_path()); !p.empty()) return p.string();
    for (fs::path dir = exe_dir(); !dir.empty() && dir != dir.root_path(); dir = dir.parent_path())
        if (fs::path p = chd_in_local(dir); !p.empty()) return p.string();
    return {};
}

// The modern renderer's depth path and, for the fallback, what its fragment lists held (Stratos's).
void print_depth_stats(const char* who, const spe::gfx::DepthStats& d) {
    if (d.path != spe::gfx::kDepthFallback) {
        std::printf("%s: depth: rov\n", who);
        return;
    }
    std::printf("%s: depth: fallback; pictures %llu, fragments %llu (most in a picture %llu, buffer %llu), most in one "
                "pixel %llu, pixels sorted the slow way %llu, pictures over the buffer %llu\n",
                who, static_cast<unsigned long long>(d.pictures), static_cast<unsigned long long>(d.fragments),
                static_cast<unsigned long long>(d.max_fragments), static_cast<unsigned long long>(d.capacity),
                static_cast<unsigned long long>(d.max_per_pixel), static_cast<unsigned long long>(d.slow_pixels),
                static_cast<unsigned long long>(d.overflows));
}

int usage() {
    std::fputs("usage: hornet [--disc <path.chd>] [play] | info | ls | sha1 <file|track:N> | extract <file> <out> | boot\n"
               "       (no command: play; hornet help prints this)\n"
               "       hornet run --fields N [--out DIR] [--saveram FILE] [--dump-at F,...] [--dump-at-event SCENE+K,...]\n"
               "                  [--shot-every K] [--shot-range A,B] [--shot-at F,...] [--vdp1-from F]\n"
               "                  [--input FILE.inp [--input-offset K | --input-align ORACLE/scenes.tsv]]\n"
               "                  [--watch ADDR,... [--watch-from F]] [--saveram-out FILE]\n"
               "                  [--tick original | 60 | full-step] [--dump-at-pass N,...]\n"
               "                  [--tripletest F [--tripletest-every K] [--tripletest-scene S]\n"
               "                   [--tripletest-mode thirds | zero | original]] [--trap-write LO[-HI][@FIELD]]\n"
               "                  [--autodrive 1 | key=value,...] [--laps 1] [--pacetest F [--pacetest-ticks K]\n"
               "                   [--pacetest-pad HEX[@N]] [--pacetest-resume start]]\n"
               "                  [--hold ADDR=VALUE,...] [--press F[-G]=HEX,...] [--tick-from F] [--tick-now F]\n"
               "       hornet play [--settings FILE] [--scale N | --window WxH] [--fullscreen | --windowed] [--pixel-exact]\n"
               "                   [--save FILE] [--saveram SEED] [--fields N] [--frame-log FILE]\n"
               "                   [--input FILE.inp [--input-offset K | --input-align ORACLE/scenes.tsv]]\n"
               "                   [--hold ADDR=VALUE,...] [--tick-from F] [--tick-now F]\n"
               "                   [--out DIR --shot-at F,... | --shot-every K]\n"
               "                   [--warp] [--unpaced] [--hidden] [--mute]\n"
               "                   [--aspect W:H|fill] [--hud race|fixed|stretch] [--renderer modern|saturn]\n"
               "                   [--texture-filter nearest|bilinear|anisotropic] [--draw-distance full|game]\n"
               "                   [--tick original|60] [--steering digital|analog]\n"
               "                   [--settings-shot F [--settings-row N] [--settings-shot-out FILE.ppm]]\n"
               "       hornet compose <vdp2regs> <vdp2> <cram> <out.ppm> [--vdp1 FILE | --fb VDP1FB N] [--no-offset] [--hw]\n"
               "       hornet vdp1 <vdp1.bin> <out.bin> [--erase WORD] [--local X,Y] [--sysclip X,Y]"
               " [--userclip X0,Y0,X1,Y1]\n"
               "       (compose --vdp1 takes --local, --sysclip, --userclip too)\n"
               "       hornet default-settings <out.ini>\n"
               "       hornet sound --bank NAME --out FILE.wav [--seconds S] [--post HEX[@T]]... "
               "[--sweep BASE,FROM,TO,SECONDS[,START]] [--bare] [--dry] [--cdda TRACK]\n",
               stderr);
    return 2;
}

// Started by a double click on the exe (no arguments, a console of its own): the console is released so no black window
// sits behind the game, and errors are said in a message box (as Stratos's 1.0). From a shell or Play.bat the console
// is shared and stays.
bool g_message_boxes = false;

bool console_is_own() {
    DWORD ids[2];
    return GetConsoleProcessList(ids, 2) <= 1;
}

int fail(const std::string& msg) {
    std::fprintf(stderr, "hornet: %s\n", msg.c_str());
    if (g_message_boxes) MessageBoxA(nullptr, msg.c_str(), spe::host::kPortName, MB_OK | MB_ICONERROR);
    return 1;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::size_t start = 0;
    for (;;) {
        const std::size_t p = s.find(sep, start);
        out.push_back(s.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (p == std::string::npos) return out;
        start = p + 1;
    }
}

void write_file(const fs::path& path, const std::uint8_t* data, std::size_t size) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data), std::streamsize(size));
}

// The scene word (D0002): the port's and the oracle's event key.
constexpr std::uint32_t kSceneWord = 0x0605ad10;

// run --tripletest F (D0007 step 2): from field F, at a frame point of the race (or --tripletest-scene 3, the
// attract's) every --tripletest-every passes, one full step (the one-field loop, every rate helper the identity)
// against three thirds (tick 60) from the same snapshot, the pads held; the race objects (0x06078900, 0x268 bytes
// each, the player's from 0x0607e944) compared word by word: |thirds - full| / |full - start|, near 0 for a word whose
// per-tick sites are converted, about 2 for one still in 20 Hz units (three whole steps for one). And all of work RAM
// high by halfwords: a halfword the thirds moved by exactly three times the full step's move is a per-tick site not
// converted yet (a counter, a clock). --tripletest-mode zero runs the full step in both (the tool's own zero test:
// every word equal); original runs one original tick (three fields) against the full step (D0007 check 2: work RAM
// equal but for the frame wait's own words).
// --tick-now F (a measuring aid, `run` and `play`): at the first frame point of the race (scene 0x11) at or after field
// F the rate becomes 60 at once, mid-race, as the triple and pace tests switch it (the point's frame end makes the next
// step sub-step 0), so a recording driven at the original rate hands over the race itself (the pit road, the goal) to
// the one-field loop. `from` is cleared once taken.
void tick_now(spe::sat::Machine& m, std::uint64_t& from) {
    if (from == 0 || m.field < from || !spe::game::at_frame_point(m) || m.mem.r32(0x0607ebc0) != 0x11) return;
    m.rate.tick = 60;
    m.rate.full_step = false;
    m.rate.one_field = true;
    m.rate.sub = 2;
    from = 0;
    std::printf("tick-now: 60 from field %llu\n", (unsigned long long)m.field);
}

struct TripleTest {
    static constexpr std::uint32_t kObjects = 0x06078900, kObjectSize = 0x268, kWords = kObjectSize / 4;
    static constexpr std::int64_t kMinChange = 64;
    enum class Mode { thirds, zero, original } mode = Mode::thirds;
    bool on = false;
    std::uint64_t from = 0;
    std::uint32_t every = 7, scene = 0x11;
    int phase = 0;
    std::uint32_t start_pass = 0, last_pass = 0;
    std::shared_ptr<const spe::sat::Snapshot> snap;
    std::uint32_t player = 0;
    std::vector<std::uint32_t> objects;  // the objects in use at the point (the player's first)
    std::vector<std::array<std::int32_t, kWords>> start, full;
    std::vector<std::uint8_t> ram_start, ram_full;
    std::vector<std::uint32_t> ram_hits;  // per halfword of work RAM high: points flagged
    struct Stats {
        std::vector<std::vector<float>> ratios = std::vector<std::vector<float>>(kWords);
        std::vector<std::int64_t> max_abs = std::vector<std::int64_t>(kWords);
    } player_stats, cpu_stats;
    std::uint64_t points = 0, unequal_zero = 0;

    bool equal_mode() const { return mode != Mode::thirds; }
    // The rate of each phase: 1 the reference (the full step, or the original tick), 2 the one compared.
    void set_rate(spe::sat::Machine& m, int which) const {
        const bool original = which == 1 && mode == Mode::original;
        m.rate.one_field = !original;
        m.rate.full_step = which == 1 || mode != Mode::thirds;
        m.rate.sub = 2;  // (the point's frame ends next: its end_step makes the first step sub-step 0)
    }
    // The pass at which the phase's steps are done: one tick (three thirds).
    std::uint32_t end_pass(int which) const { return start_pass + (which == 2 && mode == Mode::thirds ? 3 : 1); }
    void sweep(const std::vector<std::uint8_t>& now) {
        if (ram_hits.empty()) ram_hits.assign(now.size() / 2, 0);
        for (std::size_t i = 0; i + 1 < now.size(); i += 2) {
            const auto half = [&](const std::vector<std::uint8_t>& r) { return std::int16_t((r[i] << 8) | r[i + 1]); };
            const std::int16_t s = half(ram_start), f = half(ram_full), t = half(now);
            if (equal_mode() ? t != f : f != s && std::int16_t(t - s) == std::int16_t(3 * (f - s))) ++ram_hits[i / 2];
        }
    }

    static std::array<std::int32_t, kWords> read(spe::sat::Machine& m, std::uint32_t obj) {
        std::array<std::int32_t, kWords> w{};
        for (std::uint32_t i = 0; i < kWords; ++i) w[i] = std::int32_t(m.mem.r32(obj + 4 * i));
        return w;
    }
    void begin(spe::sat::Machine& m) {
        player = m.mem.r32(0x0607e944);
        objects.clear();
        objects.push_back(player);
        const std::uint32_t count = std::min<std::uint32_t>(m.mem.r32(0x0607ea98), 40);
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t obj = kObjects + i * kObjectSize;
            if (obj != player && (m.mem.r32(obj) & 0x00e00000) != 0) objects.push_back(obj);
        }
        start.clear();
        for (std::uint32_t obj : objects) start.push_back(read(m, obj));
    }
    void compare(spe::sat::Machine& m) {
        ++points;
        for (std::size_t k = 0; k < objects.size(); ++k) {
            const auto now = read(m, objects[k]);
            Stats& s = k == 0 ? player_stats : cpu_stats;
            for (std::uint32_t w = 0; w < kWords; ++w) {
                const std::int64_t d = std::int64_t(now[w]) - full[k][w];
                if (equal_mode() && d != 0) ++unequal_zero;
                s.max_abs[w] = std::max(s.max_abs[w], d < 0 ? -d : d);
                const std::int64_t change = std::int64_t(full[k][w]) - start[k][w];
                if ((change < 0 ? -change : change) >= kMinChange)
                    s.ratios[w].push_back(float(double(d < 0 ? -d : d) / double(change < 0 ? -change : change)));
            }
        }
    }
    void report(const fs::path& out) const {
        std::ofstream tsv(out / "tripletest.tsv");
        tsv << "set\toffset\tpoints\tmedian\tp90\tmax_abs\n";
        for (int set = 0; set < 2; ++set) {
            const Stats& s = set == 0 ? player_stats : cpu_stats;
            std::vector<std::pair<float, std::uint32_t>> worst;
            for (std::uint32_t w = 0; w < kWords; ++w) {
                std::vector<float> r = s.ratios[w];
                if (r.empty()) continue;
                std::sort(r.begin(), r.end());
                const float median = r[r.size() / 2], p90 = r[std::min(r.size() - 1, r.size() * 9 / 10)];
                tsv << (set == 0 ? "player" : "cpu") << "\t+0x" << std::hex << w * 4 << std::dec << '\t' << r.size()
                    << '\t' << median << '\t' << p90 << '\t' << s.max_abs[w] << '\n';
                worst.push_back({median, w});
            }
            std::sort(worst.rbegin(), worst.rend());
            std::printf("tripletest: %s words moved by a step, by median |thirds - full| / |full - start| (largest):",
                        set == 0 ? "player" : "cpu cars");
            for (std::size_t i = 0; i < worst.size() && i < 16; ++i)
                std::printf(" +0x%03x %.2f", worst[i].second * 4, worst[i].first);
            std::printf("\n");
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> flagged;
        for (std::size_t h = 0; h < ram_hits.size(); ++h)
            if (ram_hits[h] != 0) flagged.push_back({ram_hits[h], std::uint32_t(0x06000000 + h * 2)});
        std::sort(flagged.rbegin(), flagged.rend());
        std::ofstream ram(out / "tripletest_ram.tsv");
        ram << "address\tpoints\n";
        for (const auto& [n, a] : flagged) ram << std::hex << a << std::dec << '\t' << n << '\n';
        std::printf("tripletest: %zu work RAM halfwords %s (most points first):", flagged.size(),
                    equal_mode() ? "differ" : "moved 3x the full step");
        for (std::size_t i = 0; i < flagged.size() && i < 24; ++i)
            std::printf(" %08x:%u", flagged[i].second, flagged[i].first);
        std::printf("\ntripletest: %llu points%s\n", (unsigned long long)points,
                    equal_mode() ? (unequal_zero ? " (objects: words DIFFER)" : " (objects: every word equal)") : "");
    }
};

// The paired pace test (run --pacetest F, D0007 step 6): from a snapshot at a race frame point, `ticks` ticks at the
// original rate with the driver live (--autodrive; its pads recorded field by field), then from the same snapshot the
// same ticks in thirds with those pads on the same fields (input in real time, as a player's; the lap clock changes
// mid-tick, so it is no key); the run goes on from the original's end. One row a
// window (pacetest.tsv): the player's start, both ends (x +0x10, z +0x18, speed +0xc) and the fields each spent in
// wall contact (a probe's 0x80 bit, +0x120..+0x12c); pace = the thirds' advance along the original's / the original's.
struct PaceTest {
    bool on = false;
    std::uint64_t from = 0;
    std::uint32_t ticks = 60, scene = 0x11;
    int phase = 0;  // 0 idle, 1 the original window, 2 the thirds
    std::uint32_t start_pass = 0, last_pass = 0;
    std::shared_ptr<const spe::sat::Snapshot> s0, s1;
    std::map<std::uint32_t, std::uint16_t> pads;  // fields into the window -> pad of port 1
    std::uint16_t last_pad = 0;
    struct Pose {
        double x = 0, z = 0, speed = 0;
        std::int32_t heading = 0;  // +0x30
        std::uint32_t section = 0, walls = 0, sub_walls = 0;
    } start, a, b;
    // --pacetest-pad HEX[@N]: both windows hold this pad instead of the driver's (a step response: C + Left is 4200),
    // from N fields into the window (none before: the input lag).
    bool fixed = false;
    std::uint16_t fixed_pad = 0;
    std::uint32_t fixed_from = 0;
    std::uint32_t walls = 0;
    std::uint64_t start_field = 0;
    FILE* tsv = nullptr;
    std::uint64_t windows = 0;

    static Pose pose(spe::sat::Machine& m) {
        const std::uint32_t obj = m.mem.r32(0x0607e944);
        Pose p;
        p.x = std::int32_t(m.mem.r32(obj + 0x10));
        p.z = std::int32_t(m.mem.r32(obj + 0x18));
        p.speed = std::int32_t(m.mem.r32(obj + 0xc));
        p.section = m.mem.r32(obj + 0x1ec);
        p.heading = std::int32_t(m.mem.r32(obj + 0x30));
        return p;
    }
    static bool wall(spe::sat::Machine& m) {
        const std::uint32_t obj = m.mem.r32(0x0607e944);
        return ((m.mem.r32(obj + 0x120) | m.mem.r32(obj + 0x124) | m.mem.r32(obj + 0x128) | m.mem.r32(obj + 0x12c)) &
                0x80) != 0;
    }
    // --pacetest-trace N[:OFF,OFF,...]: the player's words (hex offsets) at every frame point of the first N windows
    // (pacetest_trace.tsv: window, phase, passes into it, field, pad, the words).
    std::uint64_t trace = 0;
    std::vector<std::uint32_t> trace_words{0x0c, 0xfc, 0x10, 0x18, 0x28};
    FILE* trace_file = nullptr;
    bool zero = false;  // --pacetest-zero 1: the second window at the original rate too (the control: pace 1 exactly)
    // --pacetest-resume start: after a window the run goes on from its start (the driver's own pads for `ticks` ticks,
    // then the next window), not from the original's end: a held pad's slide or wall does not carry into the next
    // window's start.
    bool resume_start = false;
    std::uint32_t end_pass() const { return start_pass + (phase == 2 && !zero ? 3 * ticks : ticks); }
    void row() {
        const double ax = a.x - start.x, az = a.z - start.z, bx = b.x - start.x, bz = b.z - start.z;
        const double da = std::sqrt(ax * ax + az * az);
        const double along = da > 0 ? (bx * ax + bz * az) / da : 0, across = da > 0 ? (bz * ax - bx * az) / da : 0;
        std::fprintf(tsv, "%llu\t%u\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.6f\t%.0f\t%u\t%u\t%d\t%d\n",
                     (unsigned long long)start_field, start.section, start.speed, da, along, a.speed, b.speed,
                     da > 0 ? along / da : 0.0, across, a.walls, b.walls, int(std::int16_t(a.heading - start.heading)),
                     int(std::int16_t(b.heading - start.heading)));
        std::fflush(tsv);
        ++windows;
    }
};

int run(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args) {
    std::uint64_t fields = 0;
    fs::path out;
    std::vector<std::uint64_t> dump_at;
    struct EventDump {
        std::uint32_t scene;
        std::uint64_t after;
        bool armed = false;
    };
    std::vector<EventDump> event_dumps;
    std::vector<std::uint32_t> dump_at_pass;  // --dump-at-pass N,... (0x0607ebc8)
    TripleTest triple;                        // --tripletest F (D0007 step 2)
    PaceTest pace;                            // --pacetest F (D0007 step 6)
    // --trap-write LO-HI[@FIELD] (debug): the distinct stacks writing into [LO, HI) from FIELD on, with counts.
    std::uint32_t trap_lo = 0, trap_hi = 0;
    std::uint64_t trap_from = 0;
    std::map<std::string, std::uint64_t> trap_stacks;
    std::optional<spe::app::AutoDrive> drive;  // --autodrive [TUNING] (D0007 step 6)
    // --hold ADDR=VALUE,... (hex longwords; a measuring aid): written at every race field (scene 0x11), e.g. the time
    // left 0x0607eaac, so a slow driver reaches the goal and the screens after it.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> hold;
    // --tick-from F (a measuring aid, D0007 step 11): the rate becomes 60 at field F, taken by the next scene that
    // starts (so a recording driven at the original rate reaches a scene, the pit stop, that then runs at 60).
    std::uint64_t tick_from = 0;
    std::uint64_t tick_now_from = 0;  // --tick-now F (tick_now)
    // --press F[-G]=HEX,... (a measuring aid): pad 0 is HEX on fields F to G, over the script and the driver.
    struct Press {
        std::uint64_t from, to;
        std::uint16_t pad;
    };
    std::vector<Press> press;
    bool want_laps = false;                    // --laps: laps.tsv (field, car slot, lap, +0x220); lap times are field deltas
    FILE* laps_file = nullptr;
    FILE* drive_log = nullptr;  // with --laps and --autodrive: autodrive.tsv
    std::array<std::uint32_t, 40> lap_seen{};
    // The backup memories start from the oracle's pinned save RAM (CLAUDE.md), as every oracle run does.
    std::string saveram = "local/oracle/saveram/baseline.bin";
    std::string saveram_out;  // --saveram-out FILE: the backup memories at the end, in the same layout
    std::uint64_t shot_every = 0, shot_from = 0, shot_to = 0;  // --shot-every K, --shot-range A,B
    std::vector<std::uint64_t> shot_at;                         // --shot-at F1,F2,...
    std::uint64_t vdp1_from = 0;                                // --vdp1-from F
    std::vector<std::uint32_t> watch;                           // --watch A1,A2 (hex): longwords per field, watch.tsv
    std::uint64_t watch_from = 0;                               // --watch-from F
    spe::app::InputScript input;                                // --input FILE.inp
    std::int64_t input_offset = 0;                              // --input-offset K
    spe::app::EventClock align;                                 // --input-align ORACLE/scenes.tsv
    for (std::size_t i = 1; i + 1 < args.size(); i += 2) {
        const std::string& k = args[i];
        const std::string& v = args[i + 1];
        if (k == "--fields") fields = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--input") {
            if (std::string error; !spe::app::load_input_script(v, input, error)) return fail(error);
        } else if (k == "--input-offset") input_offset = std::strtoll(v.c_str(), nullptr, 10);
        else if (k == "--input-align") {
            if (std::string error; !align.load(v, error)) return fail(error);
        }
        else if (k == "--out") out = v;
        else if (k == "--saveram") saveram = v;
        else if (k == "--saveram-out") saveram_out = v;
        else if (k == "--shot-every") shot_every = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--shot-range") {
            const std::vector<std::string> ab = split(v, ',');
            if (ab.size() != 2) return usage();
            shot_from = std::strtoull(ab[0].c_str(), nullptr, 10);
            shot_to = std::strtoull(ab[1].c_str(), nullptr, 10);
        }
        else if (k == "--dump-at")
            for (const std::string& f : split(v, ',')) dump_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        else if (k == "--tripletest") triple.on = true, triple.from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--pacetest") pace.on = true, pace.from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--pacetest-ticks") pace.ticks = std::uint32_t(std::max(1, std::atoi(v.c_str())));
        else if (k == "--pacetest-zero") pace.zero = v == "1";
        else if (k == "--pacetest-resume") pace.resume_start = v == "start";
        else if (k == "--pacetest-pad") {
            pace.fixed = true, pace.fixed_pad = std::uint16_t(std::strtoul(v.c_str(), nullptr, 16));
            const std::size_t at = v.find('@');
            if (at != std::string::npos) pace.fixed_from = std::uint32_t(std::strtoul(v.c_str() + at + 1, nullptr, 10));
        }
        else if (k == "--pacetest-trace") {
            pace.trace = std::strtoull(v.c_str(), nullptr, 10);
            const std::size_t colon = v.find(':');
            if (colon != std::string::npos) {
                pace.trace_words.clear();
                for (const std::string& a : split(v.substr(colon + 1), ','))
                    pace.trace_words.push_back(std::uint32_t(std::strtoul(a.c_str(), nullptr, 16)));
            }
        }
        else if (k == "--tripletest-every")triple.every = std::uint32_t(std::max(1, std::atoi(v.c_str())));
        else if (k == "--tripletest-scene") triple.scene = std::uint32_t(std::strtoul(v.c_str(), nullptr, 16));
        else if (k == "--autodrive") {
            spe::app::AutoDriveTuning tuning;
            std::string error;
            if (v != "1" && !spe::app::AutoDrive::parse_tuning(v, tuning, error)) return fail(error);
            drive.emplace(tuning);
        } else if (k == "--laps") want_laps = v == "1";
        else if (k == "--press")
            for (const std::string& a : split(v, ',')) {
                const std::size_t eq = a.find('=');
                if (eq == std::string::npos) return fail("run: --press takes F[-G]=HEX,...");
                char* end = nullptr;
                Press p{};
                p.from = p.to = std::strtoull(a.c_str(), &end, 10);
                if (*end == '-') p.to = std::strtoull(end + 1, nullptr, 10);
                p.pad = std::uint16_t(std::strtoul(a.c_str() + eq + 1, nullptr, 16));
                press.push_back(p);
            }
        else if (k == "--tick-from")
            tick_from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--tick-now")
            tick_now_from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--hold")
            for (const std::string& a : split(v, ',')) {
                const std::size_t eq = a.find('=');
                if (eq == std::string::npos) return fail("run: --hold takes ADDR=VALUE,...");
                hold.push_back({std::uint32_t(std::strtoul(a.c_str(), nullptr, 16)),
                                std::uint32_t(std::strtoul(a.c_str() + eq + 1, nullptr, 16))});
            }
        else if (k == "--trap-write") {
            trap_lo = std::uint32_t(std::strtoul(v.c_str(), nullptr, 16));
            const auto dash = v.find('-'), at = v.find('@');
            trap_hi = dash == std::string::npos ? trap_lo + 1 : std::uint32_t(std::strtoul(v.c_str() + dash + 1, nullptr, 16));
            if (at != std::string::npos) trap_from = std::strtoull(v.c_str() + at + 1, nullptr, 10);
        } else if (k == "--tripletest-mode")
            triple.mode = v == "zero" ? TripleTest::Mode::zero
                          : v == "original" ? TripleTest::Mode::original
                                            : TripleTest::Mode::thirds;
        else if (k == "--dump-at-pass")
            for (const std::string& f : split(v, ',')) dump_at_pass.push_back(std::uint32_t(std::strtoul(f.c_str(), nullptr, 10)));
        else if (k == "--shot-at")
            for (const std::string& f : split(v, ',')) shot_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        else if (k == "--vdp1-from") vdp1_from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--watch")
            for (const std::string& a : split(v, ',')) watch.push_back(std::uint32_t(std::strtoul(a.c_str(), nullptr, 16)));
        else if (k == "--watch-from") watch_from = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--fine") spe::game::fine::set_enabled(v == "1");  // the enhanced draw's exact angles (fine.h)
        else if (k == "--tick") {
            // The logic rate (D0005 step 6): `original` (the oracle's; the default) or 60, or `full-step` (debug,
            // D0007 check 2: the one-field loop with every rate helper the identity, so the game's state at each
            // tick equals the original's).
            int tick = 30;
            if (v == "full-step") spe::sat::machine().rate.full_step = true;
            else if (spe::host::parse_tick(v, tick)) spe::sat::machine().rate.tick = std::uint8_t(tick);
            else return usage();
        } else if (k == "--dump-at-event")
            for (const std::string& e : split(v, ',')) {
                const std::size_t plus = e.find('+');
                event_dumps.push_back({std::uint32_t(std::strtoul(e.substr(0, plus).c_str(), nullptr, 16)),
                                       plus == std::string::npos ? 0 : std::strtoull(e.c_str() + plus + 1, nullptr, 10)});
            }
        else return usage();
    }
    if (args.size() % 2 == 0 || fields == 0) return usage();
    if ((shot_every || shot_to || !shot_at.empty()) && out.empty())
        return fail("run: --shot-every, --shot-range and --shot-at need --out");
    spe::app::FieldShots shots(out.string());
    if (std::string error; !spe::game::bup_load_image(saveram, error)) return fail(error);
    spe::sat::Machine& m = spe::sat::machine();
    m.stop_at_field = fields;
    // Frames show the pixels the VDP1 kept from earlier lists: every list is drawn, from the start or from field
    // --vdp1-from on (faster; the first list after it into each buffer then starts from the erase word; kit fix
    // 2026-12-10, sat::Vdp1Device).
    const bool frames = shot_every || shot_to || !shot_at.empty() || !dump_at.empty() || !event_dumps.empty();
    bool rasterizing = false;
    if (frames && vdp1_from == 0) shots.attach(m), rasterizing = true;
    std::FILE* scenes = nullptr;
    if (!out.empty()) {
        fs::create_directories(out);
        scenes = std::fopen((out / "scenes.tsv").string().c_str(), "w");
        if (!scenes) return fail("cannot write " + (out / "scenes.tsv").string());
        std::fputs("frame\told\tnew\n", scenes);
    }
    std::FILE* watch_file = nullptr;
    if (!watch.empty()) {
        if (out.empty()) return fail("run: --watch needs --out");
        watch_file = std::fopen((out / "watch.tsv").string().c_str(), "w");
        if (!watch_file) return fail("cannot write " + (out / "watch.tsv").string());
    }
    bool have_scene = false;
    std::uint32_t last_scene = 0;
    std::uint32_t last_pass = 0;
    if (triple.on && out.empty()) return fail("run: --tripletest needs --out");
    if (pace.on) {
        if (out.empty() || !drive || triple.on) return fail("run: --pacetest needs --out and --autodrive, not --tripletest");
        fs::create_directories(out);
        pace.tsv = std::fopen((out / "pacetest.tsv").string().c_str(), "w");
        if (!pace.tsv) return fail("run: cannot write pacetest.tsv");
        std::fprintf(pace.tsv, "field\tsection\tspeed0\tdist\talong\tspeed_orig\tspeed_60\tpace\tacross\twalls_orig\twalls_60\tturn_orig\tturn_60\n");
        if (pace.trace) {
            pace.trace_file = std::fopen((out / "pacetest_trace.tsv").string().c_str(), "w");
            if (!pace.trace_file) return fail("run: cannot write pacetest_trace.tsv");
        }
    }
    if (want_laps) {
        if (out.empty()) return fail("run: --laps needs --out");
        fs::create_directories(out);
        laps_file = std::fopen((out / "laps.tsv").string().c_str(), "w");
        if (!laps_file) return fail("run: cannot write laps.tsv");
        std::fprintf(laps_file, "field\tcar\tlap\tw220\n");
        if (drive) {
            drive_log = std::fopen((out / "autodrive.tsv").string().c_str(), "w");
            if (drive_log) {
                std::fprintf(drive_log, "clock\tlap\tsection\tspeed\terr\tbend\twall\tspin\tlane\tcars\tpad\n");
                drive->log_to(drive_log);
            }
        }
    }
    if (trap_hi > trap_lo) {
        m.mem.on_trap = [&](std::uint32_t a, int size) {
            if (m.field < trap_from) return;
            char head[32];
            std::snprintf(head, sizeof head, "%08x/%d: ", a & 0x0fffffffu, size);
            ++trap_stacks[head + spe::core::stack_names(3, 6)];
        };
        m.mem.trap_lo = trap_lo;
        m.mem.trap_hi = trap_hi;
    }
    // The triple test's phases (TripleTest): the restore sets the rate for the next one.
    m.on_restore = [&](spe::sat::Machine& mm) {
        if (pace.on) {
            mm.rate.full_step = false;
            mm.rate.one_field = pace.phase == 2 && !pace.zero;
            if (mm.rate.one_field) mm.rate.sub = 2;  // (as the triple test: the point's frame end makes sub-step 0)
            // A restore resumes after the snapshot's own field callback: set the pad that field had.
            std::uint16_t pad = mm.pad[0];
            if (pace.phase == 2) pad = pace.last_pad = pace.pads.count(0) ? pace.pads[0] : pad;
            else drive->decide(mm.mem, pad);
            mm.pad[0] = pad;
            return;
        }
        if (!triple.on) return;
        if (triple.phase == 2) triple.set_rate(mm, 2);
        else mm.rate.full_step = false;  // back to the original run (the snapshot's own loop state)
    };
    m.on_field = [&](spe::sat::Machine& mm) {
        if (triple.on && triple.phase != 0) {
            // A phase ends at the first field of the frame wait of the pass its tick ends at.
            // (Passes by the host's count: the game's 0x0607ebc8 counts ticks at 60.)
            if (!spe::game::at_frame_point(mm) || mm.rate.passes < triple.end_pass(triple.phase)) return;
            if (triple.phase == 1) {
                triple.full.clear();
                for (std::uint32_t obj : triple.objects) triple.full.push_back(TripleTest::read(mm, obj));
                triple.ram_full = mm.mem.wram_h;
                triple.phase = 2;
                throw spe::sat::RestoreRun{triple.snap};
            }
            triple.compare(mm);
            triple.sweep(mm.mem.wram_h);
            triple.phase = 0;
            triple.last_pass = mm.rate.passes;
            throw spe::sat::RestoreRun{triple.snap};
        }
        if (pace.on && pace.phase != 0) {
            const bool point = spe::game::at_frame_point(mm), in_race = mm.mem.r32(0x0607ebc0) == pace.scene;
            if (point && (mm.rate.passes >= pace.end_pass() || !in_race)) {
                if (pace.phase == 1) {
                    pace.a = PaceTest::pose(mm);
                    pace.a.walls = pace.walls;
                    pace.s1 = std::make_shared<const spe::sat::Snapshot>(spe::sat::save_snapshot(mm));
                    pace.last_pass = mm.rate.passes - pace.ticks;  // (the next window starts here)
                    pace.walls = 0;
                    pace.phase = 2;
                    throw spe::sat::RestoreRun{pace.s0};
                }
                pace.b = PaceTest::pose(mm);
                pace.b.walls = pace.walls;
                if (in_race) pace.row();
                pace.phase = 0;
                if (pace.resume_start) {
                    pace.last_pass = pace.start_pass;
                    throw spe::sat::RestoreRun{pace.s0};
                }
                throw spe::sat::RestoreRun{pace.s1};
            }
            if (PaceTest::wall(mm)) ++pace.walls;
            if (pace.phase == 2) {  // the original window's pads, field for field (the same input in real time)
                const auto it = pace.pads.find(std::uint32_t(mm.field - pace.start_field));
                if (it != pace.pads.end()) pace.last_pad = it->second;
                mm.pad[0] = pace.last_pad;
            }
            if (pace.trace && point && pace.windows < pace.trace) {
                const std::uint32_t obj = mm.mem.r32(0x0607e944);
                std::fprintf(pace.trace_file, "%llu\t%d\t%u\t%llu\t%04x", (unsigned long long)pace.windows, pace.phase,
                             mm.rate.passes - pace.start_pass, (unsigned long long)mm.field, mm.pad[0]);
                for (std::uint32_t off : pace.trace_words)
                    std::fprintf(pace.trace_file, "\t%d", std::int32_t(mm.mem.r32(obj + off)));
                std::fprintf(pace.trace_file, "\tsub%d\n", int(mm.rate.sub));  // (the rate's next sub-step)
            }
            if (pace.phase == 2) return;
        }
        if (pace.on && pace.phase == 0 && mm.field >= pace.from && spe::game::at_frame_point(mm) &&
            mm.mem.r32(0x0607ebc0) == pace.scene && mm.rate.passes - pace.last_pass >= pace.ticks) {
            pace.s0 = std::make_shared<const spe::sat::Snapshot>(spe::sat::save_snapshot(mm));
            pace.start = PaceTest::pose(mm);
            pace.start_field = mm.field;
            pace.start_pass = pace.last_pass = mm.rate.passes;
            pace.pads.clear();
            pace.last_pad = mm.pad[0];
            pace.walls = 0;
            pace.phase = 1;
        }
        if (triple.on && mm.field >= triple.from && spe::game::at_frame_point(mm) &&
            mm.mem.r32(0x0607ebc0) == triple.scene && mm.rate.passes - triple.last_pass >= triple.every) {
            triple.snap = std::make_shared<const spe::sat::Snapshot>(spe::sat::save_snapshot(mm));
            triple.begin(mm);
            triple.ram_start = mm.mem.wram_h;
            triple.start_pass = triple.last_pass = mm.rate.passes;
            triple.set_rate(mm, 1);
            triple.phase = 1;
            return;
        }
        if (watch_file && mm.field >= watch_from) {
            std::fprintf(watch_file, "%llu", (unsigned long long)mm.field);
            for (std::uint32_t a : watch) std::fprintf(watch_file, "\t%08x", mm.mem.r32(a));
            std::fputc('\n', watch_file);
            std::fflush(watch_file);
        }
        if (frames && !rasterizing && mm.field + 1 >= vdp1_from) shots.attach(mm), rasterizing = true;
        const std::uint32_t scene = mm.mem.r32(kSceneWord);
        if (!have_scene || scene != last_scene) {
            if (scenes) {
                if (have_scene) std::fprintf(scenes, "%llu\t%08x\t%08x\n", (unsigned long long)mm.field, last_scene, scene);
                else std::fprintf(scenes, "%llu\t-\t%08x\n", (unsigned long long)mm.field, scene);
                std::fflush(scenes);
            }
            for (EventDump& e : event_dumps)
                if (!e.armed && scene == e.scene) {
                    e.armed = true;
                    dump_at.push_back(mm.field + e.after);
                }
            have_scene = true;
            last_scene = scene;
            if (align.loaded()) {
                char key[16];
                std::snprintf(key, sizeof key, "%08x", scene);
                align.port_state(key, mm.field);
            }
        }
        // Pads for the field about to run, from the script's oracle frame. Stratos plays an oracle script one field
        // later in races (InputScript::race_lag); Daytona's race pads are not measured yet, so no lag is applied.
        if (!input.frames.empty()) {
            const std::int64_t frame =
                align.loaded() ? align.oracle_frame(mm.field) : std::int64_t(mm.field) + input_offset;
            input.apply(frame, mm);
        }
        if (!hold.empty() && mm.mem.r32(kSceneWord) == 0x11)
            for (const auto& [a, value] : hold) mm.mem.w32(a, value);
        if (tick_from != 0 && mm.field == tick_from) mm.rate.tick = 60;
        tick_now(mm, tick_now_from);
        // --autodrive: the race's pads from the driver (app/autodrive.h); the script's elsewhere.
        auto pressed = [&] {
            for (const Press& p : press)
                if (mm.field >= p.from && mm.field <= p.to) mm.pad[0] = p.pad;
        };
        if (!drive) pressed();
        if (drive) {
            std::uint16_t pad = 0;
            if (drive->decide(mm.mem, pad)) mm.pad[0] = pad;
            pressed();
            if (pace.phase == 1 && pace.fixed)
                mm.pad[0] = mm.field - pace.start_field >= pace.fixed_from ? pace.fixed_pad : std::uint16_t(0);
            if (pace.phase == 1) pace.pads[std::uint32_t(mm.field - pace.start_field)] = mm.pad[0];
        }
        // --laps: every car's completed laps (+0x21c counts them). A lap's time is the field delta: +0x220 is the
        // player's lap clock in hundredths of a second, and something else for the computer cars.
        if (laps_file && mm.mem.r32(kSceneWord) == 0x11) {
            const std::uint32_t count = std::min<std::uint32_t>(mm.mem.r32(0x0607ea98), 40);
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint32_t obj = 0x06078900 + i * 0x268, lap = mm.mem.r32(obj + 0x21c);
                if (lap != lap_seen[i] && lap != 0)
                    std::fprintf(laps_file, "%llu\t%u\t%u\t%d\n", (unsigned long long)mm.field, i, lap,
                                 std::int32_t(mm.mem.r32(obj + 0x220)));
                lap_seen[i] = lap;
            }
        }
        // --dump-at-pass N: the first field at which the main loop's pass counter (0x0607ebc8) reads N, so runs at
        // different rates compare tick by tick (D0005 step 6's full-step proof).
        const std::uint32_t pass = mm.mem.r32(0x0607ebc8);
        bool pass_dump = false;
        if (pass != last_pass) {
            pass_dump = std::find(dump_at_pass.begin(), dump_at_pass.end(), pass) != dump_at_pass.end();
            last_pass = pass;
        }
        if (pass_dump) {
            const std::string n = "p" + std::to_string(pass);
            write_file(out / ("wramh_" + n + ".bin"), mm.mem.wram_h.data(), mm.mem.wram_h.size());
            write_file(out / ("wraml_" + n + ".bin"), mm.mem.wram_l.data(), mm.mem.wram_l.size());
        }
        const bool dumped = !out.empty() && std::find(dump_at.begin(), dump_at.end(), mm.field) != dump_at.end();
        if (dumped) {
            const std::string n = std::to_string(mm.field);
            write_file(out / ("wramh_" + n + ".bin"), mm.mem.wram_h.data(), mm.mem.wram_h.size());
            write_file(out / ("wraml_" + n + ".bin"), mm.mem.wram_l.data(), mm.mem.wram_l.size());
        }
        // Frames (app/presenter.h): at dumps (with the video memories) and as --shot-every / --shot-range ask.
        if (dumped) shots.dump_video(mm);
        if (dumped || (shot_every && mm.field % shot_every == 0) ||
            (shot_to && mm.field >= shot_from && mm.field <= shot_to) ||
            std::find(shot_at.begin(), shot_at.end(), mm.field) != shot_at.end())
            shots.shoot(mm);
    };
    std::string error;
    if (!spe::game::run_game(m, disc, iso, error)) return fail(error);
    if (scenes) std::fclose(scenes);
    if (watch_file) std::fclose(watch_file);
    if (!saveram_out.empty()) {
        if (saveram_out == saveram) return fail("run: --saveram-out must not overwrite the --saveram image");
        std::vector<std::uint8_t> img;
        if (!spe::game::bup_save_image(img, error)) return fail(error);
        write_file(saveram_out, img.data(), img.size());
        std::printf("run: backup memories in %s\n", saveram_out.c_str());
    }
    std::printf("run: stopped at field %llu, scene %08x\n", (unsigned long long)m.field, m.mem.r32(kSceneWord));
    if (triple.on) triple.report(out);
    if (pace.trace_file) std::fclose(pace.trace_file);
    if (pace.tsv) {
        std::fclose(pace.tsv);
        std::printf("pacetest: %llu windows of %u ticks in %s\n", (unsigned long long)pace.windows, pace.ticks,
                    (out / "pacetest.tsv").string().c_str());
    }
    if (laps_file) std::fclose(laps_file);
    if (drive_log) std::fclose(drive_log);
    m.mem.trap_lo = m.mem.trap_hi = 0;
    for (const auto& [stack, n] : trap_stacks) std::printf("trap: %8llu  %s\n", (unsigned long long)n, stack.c_str());
    if (shots.written()) std::printf("run: %d frames in %s\n", shots.written(), out.string().c_str());
    return 0;
}

// Settings of `play` (hornet.ini beside the exe, or --settings FILE), read before the disc is opened: [game] disc names
// the image. The flags of play() override them for one run.
struct PlaySettings {
    fs::path path;
    spe::host::Settings settings;
};

PlaySettings load_play_settings(const std::vector<std::string>& args) {
    PlaySettings ps{spe::host::default_settings_path(), {}};
    for (std::size_t i = 1; i + 1 < args.size(); ++i)
        if (args[i] == "--settings") ps.path = args[i + 1];
    std::vector<std::string> problems;
    if (std::string error; !spe::host::load_settings(ps.path, ps.settings, problems, error))
        std::fprintf(stderr, "play: %s (defaults used)\n", error.c_str());
    for (const std::string& p : problems) std::fprintf(stderr, "play: %s\n", p.c_str());
    return ps;
}

// hornet play (Hornet D0004, from Stratos's `play`): the game in a window at the Saturn's field rate, the original
// mode's picture, pads from the keyboard and gamepads, sound with CD-DA, the saves in a file. Each field presents its
// picture (app::Presenter) as soon as the field's game work and vblank-in have run.
int play(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args, PlaySettings ps,
         const std::vector<std::string>& start_again_args, spe::app::UpdateCheck& update) {
    spe::host::Settings& settings = ps.settings;
    const spe::host::Settings file_settings = ps.settings;  // as hornet.ini holds them (the menu's, D0006)
    std::vector<std::string> cli_keys;                       // the keys a flag set for this run
    // --settings-shot F (a developer's): the settings menu opens at field F with selectable row --settings-row N, its
    // picture is written to --settings-shot-out (PPM) and the run ends.
    std::uint64_t settings_shot = 0;
    int settings_row = 0;
    std::string settings_shot_out = "local/run/settings_shot.ppm";
    // The player's saves: hornet.sav beside hornet.ini. A missing file starts with an empty internal backup memory
    // (the game formats it), or from the --saveram seed, read only; never written back to the seed.
    fs::path save_path = ps.path.parent_path() / "hornet.sav";
    std::string seed;
    spe::app::InputScript input;  // --input: the pads by field, as `run` plays them (scripted checks)
    std::int64_t input_offset = 0;
    spe::app::EventClock align;  // --input-align ORACLE/scenes.tsv (as `run`'s: a recording's scenes on the port's)
    std::vector<std::pair<std::uint32_t, std::uint32_t>> hold;  // --hold ADDR=VALUE,... (as `run`'s: race fields)
    std::uint64_t tick_from = 0;                                // --tick-from F (as `run`'s: 60 from field F)
    std::uint64_t tick_now_from = 0;                            // --tick-now F (as `run`'s: 60 mid-race)
    bool scripted = false, warp = false, hidden = false, mute = false;
    spe::app::Presenter::Options options;
    int window_w = 0, window_h = 0;  // --window WxH (else scale x 320 x 240)
    fs::path out;
    std::vector<std::uint64_t> shot_at;
    std::uint64_t shot_every = 0;
    std::string frame_log_path = settings.frame_log;
    spe::sat::Machine& m = spe::sat::machine();
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const bool has_value = i + 1 < args.size();
        if (a == "--settings" && has_value) ++i;
        else if (a == "--save" && has_value) save_path = args[++i];
        else if (a == "--saveram" && has_value) seed = args[++i];
        else if (a == "--scale" && has_value) {
            settings.scale = std::clamp(std::atoi(args[++i].c_str()), 1, 8);
            cli_keys.push_back("scale");
        } else if (a == "--window" && has_value) {
            if (std::sscanf(args[++i].c_str(), "%dx%d", &window_w, &window_h) != 2 || window_w < 1 || window_h < 1)
                return usage();
        } else if (a == "--fullscreen" || a == "--windowed") {
            settings.fullscreen = a == "--fullscreen";
            if (std::find(cli_keys.begin(), cli_keys.end(), "fullscreen") == cli_keys.end())
                cli_keys.push_back("fullscreen");
        } else if (a == "--pixel-exact") {
            options.whole = true;
            cli_keys.push_back("resolution");
            cli_keys.push_back("crt_resolution");
        } else if ((a == "--aspect" || a == "--hud" || a == "--renderer" || a == "--texture-filter" ||
                    a == "--draw-distance") &&
                   has_value) {
            const char* key = a == "--aspect"           ? "aspect"
                              : a == "--hud"            ? "hud"
                              : a == "--renderer"       ? "renderer"
                              : a == "--draw-distance" ? "draw_distance"
                                                        : "texture_filter";
            if (!spe::host::parse_setting(key, args[++i], settings)) return usage();
            cli_keys.push_back(key);
        } else if (a == "--tick" && has_value) {
            if (!spe::host::parse_tick(args[++i], settings.tick)) return usage();
            cli_keys.push_back("tick");
        } else if (a == "--steering" && has_value) {
            if (!spe::host::parse_steering(args[++i], settings.steering)) return usage();
            cli_keys.push_back("steering");
        } else if (a == "--settings-shot" && has_value) settings_shot = std::strtoull(args[++i].c_str(), nullptr, 10);
        else if (a == "--settings-row" && has_value) settings_row = std::atoi(args[++i].c_str());
        else if (a == "--settings-shot-out" && has_value) settings_shot_out = args[++i];
        else if (a == "--fields" && has_value) m.stop_at_field = std::strtoull(args[++i].c_str(), nullptr, 10);
        else if (a == "--frame-log" && has_value) frame_log_path = args[++i];
        else if (a == "--input" && has_value) {
            if (std::string error; !spe::app::load_input_script(args[++i], input, error)) return fail(error);
            scripted = true;
        } else if (a == "--input-offset" && has_value) input_offset = std::strtoll(args[++i].c_str(), nullptr, 10);
        else if (a == "--input-align" && has_value) {
            if (std::string error; !align.load(args[++i], error)) return fail(error);
        } else if (a == "--hold" && has_value) {
            for (const std::string& h : split(args[++i], ',')) {
                const std::size_t eq = h.find('=');
                if (eq == std::string::npos) return fail("play: --hold takes ADDR=VALUE,...");
                hold.push_back({std::uint32_t(std::strtoul(h.c_str(), nullptr, 16)),
                                std::uint32_t(std::strtoul(h.c_str() + eq + 1, nullptr, 16))});
            }
        } else if (a == "--tick-from" && has_value) tick_from = std::strtoull(args[++i].c_str(), nullptr, 10);
        else if (a == "--tick-now" && has_value) tick_now_from = std::strtoull(args[++i].c_str(), nullptr, 10);
        else if (a == "--out" && has_value) out = args[++i];
        else if (a == "--shot-at" && has_value) {
            for (const std::string& f : split(args[++i], ',')) shot_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        } else if (a == "--shot-every" && has_value) shot_every = std::strtoull(args[++i].c_str(), nullptr, 10);
        else if (a == "--warp") warp = true;
        else if (a == "--unpaced") options.paced = false;
        else if (a == "--hidden") hidden = true;
        else if (a == "--mute") mute = true;
        else return usage();
    }
    // The update check's answer (D0008): a newer release offered once, before anything is loaded or opened. Yes puts it
    // in place and starts it: this run ends here.
    if (update.finish(ps.path, settings, start_again_args)) return 0;
    if ((shot_every || !shot_at.empty()) && out.empty()) return fail("play: --shot-at and --shot-every need --out");
    // Full screen is the default (the owner, 2026-12-13); a hidden check or a --window size stays windowed unless
    // --fullscreen asks, so that their pictures keep the size they ask for.
    if ((hidden || window_w) && std::find(cli_keys.begin(), cli_keys.end(), "fullscreen") == cli_keys.end()) {
        settings.fullscreen = false;
        cli_keys.push_back("fullscreen");
    }
    // The picture (Hornet D0005): original (the Saturn's, D0004) or enhanced at hornet.ini's resolution, sharp or CRT.
    // Not read yet: aspect and hud (the 4:3 picture until the widescreen step), renderer, draw distance, geometry.
    options.resolution = spe::host::play_resolution(settings);
    if (options.whole) options.resolution = spe::gfx::kResolutionOriginal;  // --pixel-exact: the Saturn's dots
    options.display.mode = settings.display;
    options.display.mask = settings.crt_mask;
    options.display.strength = float(settings.crt_strength) / 100.0f;
    options.display.brightness = float(settings.crt_beam_brightness) / 100.0f;
    options.crt_beam = settings.crt_beam;
    options.aspect = settings.aspect;  // widescreen (D0005 step 3; the enhanced picture only)
    options.hud = settings.hud;
    options.modern = settings.renderer == 1;  // the modern renderer (D0005 step 4)
    options.steering = settings.steering;      // analog steering: port 1 a 3D pad (host::Settings::steering)
    options.depth = settings.depth;
    options.draw_distance_full = settings.draw_distance == 1;  // full draw distance (D0005 step 5)
    options.best_lod = settings.draw_distance == 1;            // and the best level of detail with it
    // The logic rate (D0005 step 6, game/rate.h): the 20 Hz scenes step every field at 60; always the original's
    // with resolution = original. Taken when a scene starts; the menu's change from the next race (rate.next_tick).
    m.rate.tick = std::uint8_t(spe::host::play_tick(settings));
    std::printf("play: %s picture\n", options.resolution == spe::gfx::kResolutionOriginal ? "the original"
                                      : settings.display == spe::gfx::kDisplayCrt   ? "the enhanced CRT"
                                                                                    : "the enhanced");
    std::error_code ec;
    if (!seed.empty() && (save_path == fs::path(seed) || fs::equivalent(save_path, seed, ec)))
        return fail("play: --save must not be the --saveram seed (the seed is never written)");
    const std::string load_from = fs::exists(save_path) ? save_path.string() : seed;
    if (!load_from.empty())
        if (std::string error; !spe::game::bup_load_image(load_from, error)) return fail(error);
    std::printf("play: saves %s%s\n", save_path.string().c_str(),
                load_from.empty() ? " (new: an empty backup memory)" : load_from == seed ? " (new, from the seed)" : "");
    spe::game::bup_on_change([save_path] {
        std::vector<std::uint8_t> image;
        std::string error;
        if (!spe::game::bup_save_image(image, error) ||
            !spe::host::write_file_atomic(save_path, {reinterpret_cast<const char*>(image.data()), image.size()},
                                          error))
            std::fprintf(stderr, "play: saves not written: %s\n", error.c_str());
    });
    spe::core::install_crash_handler((ps.path.parent_path() / "logs").string(), [] {
        return "field: " + std::to_string(spe::sat::machine().field) + "\n";
    });
    std::string error;
    auto window = spe::app::HostWindow::create(spe::host::kPortName, window_w ? window_w : 320 * settings.scale,
                                               window_h ? window_h : 240 * settings.scale, settings.fullscreen, error,
                                               hidden);
    if (!window) return fail(error);
    auto renderer = spe::gfx::Renderer::create(warp, error);
    if (!renderer) return fail(error);
    renderer->set_texture_filter(settings.texture_filter, settings.anisotropy);
    std::unique_ptr<spe::app::HostAudio> audio;
    if (!mute && !(audio = spe::app::HostAudio::create(disc, error)))
        std::fprintf(stderr, "play: no sound: %s\n", error.c_str());
    std::unique_ptr<spe::host::FrameLog> frame_log;
    // With the beam asked (as the presenter decides it), the log carries the beam's columns (frame_log.h, version 3).
    const bool beam_log = options.crt_beam && settings.display == spe::gfx::kDisplayCrt &&
                          options.resolution != spe::gfx::kResolutionOriginal;
    if (!frame_log_path.empty() && !(frame_log = spe::host::FrameLog::open(frame_log_path, error, beam_log)))
        std::fprintf(stderr, "play: %s (no frame log)\n", error.c_str());
    spe::app::Presenter presenter(m, *window, *renderer, audio.get(), frame_log.get(), options);
    if (!out.empty()) presenter.set_shots(out.string(), shot_at, shot_every);
    // The settings menu (Hornet D0006): F1 or a pad's Back; by itself once on the first start played by hand (no
    // scripted, hidden, unpaced or measured run: those never open it by themselves and never write hornet.ini). The
    // rows of the PC features Hornet does not do yet are not shown (D0005's later steps).
    const bool by_hand = !scripted && !hidden && options.paced && out.empty() && m.stop_at_field == 0 &&
                         settings_shot == 0 && hold.empty() && tick_from == 0 && tick_now_from == 0;
    const std::vector<std::string> not_yet = {"geometry"};
    spe::app::SettingsMenu menu(ps.path, file_settings, settings, cli_keys, by_hand, not_yet);
    menu.load_font(iso);
    presenter.set_settings_menu(
        &menu, settings, [&start_again_args] { return spe::app::host_start_again(start_again_args); },
        settings_shot, settings_shot_out, settings_row);
    std::uint32_t last_scene = ~0u;
    m.on_field = [&](spe::sat::Machine& mm) {
        presenter.field(mm);
        // Test aids as `run`'s: the scenes for --input-align, --hold on race fields, --tick-from.
        const std::uint32_t scene = mm.mem.r32(kSceneWord);
        if (scene != last_scene && align.loaded()) {
            char key[16];
            std::snprintf(key, sizeof key, "%08x", scene);
            align.port_state(key, mm.field);
        }
        last_scene = scene;
        if (!hold.empty() && scene == 0x11)
            for (const auto& [addr, value] : hold) mm.mem.w32(addr, value);
        if (tick_from != 0 && mm.field == tick_from) mm.rate.tick = 60;
        tick_now(mm, tick_now_from);
        // A script plays as `run --input` plays it: frame = field + --input-offset (or the aligned oracle frame), the
        // keyboard and pads unused.
        if (!scripted) return;
        const std::int64_t frame = align.loaded() ? align.oracle_frame(mm.field) : std::int64_t(mm.field) + input_offset;
        input.apply(frame, mm);
    };
    if (!spe::game::run_game(m, disc, iso, error)) return fail(error);
    std::printf("play: stopped at field %llu, scene %08x\n", (unsigned long long)m.field, m.mem.r32(kSceneWord));
    if (presenter.shots_written()) std::printf("play: %d frames in %s\n", presenter.shots_written(), out.string().c_str());
    if (settings.renderer == 1) print_depth_stats("play", renderer->depth_stats());
    return 0;
}

int track_sha1(ChdDisc& disc, int number) {
    for (const Track& t : disc.tracks()) {
        if (t.number != number) continue;
        Sha1 h;
        std::uint8_t raw[kRawSectorBytes];
        for (std::uint32_t i = 0; i < t.frames; ++i) {
            if (!disc.read_track_raw(t, i, raw)) return fail(disc.last_error());
            h.update(raw);
        }
        std::printf("%s  track%02d.bin\n", h.finish_hex().c_str(), number);
        return 0;
    }
    return fail("no track " + std::to_string(number));
}

using spe::game::fill_toc;

// A text field of IP.BIN as loaded at 0x06002000, trailing spaces dropped.
std::string ip_text(spe::sat::Machine& m, std::uint32_t offset, std::uint32_t size) {
    std::string s;
    for (std::uint32_t i = 0; i < size; ++i) {
        const char c = char(m.mem.r8(0x06002000 + offset + i));
        s += (c >= 32 && c < 127) ? c : ' ';
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

int boot(ChdDisc& disc, const Iso9660& iso) {
    spe::sat::Machine& m = spe::sat::machine();  // the one machine: the BIOS stand-ins and ported code reach it so
    spe::sat::map_default_devices(m.mem);
    fill_toc(m.cd, disc);
    spe::sat::BootInfo info;
    std::string error;
    if (!spe::sat::boot_load(m, disc, iso, info, error)) return fail(error);
    std::printf("hardware:   %s\n", ip_text(m, 0x00, 16).c_str());
    std::printf("maker:      %s\n", ip_text(m, 0x10, 16).c_str());
    std::printf("product:    %s  version %s  date %s\n", ip_text(m, 0x20, 10).c_str(), ip_text(m, 0x2A, 6).c_str(),
                ip_text(m, 0x30, 8).c_str());
    std::printf("areas:      %s\n", ip_text(m, 0x40, 10).c_str());
    std::printf("title:      %s\n", ip_text(m, 0x60, 112).c_str());
    std::printf("IP.BIN:     %u bytes at 0x06002000\n", info.ip_size);
    std::printf("first file: %s, %u bytes, loaded at 0x%08X (its entry point)\n", info.first_file.c_str(),
                info.first_file_size, info.first_read_address);
    std::printf("ghidra:     python tools/ghidra_export.py --file %s --base 0x%08X\n", info.first_file.c_str(),
                info.first_read_address);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    // The settings menu's RESTART (D0006): this program again with the same arguments.
    std::vector<std::string> start_again_args = args;
    {
        wchar_t buf[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        const std::u8string exe = fs::path(std::wstring(buf, n)).u8string();
        start_again_args.insert(start_again_args.begin(), std::string(exe.begin(), exe.end()));
    }
    std::string disc_arg;
    for (std::size_t i = 0; i < args.size(); ++i)
        if (args[i] == "--disc" && i + 1 < args.size()) {
            disc_arg = args[i + 1];
            args.erase(args.begin() + std::ptrdiff_t(i), args.begin() + std::ptrdiff_t(i) + 2);
            break;
        }
    if (args.empty()) {  // a double click, or `hornet` alone: play
        args.push_back("play");
        if (console_is_own()) {
            g_message_boxes = true;
            FreeConsole();
        }
    }
    if (args[0] == "help" || args[0] == "--help") return usage();
    const std::string& cmd = args[0];
    if (cmd == "compose" || cmd == "vdp1") {  // need no disc
        const int rc = cmd == "compose" ? spe::app::compose(args) : spe::app::vdp1(args);
        return rc == 2 ? usage() : rc;
    }
    if (cmd == "default-settings" && args.size() == 2) {  // the settings file play makes, with its comments
        std::string error;                                // (scripts/package.py; as Stratos's)
        if (!spe::host::write_file_atomic(args[1], spe::host::settings_text({}, {}), error)) {
            std::fprintf(stderr, "default-settings: %s\n", error.c_str());
            return 1;
        }
        return 0;
    }

    std::string path;
    PlaySettings play_settings;
    spe::app::UpdateCheck update;  // (D0008: its request runs while the disc is opened; see play)
    if (cmd == "play") {
        // The player's image: --disc, SPE_DISC, hornet.ini's disc, a CHD beside the exe, the dev tree's local/.
        play_settings = load_play_settings(args);
        // The update check (D0008): the program a last update replaced is removed, and the request runs while the disc
        // is opened.
        if (!start_again_args.empty())
            spe::host::update::remove_old_program(
                fs::path(std::u8string(start_again_args[0].begin(), start_again_args[0].end())));
        update.start(play_settings.settings, spe::app::played_by_hand(args));
        const char* env = std::getenv("SPE_DISC");
        const auto choice = spe::host::locate_play_disc(disc_arg, env ? env : "", play_settings.settings.disc,
                                                        play_settings.path.parent_path(), exe_dir(), fs::current_path());
        if (!choice.found) {
            const std::string message = spe::host::disc_not_found_message(choice, play_settings.path);
            std::fprintf(stderr, "play: %s", message.c_str());
            // Started by a double click (the console is the exe's own and closes with it): say it in a box too.
            if (g_message_boxes || console_is_own())
                MessageBoxA(nullptr, message.c_str(), spe::host::kPortName, MB_OK | MB_ICONERROR);
            return 2;
        }
        path = choice.path.string();
        std::printf("play: disc %s (%s)\n", path.c_str(), choice.rule.c_str());
        std::fflush(stdout);
    } else {
        path = find_disc(disc_arg);
    }
    if (path.empty()) return fail("no disc image: pass --disc <path.chd>, set SPE_DISC, or put the .chd in local/");
    std::string error;
    auto disc = ChdDisc::open(path, error);
    if (!disc) return fail(error);

    if (cmd == "sha1" && args.size() == 2 && args[1].rfind("track:", 0) == 0)
        return track_sha1(*disc, std::atoi(args[1].c_str() + 6));

    auto iso = Iso9660::mount(*disc, error);
    if (!iso) return fail(error);

    if (cmd == "boot" && args.size() == 1) return boot(*disc, *iso);
    if (cmd == "run") return run(*disc, *iso, args);
    if (cmd == "play") return play(*disc, *iso, args, std::move(play_settings), start_again_args, update);
    if (cmd == "sound") return sound(*disc, *iso, args);
    if (cmd == "info" && args.size() == 1) {
        std::printf("disc: %s\nhunks: %u x %u bytes\n", path.c_str(), disc->hunk_count(), disc->hunk_bytes());
        spe::sat::Machine::CdDrive drive;
        fill_toc(drive, *disc);
        for (const Track& t : disc->tracks()) {
            const auto& toc = drive.toc[std::size_t(t.number) % drive.toc.size()];
            std::printf("track%02d  %-9s frames=%-6u pregap=%-3u pgtype=%-4s start=%-6u fad=%u-%u\n", t.number,
                        t.type.c_str(), t.frames, t.pregap, t.pgtype.c_str(), t.start_frame, toc.start, toc.end);
        }
        std::printf("data track: %u user sectors, %zu files\n", disc->user_sector_count(), iso->files().size());
        return 0;
    }
    if (cmd == "ls" && args.size() == 1) {
        for (const FileEntry& f : iso->files()) std::printf("%7u %10u  %s\n", f.lba, f.size, f.path.c_str());
        return 0;
    }
    if ((cmd == "sha1" && args.size() == 2) || (cmd == "extract" && args.size() == 3)) {
        const FileEntry* f = iso->find(args[1]);
        if (!f) return fail("no file " + args[1] + " on the disc");
        std::vector<std::uint8_t> body;
        if (!iso->read(*f, body, error)) return fail(error);
        if (cmd == "sha1") {
            std::printf("%s  %s\n", Sha1::hex_of(body).c_str(), f->path.c_str());
            return 0;
        }
        std::ofstream out(fs::path(args[2]), std::ios::binary);
        out.write(reinterpret_cast<const char*>(body.data()), std::streamsize(body.size()));
        if (!out) return fail("cannot write " + args[2]);
        std::printf("%s: %u bytes -> %s\n", f->path.c_str(), f->size, args[2].c_str());
        return 0;
    }
    return usage();
}
