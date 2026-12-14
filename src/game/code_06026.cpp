// 0x06026000-0x06026FFF.
#include "game/functions.h"
#include "game/fine.h"
#include "game/fixed.h"
#include "game/game.h"

namespace spe::game {

namespace {

// The shared body of 0x06026362 and 0x0602648e: for `count` 8-byte entries from `base`, the halfword at +6 (minus 0x8a)
// selects what is set in the pad words 0x06060d2a / 0x06060d34: 0, 1 clear the first; 2, 3 clear the second; 4..7 set
// the first to 0x8000; 8..11 set the second to 0x8000; others change nothing.
void pad_defaults(std::uint32_t base, std::uint32_t count) {
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t key = std::uint32_t(G<ushort>(base + i * 8 + 6).get()) - 0x8a;
        if (key < 2) G<ushort>(0x06060d2a) = 0;
        else if (key < 4) G<ushort>(0x06060d34) = 0;
        else if (key < 8) G<ushort>(0x06060d2a) = 0x8000;
        else if (key < 12) G<ushort>(0x06060d34) = 0x8000;
    }
}

}  // namespace

// 0x06026110: the key assignment's first check (every mode select frame): the states 0x06061198 / 0x06061199 are
// cleared and, once only (flag byte 0x06060d78), both pads' tables are made: the functions' bits halfwords
// (0x060610bc records, both pointers) cleared; when any saved pad-1 assignment (0x06060d7c[i].a) is set, pad 1's
// table is rebuilt from them (0x06025070), else each function's saved bits get the mask of the button whose default
// code (0x06060f2c records) is the function's; then the same for pad 2 (0x06060d7c[i].b, 0x06025148, 0x0606107c).
void f_06026110() {
    G<byte>(0x06061198) = 0;
    G<byte>(0x06061199) = 0;
    if (G<byte>(0x06060d78).get() != 0) return;
    G<byte>(0x06060d78) = 1;
    for (std::uint32_t i = 0; i < 14; ++i) {
        const std::uint32_t f = 0x060610bc + ((i * 12) & 0xff);
        G<ushort>(G<uint>(f).get()) = 0;
        G<ushort>(G<uint>(f + 4).get()) = 0;
    }
    // Pad 1, then pad 2: `saved` the offset of the pointer in the 0x06060d7c records, `table` / `count` the buttons.
    for (int pad = 0; pad < 2; ++pad) {
        const std::uint32_t saved = pad == 0 ? 0 : 4;
        const std::uint32_t table = pad == 0 ? 0x06060f2c : 0x0606107c;
        const std::uint32_t count = pad == 0 ? 10 : 8;
        bool any = false;
        for (std::uint32_t i = 0; i < 14 && !any; ++i)
            any = G<ushort>(G<uint>(0x06060d7c + i * 8 + saved).get()).get() != 0;
        if (any) {
            if (pad == 0) f_06025070();
            else {
                f_06025148();
                return;
            }
            continue;
        }
        for (std::uint32_t i = 0; i < 14; ++i) {
            const std::uint32_t f = 0x060610bc + ((i * 12) & 0xff);
            for (std::uint32_t k = 0; k < count; ++k)
                if (G<ushort>(table + k * 8 + 6).get() == G<ushort>(f + 8).get())
                    G<ushort>(G<uint>(0x06060d7c + i * 8 + saved).get()) = G<ushort>(table + k * 8 + 4).get();
        }
    }
}

// 0x06026362: the pad defaults (above) over the 10 entries at 0x06060f2c.
void f_06026362() { pad_defaults(0x06060f2c, 10); }

// 0x0602648e: the pad defaults over the 8 entries at 0x0606107c.
void f_0602648e() { pad_defaults(0x0606107c, 8); }

namespace {

// The shared body of 0x060262c0 and 0x060263ec: the key assign editor's notes of which pedal and gear functions the
// buttons other than `skip` hold. 0x06089ed6 and 0x06089ed4 cleared; then for each of `count` button records (8 bytes
// from `base`) but `skip`, the code at +6 minus 0x8a: 0, 1 set 0x06089ed6 = 1; 2, 3 set 0x06089ed4 = 1; 4..7 set
// 0x06089ed6 = 2; 8..11 set 0x06089ed4 = 2.
void key_notes(std::uint32_t base, std::uint32_t count, std::uint32_t skip) {
    G<ushort>(0x06089ed6) = 0;
    G<ushort>(0x06089ed4) = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (i == (skip & 0xffff)) continue;
        const std::uint32_t key = std::uint32_t(G<ushort>(base + i * 8 + 6).get()) - 0x8a;
        if (key < 2) G<ushort>(0x06089ed6) = 1;
        else if (key < 4) G<ushort>(0x06089ed4) = 1;
        else if (key < 8) G<ushort>(0x06089ed6) = 2;
        else if (key < 12) G<ushort>(0x06089ed4) = 2;
    }
}

