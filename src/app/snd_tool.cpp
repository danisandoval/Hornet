// hornet sound --bank NAME --out FILE.wav [--seconds S] [--post HEX[@T]]... [--sweep BASE,FROM,TO,SECONDS[,START]]
//              [--bare] [--dry] [--cdda TRACK]
//   Plays Daytona's own sound driver (Titan, D0003) headless into a 16-bit stereo 44.1 kHz WAV: a tool to listen to
//   the driver without the game (Stratos's snd-song, for Titan). SOUNDS.BIN goes to sound RAM 0 and the bank NAME
//   (GAMED, SLCTD, OVERD, NAMD, MUSICD, MUSIC2D, MUSIC3D) to 0x3000, read from the disc image; the driver starts from
//   its reset. As the game does after a bank load, 0xAE0600FF (pan table 0) and 0xAE0001FF (the bank's setup
//   sequence) are posted first and run for 0.1 s (not in the output), unless --bare; the output stays stereo (the
//   game's 0xAE0007FF is not posted).
//   Each --post is a command long in hex (0xA0 | channel, byte1, byte2, 0xFF), posted at T seconds (default 0) the way
//   the game posts: once the mailbox at 0x2C20 is empty. --sweep posts BASE + (n << 8) for n from FROM to TO, evenly
//   over SECONDS from START (default 0): the control records' parameter (type 1: BASE A07000FF). Rendering runs for
//   S seconds (default 10). Prints the peak and RMS of the output and the DSP program's effect (D0003 step d).
//   --dry renders without the DSP effects (no slot inputs to the DSP, no effect returns), for comparison: a voice
//   that only sends to the DSP is then silent.
//   --cdda TRACK plays the disc's audio track TRACK (from its INDEX 01) into the chip's CD-DA inputs from the start of
//   the output, as the drive would: heard through slots 16/17's EFSDL/EFPAN and through the DSP's EXTS0/1 (D0003).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "snd/driver.h"

namespace {

bool write_wav(const std::string& path, const std::vector<std::int16_t>& samples) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const auto u32 = [&](std::uint32_t v) {
        const char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)};
        f.write(b, 4);
    };
    const auto u16 = [&](std::uint16_t v) {
        const char b[2] = {char(v), char(v >> 8)};
        f.write(b, 2);
    };
    const std::uint32_t data = std::uint32_t(samples.size() * 2);
    f.write("RIFF", 4);
    u32(36 + data);
    f.write("WAVEfmt ", 8);
    u32(16);
    u16(1);  // PCM
    u16(2);
    u32(spe::snd::kRate);
    u32(spe::snd::kRate * 4);
    u16(4);
    u16(16);
    f.write("data", 4);
    u32(data);
    for (std::int16_t s : samples) u16(std::uint16_t(s));
    return bool(f);
}

struct Post {
    double at;
    std::uint32_t value;
};

bool parse_post(const std::string& s, Post& p) {
    const std::size_t at = s.find('@');
    char* end = nullptr;
    const std::string hex = s.substr(0, at);
    p.value = std::uint32_t(std::strtoul(hex.c_str(), &end, 16));
    if (hex.empty() || *end != 0) return false;
    p.at = at == std::string::npos ? 0.0 : std::atof(s.c_str() + at + 1);
    return p.at >= 0;
}

int usage() {
    std::fputs("usage: hornet sound --bank NAME --out FILE.wav [--seconds S] [--post HEX[@T]]..."
               " [--sweep BASE,FROM,TO,SECONDS[,START]] [--bare] [--dry] [--cdda TRACK]\n",
               stderr);
    return 2;
}

}  // namespace

