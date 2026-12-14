// Question: does Daytona's own sound driver (Titan, SOUNDS.BIN) run natively on the kit's chip model? Load SOUNDS.BIN
// at sound RAM 0 and GAMED.BIN (the sound bank) at 0x3000 from local/disc/files, start the driver, post three sound
// starts through the mailbox at 0x2C20, advance the fields, and check that voices were keyed (their voice records
// flagged) and that the rendered output is not silent. Skips (77) without the extracted files.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"
#include "snd/driver.h"

using namespace spe::snd;
namespace fs = std::filesystem;

namespace {
bool read_file(const fs::path& p, std::vector<std::uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

void post(std::vector<std::uint8_t>& ram, std::uint8_t b1, std::uint8_t b2) {
    // A sound start (0xAE, index, variant, 0xFF) in the mailbox; the driver's main loop takes it into the queue.
    ram[0x2C20] = 0xAE;
    ram[0x2C21] = b1;
    ram[0x2C22] = b2;
    ram[0x2C23] = 0xFF;
}
}  // namespace

// Question 2: do the control records (commands 0x70 and up, 0x1698) own and release voices as GAMED's group 0 says?
// Group 0 has six entries (parameter ranges 2-127, 5-127, 3-93, 72-127, 1-63, 1-63), so P = 0x40 owns entries 0-2
// (mask 0x07), P = 0x30 entries 0-2, 4, 5 (0x37), and P = 0 keys them all off; one timer C period later (0x03C6:
// 8 x 58 samples) every one is released (class 1 count 0x0DA1 back to 0).
void control_records(const std::vector<std::uint8_t>& sounds, const std::vector<std::uint8_t>& gamed) {
    std::vector<std::uint8_t> ram(kSoundRamSize, 0);
    std::copy(sounds.begin(), sounds.end(), ram.begin());
    std::copy(gamed.begin(), gamed.end(), ram.begin() + 0x3000);
    Driver d(ram.data());
    d.start();
    const std::uint32_t r = std::uint32_t(ram[0x3054]) << 24 | ram[0x3055] << 16 | ram[0x3056] << 8 | ram[0x3057];
    CHECK(r + 16 < kSoundRamSize);
    if (r + 16 >= kSoundRamSize) return;
    const auto post70 = [&](std::uint8_t p) {
        ram[0x2C20] = 0xA0;
        ram[0x2C21] = 0x70;
        ram[0x2C22] = p;
        ram[0x2C23] = 0xFF;
        d.service();
    };
    post70(0x40);
    CHECK_EQ(ram[r], 0x07);
    CHECK_EQ(ram[r + 7], 0x40);
    CHECK_EQ(ram[0x2DA1], 3);
    for (int k = 0; k < 3; ++k) CHECK_EQ(ram[0x2600 + 16 * ram[r + 8 + k] + 2], 0x48);  // class 1, countdown gate
    d.advance(4410);
    post70(0x30);
    CHECK_EQ(ram[r], 0x37);
    CHECK_EQ(ram[0x2DA1], 5);
    d.advance(4410);
    std::vector<std::int16_t> buf(d.available() * 2);
    const std::size_t n = d.take(buf.data(), d.available());
    int peak = 0;
    for (std::size_t i = 0; i < n * 2; ++i) peak = std::max(peak, buf[i] < 0 ? -int(buf[i]) : int(buf[i]));
    CHECK(peak > 0);
    post70(0x00);
    CHECK_EQ(ram[r], 0x00);
    CHECK_EQ(ram[r + 7], 0x00);
    d.advance(2 * 464);
    CHECK_EQ(ram[0x2DA1], 0);
    std::printf("titan data: control record 0 owned 0x07 then 0x37, peak %d, all released\n", peak);
}

// Question 3 (D0003 steps d and e): is every bank's DSP program recognised as one of the native effects, does an effect
// render return something through the effects that is not clipped, and does the driver set the CD-DA levels and pans
// (slots 16/17 byte 0x17) that the host applies, at reset, from pan table 0 and for mono?
std::uint32_t be32(const std::vector<std::uint8_t>& m, std::uint32_t a) {
    return std::uint32_t(m[a]) << 24 | m[a + 1] << 16 | m[a + 2] << 8 | m[a + 3];
}
std::uint16_t be16(const std::vector<std::uint8_t>& m, std::uint32_t a) { return std::uint16_t(m[a] << 8 | m[a + 1]); }

void effects(const fs::path& files, const std::vector<std::uint8_t>& sounds) {
    const char* banks[7] = {"GAMED", "SLCTD", "OVERD", "NAMD", "MUSICD", "MUSIC2D", "MUSIC3D"};
    const DspKind expect[7] = {DspKind::titan_game, DspKind::titan_select, DspKind::titan_select, DspKind::titan_name,
                               DspKind::titan_music, DspKind::titan_music, DspKind::titan_music};
    for (int b = 0; b < 7; ++b) {
        std::vector<std::uint8_t> bank;
        CHECK(read_file(files / (std::string(banks[b]) + ".BIN"), bank));
        if (bank.empty() || 0x3000 + bank.size() > kSoundRamSize) continue;
        std::vector<std::uint8_t> ram(kSoundRamSize, 0);
        std::copy(sounds.begin(), sounds.end(), ram.begin());
        std::copy(bank.begin(), bank.end(), ram.begin() + 0x3000);

        // Every entry of the bank's DSP table (0x3018) by its microcode. NAMD's table says two entries, but its second
        // offset is the first program's first coefficient word: it points at fill, not a program (unknown, dry).
        const std::uint32_t table = be32(ram, 0x3018);
        const int last = std::int16_t(be16(ram, table));
        for (int i = 0; i <= last; ++i) {
            const std::uint32_t src = table + be16(ram, table + 2 + 2 * std::uint32_t(i));
            if (src + 0x500 > kSoundRamSize) {
                CHECK(b == 3 && i == 1);
                continue;
            }
            const DspKind k = Effects::classify(ram.data() + src + 0x100);
            if (b == 3 && i == 1) CHECK(k == DspKind::unknown);
            else CHECK(k == expect[b]);
        }

        Driver d(ram.data());
        d.start();
        // Step (e): at reset, mode bit 2 (every bank) sends the CD-DA inputs at level 2, left and right.
        CHECK(ram[0x307F] & 4);
        CHECK_EQ(d.cd_level(0), 2);
        CHECK_EQ(d.cd_level(1), 2);
        CHECK_EQ(d.cd_pan(0), 0x1F);
        CHECK_EQ(d.cd_pan(1), 0x0F);
        // Pan table 0 (the game's AE0600FF after a bank load) sets them from the bank's table.
        ram[0x2C20] = 0xAE, ram[0x2C21] = 0x06, ram[0x2C22] = 0x00, ram[0x2C23] = 0xFF;
        d.service();
        const std::uint32_t pans = be32(ram, 0x3014);
        const std::uint32_t pan0 = pans + be16(ram, pans + 2);
        for (int s = 0; s < 2; ++s) {
            CHECK_EQ(d.cd_level(s), ram[pan0 + 16 + std::uint32_t(s)] >> 5);
            CHECK_EQ(d.cd_pan(s), ram[pan0 + 16 + std::uint32_t(s)] & 0x1F);
        }
        d.advance(64);  // the effect recognises the program on its next sample
        CHECK(d.chip().dsp_kind() == expect[b]);
        // Mono (AE0007FF): CD-DA centred at level 3.
        ram[0x2C20] = 0xAE, ram[0x2C21] = 0x00, ram[0x2C22] = 0x07, ram[0x2C23] = 0xFF;
        d.service();
        CHECK_EQ(d.cd_level(0), 3);
        CHECK_EQ(d.cd_level(1), 3);
        CHECK_EQ(d.cd_pan(0), 0);
        CHECK_EQ(d.cd_pan(1), 0);
        std::printf("titan data: %s DSP %s, CD-DA after pan table 0 L %d/%02X R %d/%02X\n", banks[b],
                    dsp_kind_name(d.chip().dsp_kind()), ram[pan0 + 16] >> 5, ram[pan0 + 16] & 0x1F,
                    ram[pan0 + 17] >> 5, ram[pan0 + 17] & 0x1F);
    }

    // An effect render: GAMED's three sound starts with effects on and off. The effects return something (the
    // outputs differ, an EFREG word is non-zero while sounding) and the wet render does not clip.
    std::vector<std::uint8_t> gamed;
    CHECK(read_file(files / "GAMED.BIN", gamed));
    if (gamed.empty()) return;
    double rms[2] = {0, 0};
    int peak[2] = {0, 0};
    std::size_t clipped = 0;
    bool efreg = false;
    std::vector<std::int16_t> out[2];
    for (int wet = 0; wet < 2; ++wet) {
        std::vector<std::uint8_t> ram(kSoundRamSize, 0);
        std::copy(sounds.begin(), sounds.end(), ram.begin());
        std::copy(gamed.begin(), gamed.end(), ram.begin() + 0x3000);
        Driver d(ram.data());
        d.keep_all_output();
        d.set_effects(wet != 0);
        d.start();
        // Pan table 0 first, as the game does after a bank load: the effect returns' levels (EFSDL) are 0 until then.
        const std::uint8_t starts[4][2] = {{0x06, 0x00}, {0x11, 0x00}, {0x11, 0x03}, {0x11, 0x01}};
        for (const auto& s : starts) {
            post(ram, s[0], s[1]);
            d.service();
        }
        for (int f = 0; f < 60; ++f) {
            d.advance(735);
            for (std::uint32_t r = 0xEC0; r < 0xEE0; ++r) efreg = efreg || (wet && d.chip().read8(r) != 0);
        }
        out[wet].resize(d.available() * 2);
        d.take(out[wet].data(), d.available());
        double sum = 0;
        for (std::int16_t v : out[wet]) {
            const int a = v < 0 ? -int(v) : int(v);
            peak[wet] = std::max(peak[wet], a);
            if (wet && a >= 32767) ++clipped;
            sum += double(v) * double(v);
        }
        rms[wet] = out[wet].empty() ? 0.0 : std::sqrt(sum / double(out[wet].size()));
    }
    CHECK(efreg);
    CHECK(out[0] != out[1]);
    CHECK(peak[1] > 0);
    CHECK_EQ(clipped, std::size_t(0));
    std::printf("titan data: GAMED starts dry peak %d RMS %.0f, wet peak %d RMS %.0f, %zu clipped\n", peak[0], rms[0],
                peak[1], rms[1], clipped);
}

// Question 4 (D0003, CD-DA into the chip): does CD-DA reach the output through the DSP's EXTS inputs where a program
// reads them, and only once? A bank, the game's setup posts (AE0600FF, AE0001FF), then `pan` (a pan table post), and a
// CD-DA square wave (+-8000, 100 Hz) queued into the chip for 0.25 s. Returns the output; `efreg14`: EFREG14 was
// non-zero (the EXTS step of the program ran on it).
std::vector<std::int16_t> cdda_render(const std::vector<std::uint8_t>& sounds, const std::vector<std::uint8_t>& bank,
                                      std::uint32_t pan, bool wet, bool& efreg14) {
    std::vector<std::uint8_t> ram(kSoundRamSize, 0);
    std::copy(sounds.begin(), sounds.end(), ram.begin());
    std::copy(bank.begin(), bank.end(), ram.begin() + 0x3000);
    Driver d(ram.data());
    d.keep_all_output();
    d.set_effects(wet);
    d.start();
    const auto post_long = [&](std::uint32_t v) {
        for (int b = 0; b < 4; ++b) ram[0x2C20 + b] = std::uint8_t(v >> (24 - 8 * b));
        d.service();
    };
    post_long(0xAE0600FFu);
    post_long(0xAE0001FFu);
    d.advance(4410);
    post_long(pan);
    d.advance(64);
    std::vector<std::int16_t> skip(d.available() * 2);
    d.take(skip.data(), d.available());
    efreg14 = false;
    std::int16_t tone[2 * 441];
    for (int i = 0; i < 441; ++i) tone[2 * i] = tone[2 * i + 1] = std::int16_t(i < 220 ? 8000 : -8000);
    for (int k = 0; k < 25; ++k) {
        d.cdda_push(tone, 441);
        for (int f = 0; f < 441; ++f) {
            d.advance(1);
            efreg14 = efreg14 || d.chip().read16(0xEC0 + 2 * 14) != 0;
        }
    }
    std::vector<std::int16_t> out(d.available() * 2);
    d.take(out.data(), d.available());
    return out;
}

int peak_of(const std::vector<std::int16_t>& v) {
    int p = 0;
    for (std::int16_t s : v) p = std::max(p, s < 0 ? -int(s) : int(s));
    return p;
}

void cdda(const fs::path& files, const std::vector<std::uint8_t>& sounds) {
    std::vector<std::uint8_t> musicd, gamed;
    CHECK(read_file(files / "MUSICD.BIN", musicd));
    CHECK(read_file(files / "GAMED.BIN", gamed));
    if (musicd.empty() || gamed.empty()) return;
    bool ef = false, ef_dry = false, ef0 = false;
    // MUSICD's pan table 1: slots 16/17 at level 0, slots 14/15 (EFREG14/15 = EXTS through entry 0's program) at
    // level 3. CD-DA is heard through the DSP only: wet it sounds, dry (no DSP) it is silent.
    const auto wet1 = cdda_render(sounds, musicd, 0xAE0601FFu, true, ef);
    const auto dry1 = cdda_render(sounds, musicd, 0xAE0601FFu, false, ef_dry);
    CHECK(ef);
    CHECK(!ef_dry);
    CHECK(peak_of(wet1) > 0);
    CHECK_EQ(peak_of(dry1), 0);
    // MUSICD's pan table 0 gives the CD-DA no level anywhere (EFREG14 is computed, not returned).
    const auto wet0 = cdda_render(sounds, musicd, 0xAE0600FFu, true, ef0);
    CHECK(ef0);
    CHECK_EQ(peak_of(wet0), 0);
    // GAMED's pan table 0: the direct path at level 4, slots 14/15 at 0: wet and dry give the same output (the
    // program's EXTS pass-through is not returned, so nothing is counted twice), and it is not silent.
    bool g = false, g_dry = false;
    const auto gwet = cdda_render(sounds, gamed, 0xAE0600FFu, true, g);
    const auto gdry = cdda_render(sounds, gamed, 0xAE0600FFu, false, g_dry);
    CHECK(g);
    CHECK(gwet == gdry);
    CHECK(peak_of(gwet) > 0);
    std::printf("titan data: CD-DA MUSICD pan 1 wet peak %d (dry %d), pan 0 peak %d; GAMED pan 0 peak %d (wet = dry)\n",
                peak_of(wet1), peak_of(dry1), peak_of(wet0), peak_of(gwet));
}

// Question 5: does OVERD's AE1000FF end? Its list loops back to sample data with no delay (titan_seq.cpp): the 68000
// would stay in timer A's handler for good. The port finds the loop on its first tick, the driver takes nothing more
// (a later post stays in the mailbox), and rendering goes on (bounded).
void overd_hang(const fs::path& files, const std::vector<std::uint8_t>& sounds) {
    std::vector<std::uint8_t> overd;
    CHECK(read_file(files / "OVERD.BIN", overd));
    if (overd.empty()) return;
    std::vector<std::uint8_t> ram(kSoundRamSize, 0);
    std::copy(sounds.begin(), sounds.end(), ram.begin());
    std::copy(overd.begin(), overd.end(), ram.begin() + 0x3000);
    Driver d(ram.data());
    d.start();
    post(ram, 0x10, 0x00);
    d.service();
    CHECK(!d.titan_hung());
    d.advance(2000);  // a few timer A ticks
    CHECK(d.titan_hung());
    post(ram, 0x11, 0x00);
    d.service();
    d.advance(4410);
    CHECK_EQ(ram[0x2C21], 0x11);  // not taken
    // A reset (SNDON again) brings the driver back.
    d.start();
    CHECK(!d.titan_hung());
    std::printf("titan data: OVERD AE1000FF hangs the driver (as the 68000), bounded\n");
}

int main() {
    // HORNET_DISC_FILES points at the extracted files from a worktree (tools/extract_disc.py writes local/disc/files).
    const char* env = std::getenv("HORNET_DISC_FILES");
    const fs::path files = env && *env ? fs::path(env) : fs::path(SPE_SOURCE_DIR) / "local" / "disc" / "files";
    std::vector<std::uint8_t> sounds, gamed;
    if (!read_file(files / "SOUNDS.BIN", sounds) || !read_file(files / "GAMED.BIN", gamed)) {
        std::printf("skipped: no SOUNDS.BIN / GAMED.BIN in local/disc/files\n");
        return 77;
    }
    const std::uint32_t kGamedBase = 0x3000;
    CHECK(sounds.size() <= kGamedBase);
    CHECK(kGamedBase + gamed.size() <= kSoundRamSize);
    if (spe::test::failures) return spe::test::result();

    std::vector<std::uint8_t> ram(kSoundRamSize, 0);
    std::copy(sounds.begin(), sounds.end(), ram.begin());
    std::copy(gamed.begin(), gamed.end(), ram.begin() + kGamedBase);

    Driver d(ram.data());
    d.start();
    CHECK(d.titan());  // the "Titan" ID at 0x111 of SOUNDS.BIN
    if (!d.titan()) return spe::test::result();

    // Three sound starts (index 0x11 with variants 0, 3, 1): each posted and taken in one service pass.
    const std::uint8_t starts[3][2] = {{0x11, 0x00}, {0x11, 0x03}, {0x11, 0x01}};
    for (const auto& s : starts) {
        post(ram, s[0], s[1]);
        d.service();
    }
    CHECK_EQ(ram[0x2D8C], 0);  // the queue drained

    // Advance half a second of fields (22050 samples at 44.1 kHz) and count the voices keyed.
    d.advance(22050);
    int keyed = 0;
    for (std::uint32_t i = 0; i < 32; ++i)
        if (ram[0x2600 + 16 * i + 2] & 0x40) ++keyed;
    CHECK(keyed > 0);

    // The rendered output is not silent.
    std::vector<std::int16_t> buf(d.available() * 2);
    const std::size_t n = d.take(buf.data(), d.available());
    int peak = 0;
    for (std::size_t i = 0; i < n * 2; ++i) {
        const int a = buf[i] < 0 ? -buf[i] : buf[i];
        if (a > peak) peak = a;
    }
    CHECK(peak > 0);
    std::printf("titan data: %d voice(s) keyed, peak %d over %zu frames\n", keyed, peak, n);

    control_records(sounds, gamed);
    effects(files, sounds);
    cdda(files, sounds);
    overd_hang(files, sounds);
    return spe::test::result();
}