// The key assign's decide-or-cancel line: the cell of line `line` (0x06089eda, 18 or 20), column 17, on table 8.
int choice_cell(std::uint32_t line) { return int((line * 0x40 + 17) * 2); }

}  // namespace

// 0x060262c0: the notes over the standard pad's 10 buttons (0x06060f2c). The SH-2 leaves r0 as it was; 0 here.
uint f_060262c0(uint param_1) {
    key_notes(0x06060f2c, 10, param_1);
    return 0;
}

// 0x060263ec: the notes over the other pad's 8 buttons (0x0606107c).
uint f_060263ec(uint param_1) {
    key_notes(0x0606107c, 8, param_1);
    return 0;
}

// 0x06026518: the key assign's TYPE arrows at 0x2a0 and 0x2b4 on table 8: blank (0x06059128) while bit 2 of the
// frame counter `n` is set, else the arrow records 0x06063b80 and 0x06063b88 (+0x7000).
void f_06026518(uint param_1) {
    if ((param_1 & 4) != 0) {
        f_060284ae(8, 0x2a0, 0x90, P<char>(0x06059128));
        f_060284ae(8, 0x2b4, 0x90, P<char>(0x06059128));
        return;
    }
    f_06028400(8, Ptr<short>(G<uint>(0x06063b80)), 0x2a0, int(G<uint>(0x06063b84).get()) + 0x7000);
    f_06028400(8, Ptr<short>(G<uint>(0x06063b88)), 0x2b4, int(G<uint>(0x06063b8c).get()) + 0x7000);
}

// 0x060266cc: key assign state 5, decide or cancel TYPE E's edit: the two choices' texts (0x0605912c at 0x926,
// 0x06059134 at 0xa26). A, C or Start (0xe00) takes the cursor's choice (0x06089eda line 18: decide, 0x06089ed8 = 1;
// else cancel, 0) and B alone cancels: state 6, the cursor blanked and the texts redrawn (0x0605913c, 0x06059144).
// Up / Down (alone) move the cursor two lines (blanking it first), kept to lines 18 and 20. Then the cursor (the arrow
// record 0x06063b88, +0x7000) blinks on bit 2 of the frame counter 0x06089ec6.
undefined4 f_060266cc() {
    const std::uint32_t line = 0x06089eda;
    f_060284ae(8, 0x926, 0x90, P<char>(0x0605912c));
    f_060284ae(8, 0xa26, 0x90, P<char>(0x06059134));
    const std::uint16_t edge = G<ushort>(0x06063d9a);
    if (edge != 0) {
        const bool decide = (edge & 0xe00) != 0;
        if (decide || edge == 0x100) {
            G<ushort>(0x06089ed8) = (decide && G<ushort>(line).get() == 18) ? 1 : 0;
            G<byte>(0x06061198) = 6;
            f_060284ae(8, choice_cell(G<ushort>(line)), 0x90, P<char>(0x06059128));
            f_060284ae(8, 0x926, 0x90, P<char>(0x0605913c));
            f_060284ae(8, 0xa26, 0x90, P<char>(0x06059144));
            return 0;
        }
        if (edge == 0x1000) {
            f_060284ae(8, choice_cell(G<ushort>(line)), 0x90, P<char>(0x06059128));
            G<ushort>(line) = ushort(G<ushort>(line).get() - 2);
        }
        if (edge == 0x2000) {
            f_060284ae(8, choice_cell(G<ushort>(line)), 0x90, P<char>(0x06059128));
            G<ushort>(line) = ushort(G<ushort>(line).get() + 2);
        }
        if (G<ushort>(line).get() > 20) G<ushort>(line) = 18;
        if (G<ushort>(line).get() < 18) G<ushort>(line) = 20;
    }
    if ((G<ushort>(0x06089ec6).get() & 4) != 0) {
        f_060284ae(8, choice_cell(G<ushort>(line)), 0x90, P<char>(0x06059128));
        return 0;
    }
    f_06028400(8, Ptr<short>(G<uint>(0x06063b88)), choice_cell(G<ushort>(line)), int(G<uint>(0x06063b8c).get()) + 0x7000);
    return 0;
}