int sound(spe::cd::ChdDisc& disc, const spe::cd::Iso9660& iso, const std::vector<std::string>& args) {
    using spe::snd::kRate;
    std::string bank, out;
    double seconds = 10;
    bool bare = false, dry = false;
    int cdda_track = 0;
    std::vector<Post> posts;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& k = args[i];
        const bool has = i + 1 < args.size();
        if (k == "--bare") bare = true;
        else if (k == "--dry") dry = true;
        else if (k == "--cdda" && has) cdda_track = std::atoi(args[++i].c_str());
        else if (k == "--bank" && has) bank = args[++i];
        else if (k == "--out" && has) out = args[++i];
        else if (k == "--seconds" && has) seconds = std::atof(args[++i].c_str());
        else if (k == "--post" && has) {
            Post p{};
            if (!parse_post(args[++i], p)) return usage();
            posts.push_back(p);
        } else if (k == "--sweep" && has) {
            unsigned base = 0;
            int from = 0, to = 0;
            double span = 0, start = 0;
            if (std::sscanf(args[++i].c_str(), "%x,%d,%d,%lf,%lf", &base, &from, &to, &span, &start) < 4) return usage();
            const int steps = std::abs(to - from);
            for (int j = 0; j <= steps; ++j) {
                const int n = from + (to >= from ? j : -j);
                posts.push_back({start + (steps ? span * j / steps : 0.0), std::uint32_t(base + (std::uint32_t(n) << 8))});
            }
        } else return usage();
    }
    if (bank.empty() || out.empty() || seconds <= 0) return usage();
    std::stable_sort(posts.begin(), posts.end(), [](const Post& a, const Post& b) { return a.at < b.at; });

    std::vector<std::uint8_t> ram(spe::snd::kSoundRamSize, 0);
    std::string error;
    const std::pair<std::string, std::uint32_t> loads[2] = {{"SOUNDS.BIN", 0}, {bank + ".BIN", 0x3000}};
    for (const auto& [name, base] : loads) {
        const spe::cd::FileEntry* e = iso.find(name);
        std::vector<std::uint8_t> body;
        if (!e || !iso.read(*e, body, error) || base + body.size() > ram.size()) {
            std::fprintf(stderr, "sound: cannot load %s %s\n", name.c_str(), error.c_str());
            return 1;
        }
        std::copy(body.begin(), body.end(), ram.begin() + base);
    }
    spe::snd::Driver d(ram.data());
    d.keep_all_output();
    d.set_effects(!dry);
    d.start();
    if (!d.titan()) {
        std::fputs("sound: SOUNDS.BIN is not the Titan driver\n", stderr);
        return 1;
    }

    const auto mailbox_empty = [&] { return !ram[0x2C20] && !ram[0x2C21] && !ram[0x2C22] && !ram[0x2C23]; };
    const auto post_now = [&](std::uint32_t value) {
        for (int b = 0; b < 4; ++b) ram[0x2C20 + b] = std::uint8_t(value >> (24 - 8 * b));
        d.service();
    };
    if (!bare) {
        // The bank setup: pan table 0, then the setup sequence on track 0 (controller 0x50 = 0x7F, the full reset). It
        // runs on the sequencer's next ticks, before the timeline's first post restarts track 0; its 0.1 s is dropped.
        post_now(0xAE0600FFu);
        post_now(0xAE0001FFu);
        d.advance(kRate / 10);
        std::vector<std::int16_t> setup(d.available() * 2);
        d.take(setup.data(), d.available());
        // Controller 0x50 = 0x7F fills the DSP ring (0x70000) with 0xE7EC: the setup sequence ran.
        if (ram[0x70000] != 0xE7 || ram[0x70001] != 0xEC) std::fputs("sound: note: the bank setup did not run\n", stdout);
    }

    // The CD-DA track, read a sector at a time from INDEX 01 to its end (silence after), queued into the chip ahead
    // of each render.
    const spe::cd::Track* track = nullptr;
    if (cdda_track) {
        for (const spe::cd::Track& t : disc.tracks())
            if (t.number == cdda_track && t.is_audio()) track = &t;
        if (!track) {
            std::fprintf(stderr, "sound: no audio track %d\n", cdda_track);
            return 1;
        }
    }
    std::uint32_t sector = track ? track->stored_pregap() : 0;
    std::vector<std::int16_t> pcm;  // CD-DA frames read but not yet queued
    const auto advance = [&](std::uint64_t frames) {
        while (frames) {
            const std::uint32_t n = std::uint32_t(std::min<std::uint64_t>(frames, 2048));
            if (track) {
                while (pcm.size() < 2 * std::size_t(n) && sector < track->frames) {
                    std::uint8_t raw[spe::cd::kRawSectorBytes];
                    if (!disc.read_track_raw(*track, sector++, raw)) std::fill(std::begin(raw), std::end(raw), std::uint8_t(0));
                    for (std::size_t i = 0; i < 2 * 588; ++i)  // little-endian 16-bit, L then R
                        pcm.push_back(std::int16_t(std::uint16_t(raw[2 * i] | raw[2 * i + 1] << 8)));
                }
                const std::size_t take = std::min(pcm.size() / 2, std::size_t(n));
                d.cdda_push(pcm.data(), take);
                pcm.erase(pcm.begin(), pcm.begin() + std::ptrdiff_t(2 * take));
            }
            d.advance(n);
            frames -= n;
        }
    };

    const std::uint64_t total = std::uint64_t(seconds * kRate);
    std::uint64_t now = 0;
    for (const Post& p : posts) {
        const std::uint64_t at = std::uint64_t(p.at * kRate);
        if (at >= total) break;
        if (at > now) advance(at - now), now = at;
        // The game's poster (0x0601D5F4) waits for the driver to take the previous command.
        while (!mailbox_empty() && now < total) advance(1), ++now;
        post_now(p.value);
    }
    if (now < total) advance(total - now);

    std::vector<std::int16_t> samples(d.available() * 2);
    d.take(samples.data(), d.available());
    if (!write_wav(out, samples)) {
        std::fprintf(stderr, "sound: cannot write %s\n", out.c_str());
        return 1;
    }
    int peak = 0;
    std::size_t clipped = 0;
    double sum = 0;
    for (std::int16_t s : samples) {
        const int a = s < 0 ? -int(s) : int(s);
        peak = std::max(peak, a);
        if (a >= 32767) ++clipped;
        sum += double(s) * double(s);
    }
    const double rms = samples.empty() ? 0.0 : std::sqrt(sum / double(samples.size()));
    const auto dbfs = [](double v) { return v > 0 ? 20.0 * std::log10(v / 32768.0) : -999.0; };
    std::printf("sound: %s, %zu post(s)%s, %.1f s -> %s: peak %d (%.1f dBFS), RMS %.0f (%.1f dBFS), %zu clipped\n",
                bank.c_str(), posts.size(), bare ? "" : " after the bank setup", double(samples.size() / 2) / kRate, out.c_str(), peak, dbfs(peak), rms,
                dbfs(rms), clipped);
    std::printf("sound: DSP effect: %s%s\n", spe::snd::dsp_kind_name(d.chip().dsp_kind()), dry ? " (off: --dry)" : "");
    if (track)
        std::printf("sound: CD-DA track %d: direct level %d/%d (EFSDL of slots 16/17), EXTS returns level %d/%d (slots 14/15)\n",
                    cdda_track, d.cd_level(0), d.cd_level(1), d.chip().read8(14 * 0x20 + 0x17) >> 5,
                    d.chip().read8(15 * 0x20 + 0x17) >> 5);
    if (d.titan_hung())
        std::puts("sound: note: the driver hung (a track list that loops with no delay: the 68000 never leaves timer A's"
                  " handler; titan_seq.cpp); later posts were not taken");
    // Controller 0x3A's copy request (0x0C24 = 0xFFFFFFFE) is never served in the shipped mode (titan_ctrl.cpp).
    if (ram[0x2DAA] != 0)
        std::printf("sound: note: controller 0x3A repointed %d wave(s); their samples were not copied\n", ram[0x2DAA]);
    return 0;
}