// 0x06026590: sets up the pad mapping for device `mode` (a pad type `kind`: 0xa9 picks the first table, anything else
// the second). The 14 pad-cell pairs at 0x060610bc (12-byte records, two pointers) are cleared; for mode 4 the
// defaults (0x06026362 / 0x0602648e) are applied; then the entries of the mode's list (0x06061170[mode] with 10
// entries, or 0x06061184[mode] with 8, 8 bytes each: pointer, mask) that have a pointer OR their mask into it; for
// mode 4 each record's first pointer then gets the halfword its second points at.
void f_06026590(char mode, short kind) {
    const bool first = ushort(kind) == 0xa9;
    for (std::uint32_t r = 0x060610bc; r < 0x06061164; r += 12) {
        G<ushort>(G<uint>(r + 4).get()) = 0;
        G<ushort>(G<uint>(r).get()) = 0;
    }
    if (mode == 4) {
        if (first) f_06026362();
        else f_0602648e();
    }
    const std::uint32_t list = G<uint>((first ? 0x06061170u : 0x06061184u) + std::uint32_t(std::int32_t(mode)) * 4);
    const std::uint32_t limit = first ? 0x50 : 0x40;
    for (std::uint32_t off = 0; off < limit; off += 8) {
        if (G<uint>(list + off).get() == 0) continue;
        const std::uint32_t cell = G<uint>(list + off).get();
        G<ushort>(cell) = ushort(G<ushort>(cell).get() | G<ushort>(list + off + 4).get());
    }
    if (mode == 4) {
        for (std::uint32_t r = 0x060610bc; r < 0x06061164; r += 12)
            G<ushort>(G<uint>(r).get()) = G<ushort>(G<uint>(r + 4).get()).get();
    }
}

namespace {

// One course's song for the karaoke text: `lines` lines; line n starts at 3 x the word start[n] (frames of
// 0x0607864c); its text is texts[index[n]] (index: signed bytes) and character i of it is due at 3 x (start[n] +
// chars[row + i]) (signed bytes, -1 ends the line, at most `width`); the row of index k is k * 32 on course 0,
// (k * 36) as a word on course 1 and (k * 25) & 0xff (mulu.w, extu.b) on course 2.
struct Song {
    int lines;
    std::uint32_t start, index, texts, chars;
    int width;
};
constexpr Song kSongs[3] = {
    {0x36, 0x060597b8, 0x060591ba, 0x060611fc, 0x060595d8, 0x20},
    {0x3a, 0x060591f0, 0x0605914c, 0x0606119c, 0x06059266, 0x24},
    {0x34, 0x0605956e, 0x06059186, 0x060611dc, 0x060594a6, 0x19},
};

std::uint32_t song_row(std::uint32_t course, std::int8_t k) {
    if (course == 0) return std::uint32_t(std::int32_t(k) * 32);
    if (course == 1) return std::uint32_t(std::int32_t(std::int16_t(std::int32_t(k) * 36)));
    return ((std::uint32_t(std::uint16_t(k)) * 25) & 0xffff) & 0xff;
}

}  // namespace

// 0x060268b0: the karaoke text on screen 12, row 0xc04 (enabled by 0x0605ab18). `reset` (r4, as a word) non-zero
// clears the line 0x06061238, the character 0x0606123a, the flags 0x0606123c / 0x0606123e and the clock 0x0607864c.
// Otherwise, by the course's song (kSongs): when the clock reaches the next line's start, the row is blanked
// (0x06059826, palette 0xf000), the line counts up, the character goes to 0 and its text is written (0xf000); after
// the last line, at the end word, the row is blanked, the line and character go to 0 and the clock restarts
// (0x0606123e). Then the line's characters that are due are lit one by one (0x06026ca4).
void f_060268b0(short reset) {
    if (reset != 0) {
        G<ushort>(0x0606123c) = 0;
        G<ushort>(0x0606123a) = 0;
        G<ushort>(0x06061238) = 0;
        G<ushort>(0x0606123e) = 0;
        G<uint>(0x0607864c) = 0;
        return;
    }
    const std::uint32_t course = G<uint>(0x0607ead8);
    if (course <= 2) {
        const Song& s = kSongs[course];
        const auto line = [] { return int(G<short>(0x06061238).get()); };
        const auto due = [&](int n, int extra) {
            const std::uint32_t at = std::uint32_t(int(G<short>(s.start + std::uint32_t(n) * 2).get()) + extra) * 3;
            return G<uint>(0x0607864c).get() >= at;
        };
        if (line() < s.lines) {
            if (due(line(), 0)) {
                G<short>(0x06061238) = short(line() + 1);
                G<short>(0x0606123a) = 0;
                f_060283e0(0xc, 0xc04, -0x1000, Ptr<char>(0x06059826));  // 0xf000
                G<short>(0x0606123c) = 1;
            }
        } else if (line() == s.lines && due(line(), 0)) {
            f_060283e0(0xc, 0xc04, -0x1000, Ptr<char>(0x06059826));
            G<short>(0x06061238) = 0;
            G<short>(0x0606123a) = 0;
            G<short>(0x0606123e) = 1;
        }
        const auto text = [&] {
            const std::int8_t k = std::int8_t(G<byte>(s.index + std::uint32_t(line() - 1)).get());
            return G<uint>(s.texts + std::uint32_t(std::int32_t(k) * 4)).get();
        };
        if (G<short>(0x0606123c).get() != 0) f_060283e0(0xc, 0xc04, -0x1000, Ptr<char>(text()));
        G<short>(0x0606123c) = 0;
        if (line() > 0) {
            for (;;) {
                const std::int8_t k = std::int8_t(G<byte>(s.index + std::uint32_t(line() - 1)).get());
                const int pos = G<short>(0x0606123a);
                const std::int8_t c =
                    std::int8_t(G<byte>(s.chars + song_row(course, k) + std::uint32_t(pos)).get());
                if (!due(line() - 1, c) || c == -1) break;
                if (pos >= s.width) break;
                f_06026ca4(int(text()), short(pos));
                G<short>(0x0606123a) = short(pos + 1);
            }
        }
    }
    if (G<short>(0x0606123e).get() != 0) {
        G<uint>(0x0607864c) = 0;
        G<short>(0x0606123e) = 0;
    }
}

// 0x06026ca4: lights character `pos` of the text `text`: a one-character string (on the stack) at cell
// (pos + 0x602) * 2 of screen 12, palette 0xe000.
void f_06026ca4(int text, short pos) {
    SatStack frame;
    const Ptr<char> one = frame.alloc<char>(2);
    G<byte>(one.addr) = G<byte>(std::uint32_t(text) + std::uint32_t(int(pos))).get();
    G<byte>(one.addr + 1) = 0;
    f_060283e0(0xc, (int(pos) + 0x602) * 2, -0x2000, one);  // 0xe000
}

// 0x06026ce0: the frame wait. Sets the frame flag 0x060635c4 and spins until a vblank handler clears it (the
// vblank-in handler in VDP1 mode 0, otherwise the vblank-out handler once the scene's field count is reached), then
// stores the spin count at 0x0605a010.
// The port waits by interrupt halves, in the order they come (vblank-out, then vblank-in), so a wait ends in the
// half that clears the flag. The SH-2 spin count measures idle time and cannot be reproduced: the port stores the
// number of halves waited (debt: 0x06018320 tests its low 6 bits; masked in tools/oracle/ram_masks.tsv).
void f_06026ce0() {
    G<int>(0x060635c4) = 1;
    frame_wait_finish();
}

// The frame wait's loop, also where a snapshot taken at a frame point (in the host hook during the wait) goes on
// from: the halves still to come, in order, until the frame flag clears.
void frame_wait_finish() {
    sat::Machine& m = sat::machine();
    int halves = 0;
    while (G<int>(0x060635c4).get() != 0) {
        if (!m.vblank_out_done) m.vblank_out();
        else m.vblank();
        ++halves;
    }
    G<int>(0x0605a010) = halves;
}

// 0x06026dbc: pushes the matrix stack: the current matrix (12 words, 0x06089edc) is copied 0x30 bytes up and that copy
// becomes the current one.
void f_06026dbc() {
    const std::uint32_t cur = G<uint>(0x06089edc);
    G<uint>(0x06089edc) = cur + 0x30;
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(cur + 0x30 + i * 4) = G<uint>(cur + i * 4).get();
}

// 0x06026df8: pops the matrix stack: the current-matrix pointer 0x06089edc drops 0x30 bytes.
void f_06026df8() { G<uint>(0x06089edc) = G<uint>(0x06089edc).get() - 0x30; }

// 0x06026e02: resets the master matrix stack: the current-matrix pointer 0x06089edc points at 0x06089ee0 and that
// 12-word matrix (the words at +0, +0x10 and +0x20 are 1.0 = 0x10000, the rest 0) is the identity.
void f_06026e02() {
    G<uint>(0x06089edc) = 0x06089ee0;
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(0x06089ee0 + i * 4) = i % 4 == 0 ? 0x10000 : 0;
}

// 0x06026e0c: sets the current matrix to the identity (1.0 = 0x10000 on the diagonal of the 3x3 part, the translation
// words +0x24..+0x2c 0).
void f_06026e0c() {
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(cur + i * 4) = (i == 0 || i == 4 || i == 8) ? 0x10000 : 0;
}

// 0x06026e2e: translates the current matrix by (x, y, z) in its own frame: translation word i (+0x24 + 4 * i) gets the
// product of the row i of the 3x3 part with the vector added (16.16). The vector is left at 0x0608a4e0.
void f_06026e2e(uint x, uint y, uint z) {
    G<uint>(0x0608a4e0) = x;
    G<uint>(0x0608a4e4) = y;
    G<uint>(0x0608a4e8) = z;
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 3; ++i) {
        std::int64_t acc = 0;
        for (std::uint32_t j = 0; j < 3; ++j) acc += std::int64_t(G<int>(0x0608a4e0 + j * 4).get()) * G<int>(cur + i * 12 + j * 4).get();
        G<int>(cur + 0x24 + i * 4) = G<int>(cur + 0x24 + i * 4).get() + int(std::uint32_t(std::uint64_t(acc) >> 16));
    }
}

// 0x06026e60: scales the current matrix: the words 0..2 of the 3x3 part by `sx`, 3..5 by `sy` and 6..8 by `sz` (16.16).
uint f_06026e60(int sx, int sy, int sz) {
    const std::uint32_t cur = G<uint>(0x06089edc);
    const int s[3] = {sx, sy, sz};
    for (std::uint32_t row = 0; row < 3; ++row)
        for (std::uint32_t col = 0; col < 3; ++col) {
            const std::uint32_t a = cur + (row * 3 + col) * 4;
            G<uint>(a) = f_06027552(G<int>(a).get(), s[row]);
        }
    return 0;
}

// 0x06026e94: turns the current matrix about its first axis by `angle`: each row (3 words) gets (w0, c * w1 - s * w2,
// s * w1 + c * w2) (16.16). The cosine and sine are left at 0x0608a4e0.. as (c, -s, s, c).
void f_06026e94(int angle) {
    f_06027358(angle, Ptr<undefined4>(0x0608a4e8), Ptr<undefined4>(0x0608a4e0));
    fine::turn(angle, 0x0608a4e8, 0x0608a4e0);  // (the enhanced picture's draw: game/fine.h)
    const int c = G<int>(0x0608a4e0).get(), s = G<int>(0x0608a4e8).get();
    G<int>(0x0608a4e4) = -s;
    G<int>(0x0608a4ec) = c;
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 3; ++i) {
        const std::uint32_t row = cur + 4 + i * 12;
        const std::int64_t w1 = G<int>(row).get(), w2 = G<int>(row + 4).get();
        const std::int64_t a = std::int64_t(c) * w1 + std::int64_t(-s) * w2;
        const std::int64_t b = std::int64_t(s) * w1 + std::int64_t(c) * w2;
        G<int>(row) = int(std::uint32_t(std::uint64_t(a) >> 16));
        G<int>(row + 4) = int(std::uint32_t(std::uint64_t(b) >> 16));
    }
}

// 0x06026ede: rotates the current matrix about the vertical axis by `angle` (65536 = a full turn): the cosine and sine
// (0x06027358) are left at 0x0608a4e0.. as (c, s, -s, c) and each row (3 words) of the 3x3 part gets its words 0 and 2
// turned: (c * w0 + s * w2, w1, -s * w0 + c * w2) in 16.16. (The multiply-accumulate saturation, status bit S, is
// never set by the game.)
void f_06026ede(int angle) {
    f_06027358(angle, Ptr<undefined4>(0x0608a4e4), Ptr<undefined4>(0x0608a4e0));
    fine::turn(angle, 0x0608a4e4, 0x0608a4e0);
    const int c = G<int>(0x0608a4e0).get(), s = G<int>(0x0608a4e4).get();
    G<int>(0x0608a4e8) = -s;
    G<int>(0x0608a4ec) = c;
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 3; ++i) {
        const std::uint32_t row = cur + i * 12;
        const std::int64_t w0 = G<int>(row).get(), w2 = G<int>(row + 8).get();
        const std::int64_t a = std::int64_t(c) * w0 + std::int64_t(s) * w2;
        const std::int64_t b = std::int64_t(-s) * w0 + std::int64_t(c) * w2;
        G<int>(row) = int(std::uint32_t(std::uint64_t(a) >> 16));
        G<int>(row + 8) = int(std::uint32_t(std::uint64_t(b) >> 16));
    }
}

// 0x06026f2a: turns the current matrix about its third axis by `angle`: each row gets (c * w0 - s * w1, s * w0 + c * w1,
// w2) (16.16); the cosine and sine are left at 0x0608a4e0.. as (c, -s, s, c).
void f_06026f2a(int angle) {
    f_06027358(angle, Ptr<undefined4>(0x0608a4e8), Ptr<undefined4>(0x0608a4e0));
    fine::turn(angle, 0x0608a4e8, 0x0608a4e0);
    const int c = G<int>(0x0608a4e0).get(), s = G<int>(0x0608a4e8).get();
    G<int>(0x0608a4e4) = -s;
    G<int>(0x0608a4ec) = c;
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 3; ++i) {
        const std::uint32_t row = cur + i * 12;
        const std::int64_t w0 = G<int>(row).get(), w1 = G<int>(row + 4).get();
        const std::int64_t a = std::int64_t(c) * w0 + std::int64_t(-s) * w1;
        const std::int64_t b = std::int64_t(s) * w0 + std::int64_t(c) * w1;
        G<int>(row) = int(std::uint32_t(std::uint64_t(a) >> 16));
        G<int>(row + 4) = int(std::uint32_t(std::uint64_t(b) >> 16));
    }
}

// 0x06026f72: multiplies the current matrix C by the matrix `m` (12 words, the 3x3 part then the translation), through
// the temporary at 0x0608a4f0: word 3i+j = (row i of C . column j of m) >> 16, the translation word i = (row i of C .
// m's translation) >> 16 + C's translation word i (16.16, mac.l sums of 64 bits; the S bit is never set by the game).
void f_06026f72(Ptr<uint> param_1) {
    const std::uint32_t cur = G<uint>(0x06089edc);
    const std::uint32_t m = param_1.addr;
    for (std::uint32_t i = 0; i < 3; ++i)
        for (std::uint32_t j = 0; j < 3; ++j) {
            std::int64_t acc = 0;
            for (std::uint32_t k = 0; k < 3; ++k)
                acc += std::int64_t(G<int>(cur + (i * 3 + k) * 4).get()) * G<int>(m + (k * 3 + j) * 4).get();
            G<int>(0x0608a4f0 + (i * 3 + j) * 4) = sh2::mid(acc);
        }
    for (std::uint32_t i = 0; i < 3; ++i) {
        std::int64_t acc = 0;
        for (std::uint32_t k = 0; k < 3; ++k)
            acc += std::int64_t(G<int>(cur + (i * 3 + k) * 4).get()) * G<int>(m + 0x24 + k * 4).get();
        G<int>(0x0608a4f0 + 0x24 + i * 4) = sh2::mid(acc) + G<int>(cur + 0x24 + i * 4).get();
    }
    for (std::uint32_t i = 0; i < 12; ++i) G<uint>(cur + i * 4) = G<uint>(0x0608a4f0 + i * 4).get();
}

// 0x06026ffc: transforms the 3-word vector at `src` by the current matrix into `dst`: dst[i] = (the row i of the 3x3 part
// . src) >> 16 + the translation word i (+0x24 + i * 4), through the temporary at 0x0608a520.
void f_06026ffc(Ptr<uint> src, Ptr<int> dst) {
    const std::uint32_t cur = G<uint>(0x06089edc);
    for (std::uint32_t i = 0; i < 3; ++i) {
        std::int64_t acc = 0;
        for (std::uint32_t j = 0; j < 3; ++j) acc += std::int64_t(G<int>(src.addr + j * 4).get()) * G<int>(cur + i * 12 + j * 4).get();
        G<int>(0x0608a520 + i * 4) = int(std::uint32_t(std::uint64_t(acc) >> 16)) + G<int>(cur + 0x24 + i * 4).get();
    }
    for (std::uint32_t i = 0; i < 3; ++i) G<uint>(dst.addr + i * 4) = G<uint>(0x0608a520 + i * 4).get();
}

}  // namespace spe::game
