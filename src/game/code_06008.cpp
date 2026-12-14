// 0x06008000-0x06008FFF: the scene handlers of the table at 0x0600307c (D0002).
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x060081f4: the player's gear-shift / boost kick (object 0x0607e944, flags byte at +0). While the kick counter +0xb8
// runs (0x0607ebd4 = 0x46): it counts down, +0x1d8 gets the signed halfword of the curve (0x0604540c, or 0x0604546c
// when flag 0x40 is clear) at index 0x30 - counter, negated unless +0x1dc is negative, and +0xc drops by 0xe3. When
// idle and the speed +8 is at least 20 with +0xbc clear, flag 0x10 or 0x20 starts it (+0xb8 = 0x30, +0x1dc = -1 or 1;
// the sound command 0x0601d5f4(0, 0xae111bff) when bit 0x20000 of 0x0607ebc4 is set). Last, flags 0x10 and 0x20 are
// cleared (bit fields of the word at the object, 0x06034f78).
void f_060081f4() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    // At 60 (D0007): the kick's count and its curve step once a tick, the yaw +0x1d8 moving to the tick's sample by
    // thirds (sub-step 2 holds it), its speed loss by thirds.
    sat::Machine::Rate& r = rate::state();
    if (rate::thirds() && !rate::full() && r.spin_diff != 0) {
        G<int>(obj + 0x1d8) = G<int>(obj + 0x1d8).get() + rate::third_of(r.spin_diff, rate::sub());
        if (rate::sub() == 2) G<int>(obj + 0x1d8) = r.spin_target, r.spin_diff = 0;
    }
    if (G<uint>(obj + 0xb8).get() != 0) {
        G<uint>(0x0607ebd4) = 0x46;
        G<int>(obj + 0xc) = G<int>(obj + 0xc).get() - rate::third(0xe3);
        if (rate::full()) {
            const std::uint32_t old = G<uint>(obj + 0xb8);
            G<uint>(obj + 0xb8) = old - 1;
            const std::uint32_t table = (G<byte>(obj).get() & 0x40) != 0 ? 0x0604540c : 0x0604546c;
            const int v = G<short>(table + (0x30 - old) * 2).get();
            const int target = G<int>(obj + 0x1dc).get() < 0 ? v : -v;
            if (rate::thirds()) {
                const int start = G<int>(obj + 0x1d8);
                r.spin_target = target;
                r.spin_diff = std::int16_t(std::uint16_t(target - start));
                G<int>(obj + 0x1d8) = start + rate::third_of(r.spin_diff, 0);
            } else {
                G<int>(obj + 0x1d8) = target;
            }
        }
    } else if (G<int>(obj + 8).get() >= 20 && G<uint>(obj + 0xbc).get() == 0) {
        const std::uint8_t flags = G<byte>(obj);
        if ((flags & 0x10) != 0 || (flags & 0x20) != 0) {
            G<uint>(obj + 0xb8) = 0x30;
            G<uint>(obj + 0x1dc) = (flags & 0x10) != 0 ? 0xffffffffu : 1u;
            if ((G<uint>(0x0607ebc4).get() & 0x20000) != 0) f_0601d5f4(0, 0xae111bff);
        }
    }
    f_06034f78(0, 0x0301, obj);
    f_06034f78(0, 0x0201, obj);
}

// 0x06008318: the current object's (0x0607e940) kick, as 0x060081f4 but for any object: while +0xb8 runs it counts down
// and +0x1d8 = the halfword of the curve 0x060453cc at the new count, negated unless +0x1dc is positive. When idle,
// with 0x0607ebd0 above 600 and +0xbc clear, flag 0x10 or 0x20 of the object's first byte starts it (+0xb8 = 0x20,
// +0x1dc = -1 or 1, 0x0607ebe0 = the object, +0xd4 = 40). Last, flags 0x10 and 0x20 are cleared (0x06034f78).
void f_06008318() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (!rate::full()) {
        // At 60 (D0007 step 9) the count, the start and the flags once a tick, on sub-step 0; between, the yaw +0x1d8
        // moves towards the next tick's sample by thirds.
        const std::uint32_t count = G<uint>(obj + 0xb8).get();
        if (count != 0) {
            const int a = G<short>(0x060453cc + count * 2).get(), b = G<short>(0x060453cc + (count - 1) * 2).get();
            const int v = a + (b - a) * rate::sub() / 3;
            G<int>(obj + 0x1d8) = G<int>(obj + 0x1dc).get() > 0 ? v : -v;
        }
        return;
    }
    if (G<uint>(obj + 0xb8).get() != 0) {
        const std::uint32_t count = G<uint>(obj + 0xb8).get() - 1;
        G<uint>(obj + 0xb8) = count;
        const int v = G<short>(0x060453cc + count * 2).get();
        G<int>(obj + 0x1d8) = G<int>(obj + 0x1dc).get() > 0 ? v : -v;
    } else if (G<int>(0x0607ebd0).get() > 600 && G<uint>(obj + 0xbc).get() == 0) {
        const std::uint8_t flags = G<byte>(obj);
        if ((flags & 0x10) != 0 || (flags & 0x20) != 0) {
            G<uint>(obj + 0xb8) = 0x20;
            G<uint>(obj + 0x1dc) = (flags & 0x10) != 0 ? 0xffffffffu : 1u;
            G<uint>(0x0607ebe0) = obj;
            G<ushort>(obj + 0xd4) = 40;
        }
    }
    f_06034f78(0, 0x0301, obj);
    f_06034f78(0, 0x0201, obj);
}

// 0x060085b8: the object's scripted-move timer (+0x1bc). While it runs: 0x0607ebd4 = 0x46; with +0xbc == 1 and flag
// 0x80 of the byte at +0x160, +0x28 = +0x30 and +0x1e4 = +0x1ec; 0x06008730 steps the script; and once the timer is
// below 2 the mode byte 0x06078654 is 4 when 0x0607ebc4 is 0x00200000, else 1.
void f_060085b8() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<int>(obj + 0x1bc).get() == 0) return;
    if (!rate::full()) return;  // (a script steps by ticks: its records are a tick's each; sub-step 0 at 60, D0007)
    G<uint>(0x0607ebd4) = 0x46;
    if (G<int>(obj + 0xbc).get() == 1 && (G<byte>(obj + 0x160).get() & 0x80) != 0) {
        G<uint>(obj + 0x28) = G<uint>(obj + 0x30).get();
        G<uint>(obj + 0x1e4) = G<uint>(obj + 0x1ec).get();
    }
    f_06008730();
    if (G<int>(G<uint>(0x0607e940) + 0x1bc).get() <= 1)
        G<byte>(0x06078654) = G<uint>(0x0607ebc4).get() == 0x00200000 ? 4 : 1;
}

// 0x06008640: the current object's script trigger: when flag 0x08 of its first byte is set it is cleared and, with no
// script running (+0x1bc == 0), +0xd4 = 20 and a script is started (0x060086c0) from the record at 0x060453c4 (flag
// 0x00800000 of 0x0607ebc4) or the one in 0x060453b4 picked by bit 0 of 0x0607ebd0. A running script is stepped.
void f_06008640() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (!rate::full()) return;  // (a script steps by ticks: sub-step 0 at 60, as 0x060085b8; D0007 step 9)
    if ((G<byte>(obj).get() & 8) == 0) {
        if (G<int>(obj + 0x1bc).get() != 0) f_06008730();
        return;
    }
    G<byte>(obj) = byte(G<byte>(obj).get() & 0xf7);
    if (G<int>(obj + 0x1bc).get() != 0) {
        f_06008730();
        return;
    }
    G<ushort>(obj + 0xd4) = 20;
    if ((G<uint>(0x0607ebc4).get() & 0x800000) != 0) f_060086c0(G<uint>(0x060453c4));
    else f_060086c0(G<uint>(0x060453b4 + (G<uint>(0x0607ebd0).get() & 1) * 8));
}

// 0x06008460: the player's car (0x0607e944) is hit hard: unless its script runs (+0x1bc), the sound command 0xae1102ff
// (0x0601d5f4, type 0) when bit 0x20000 of 0x0607ebc4 is set, bit 0 of its byte +1 set, +0x214 = 0xcc, and the script
// of the record at 0x060453bc starts (0x060084ca). Returns the r2 the SH-2 leaves (its caller 0x06030fc0 compares it):
// `r2` unchanged when the script runs, else 0x060084ca's.
uint f_06008460(uint r2) {
    const std::uint32_t player = G<uint>(0x0607e944);
    if (G<int>(player + 0x1bc).get() != 0) return r2;
    if ((G<uint>(0x0607ebc4).get() & 0x20000) != 0) f_0601d5f4(0, 0xae1102ff);
    G<byte>(player + 1) = byte((G<byte>(player + 1).get() & 0xfe) | 1);
    G<uint>(player + 0x214) = 0xcc;
    return f_060084ca(G<uint>(0x060453bc).get());
}

// 0x06008418: the player's smaller wall hit: as 0x06008460 with the script record at 0x060453b4.
void f_06008418() {
    const std::uint32_t player = G<uint>(0x0607e944);
    if (G<int>(player + 0x1bc).get() != 0) return;
    if ((G<uint>(0x0607ebc4).get() & 0x20000) != 0) f_0601d5f4(0, 0xae1102ff);
    G<byte>(player + 1) = byte((G<byte>(player + 1).get() & 0xfe) | 1);
    G<uint>(player + 0x214) = 0xcc;
    f_060084ca(G<uint>(0x060453b4).get());
}

// 0x060084ca: the player's crash script: +0x1d4 counts the crashes, +0x1c4 is cleared and the script record `script`
// starts on the current object (0x060086c0). For the race's first object (0x06078900) in a race with bit 0x20000 of
// 0x0607ebc4 (and the flag byte 0x06078635 set or 0x0607ed8c clear) the crash view: cue 0x0605a016 = 3, 0x06078654 = 7,
// 0x06063e1c = 2, 0x06059f30 = 1, 0x06038bd4(8, 0), the view constants 0x06063e24..0x06063e34 and 0x0607866c = the low
// byte of +0x1bc. Returns the r2 the SH-2 leaves: the player pointer (not the first object), 0x20000 (no crash
// view) or 0x0607866c.
uint f_060084ca(uint script) {
    const std::uint32_t player = G<uint>(0x0607e944);
    G<int>(player + 0x1d4) = G<int>(player + 0x1d4).get() + 1;
    G<uint>(player + 0x1c4) = 0;
    f_060086c0(script);
    const std::uint32_t p = G<uint>(0x0607e944);
    if (p != 0x06078900) return p;
    if ((G<uint>(0x0607ebc4).get() & 0x20000) == 0) return 0x20000;
    if (G<byte>(0x06078635).get() == 0 && G<ushort>(0x0607ed8c).get() != 0) return 0x20000;
    G<ushort>(0x0605a016) = 3;
    G<byte>(0x06078654) = 7;
    G<uint>(0x06063e1c) = 2;
    G<uint>(0x06059f30) = 1;
    f_06038bd4(8, 0);
    G<uint>(0x06063e24) = 0x58000;
    G<uint>(0x06063e34) = 0xf300;
    G<uint>(0x06063e28) = 0x6e0000;
    G<uint>(0x06063e2c) = 0x100000;
    G<uint>(0x06063e30) = 0;
    G<byte>(0x0607866c) = byte(G<uint>(G<uint>(0x0607e944).get() + 0x1bc).get());
    return 0x0607866c;
}

// 0x060086c0: starts the script of the record `script` (a pointer to the steps and their count) on the current object:
// the two low bits of 0x0607ebd0 go to bits 0 and 1 of the field at +0x1c0 (0x06034f78), +0x1b8 = the steps,
// +0x1bc = the count, +0xbc and +0x208 = count - 40, the byte 0x0607ebec is incremented, and the first step runs.
void f_060086c0(uint script) {
    const std::uint32_t obj = G<uint>(0x0607e940);
    f_06034f78(G<uint>(0x0607ebd0).get() & 1, 0x0001, obj + 0x1c0);
    f_06034f78((G<uint>(0x0607ebd0).get() >> 1) & 1, 0x0101, obj + 0x1c0);
    G<uint>(obj + 0x1b8) = G<uint>(script).get();
    const std::uint32_t count = G<uint>(script + 4);
    G<uint>(obj + 0x1bc) = count;
    G<uint>(obj + 0xbc) = count - 40;
    G<uint>(obj + 0x208) = count - 40;
    G<byte>(0x0607ebec) = byte(G<byte>(0x0607ebec).get() + 1);
    f_06008730();
}

// 0x06008730: one step of the object's script (records of 12 bytes at +0x1b8: a word to +0x1b4, a halfword, and three
// halfwords giving +0x1c8, +0x1cc, +0x1d0, negated by the flags at +0x1c0: 0x40 negates the last two, 0x80 the first
// two). Counts down +0x1bc and +0xbc (+0xd4 = 10 when +0xbc reaches 10). For the player object (number 0x0607ebbc)
// +0x1c4 counts up (reset when the record's halfword is above 0x100) and, with the timer at 0, 0x0607866c is cleared
// and the cue 0x0605a016 set to 4 (in a race with the flag byte 0x06078635 or with 0x0607ed8c clear). With the
// timer at 0 the script outputs are zeroed.
void f_06008730() {
    const std::uint32_t obj = G<uint>(0x0607e940);
    if (G<int>(obj + 0x1bc).get() > 0) G<int>(obj + 0x1bc) = G<int>(obj + 0x1bc).get() - 1;
    if (G<int>(obj + 0xbc).get() > 0) G<int>(obj + 0xbc) = G<int>(obj + 0xbc).get() - 1;
    if (G<int>(obj + 0xbc).get() == 10) G<ushort>(obj + 0xd4) = 10;
    const std::uint32_t rec = G<uint>(obj + 0x1b8);
    G<uint>(obj + 0x1b8) = rec + 12;
    G<uint>(obj + 0x1b4) = G<uint>(rec).get();
    const int step = G<short>(rec + 4).get();
    const std::uint8_t flags = G<byte>(obj + 0x1c0);
    const int a = G<short>(rec + 6).get(), b = G<short>(rec + 8).get(), c = G<short>(rec + 10).get();
    if ((flags & 0x40) != 0) {
        G<int>(obj + 0x1c8) = a;
        G<int>(obj + 0x1cc) = -b;
        G<int>(obj + 0x1d0) = -c;
    } else if ((flags & 0x80) != 0) {
        G<int>(obj + 0x1c8) = -a;
        G<int>(obj + 0x1cc) = -b;
        G<int>(obj + 0x1d0) = c;
    } else {
        G<int>(obj + 0x1c8) = a;
        G<int>(obj + 0x1cc) = b;
        G<int>(obj + 0x1d0) = c;
    }
    if (G<uint>(obj + 4).get() == G<byte>(0x0607ebbc).get()) {
        G<int>(obj + 0x1c4) = G<int>(obj + 0x1c4).get() + 1;
        if (step > 0x100) G<uint>(obj + 0x1c4) = 0;
        if (G<int>(obj + 0x1bc).get() == 0) {
            G<byte>(0x0607866c) = 0;
            if (G<byte>(0x06078635).get() != 0 || G<ushort>(0x0607ed8c).get() == 0) G<ushort>(0x0605a016) = 4;
        }
    }
    if (G<int>(obj + 0x1bc).get() == 0) {
        G<uint>(obj + 0x1b4) = 0;
        G<uint>(obj + 0x1c8) = 0;
        G<uint>(obj + 0x1cc) = 0;
        G<uint>(obj + 0x1d0) = 0;
    }
}

// 0x060088cc: scene 0, the logo screens' set-up: the CD seek-and-pause (0x06018e70), the logo state and colours
// (0x0601c978), 0x06014884(4, 0xffff0000, 0), CD-DA 0x06018ddc(2, 2, 0), 0x060210f6; the scene word 0x0605ad10 goes
// to 1 and a frame is waited.
void f_060088cc() {
    f_06018e70();
    f_0601c978();
    f_06014884(4, 0xffff0000, 0);
    f_06018ddc(2, 2, 0);
    f_060210f6();
    G<uint>(0x0605ad10) = 1;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x0600890a: scene 1 (the SEGA and AM2 logos): a tail jump to 0x0601caee. Ghidra has no function here (reached only
// through the scene table), so its declaration in functions.h is hand-made.
void f_0600890a() { f_0601caee(); }

// 0x06008938: a scene's init (it ends by setting the scene word 0x0605ad10 to 3): clears the scene state, runs the
// sub-inits (0x06018a3c, 0x0600eb14, 0x06033aac, 0x0600a140; 0x0600330a when pad 2's word is 0), sets 0x0607ebcc
// (0x398, or 0x35c when 0x0607ead8 is 2), flags 0x40000000 in 0x0605b6d8 and waits a frame.
void f_06008938() {
    G<byte>(0x06078634) = 1;
    G<byte>(0x06078635) = 0;
    G<ushort>(0x0607ed8c) = 0;
    G<byte>(0x0607864b) = 0;
    f_06018a3c();
    f_0600eb14();
    f_06033aac();
    f_0600a140();
    if (G<short>(0x06063da0) == 0) f_0600330a();
    G<ushort>(0x06087804) = 0;
    G<uint>(0x0607ebcc) = 0x398;
    G<uint>(0x0607eae0) = 0;
    if (G<int>(0x0607ead8) == 2) G<uint>(0x0607ebcc) = 0x35c;
    f_0601ae80();
    G<uint>(0x0605b6d8) |= 0x40000000;
    G<uint>(0x0605ad10) = 3;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 4;
}

// 0x06008a18: scene 3, the attract-demo race's loop. The frame counter 0x0607ebcc counts down; 0x0600a1f6 runs. While it
// is not below 0 and the pad bit 0x800 of 0x06063d9a is clear, a frame of the race runs (0x06033bc8 on course 2, then
// 0x0601fd74, 0x0600de40, 0x0600a914, 0x060055bc, 0x0600338c(counter, 0x15), 0x0600bffc, 0x0601aeb6 while the counter
// is below 0x245) and the drawing 0x060078dc is a tail call. Otherwise the demo ends: at the counter's end the course
// number moves on (0, 1, 2, then 0 again), on the pad bit 0x06018e70 runs; then the scene word 0x0605ad10 is set to 4
// and the halfword 0x06087804 to 3.
void f_06008a18() {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    f_0600a1f6();
    if (G<int>(0x0607ebcc).get() >= 0 && (G<ushort>(0x06063d9a).get() & 0x800) == 0) {
        if (G<uint>(0x0607ead8) == 2) f_06033bc8();
        f_0601fd74();
        f_0600de40();
        f_0600a914();
        f_060055bc();
        f_0600338c(uint(G<int>(0x0607ebcc).get()), 0x15);
        f_0600bffc();
        if (G<int>(0x0607ebcc).get() < 0x245) f_0601aeb6();
        f_060078dc();
        return;
    }
    if (G<int>(0x0607ebcc).get() >= 0) {
        f_06018e70();
    } else {
        G<uint>(0x0607ead8) = G<uint>(0x0607ead8).get() + 1;
        if (G<uint>(0x0607ead8).get() >= 3) G<uint>(0x0607ead8) = 0;
    }
    G<uint>(0x0605ad10) = 4;
    G<ushort>(0x06087804) = 3;
}

// 0x06008b04: scene 6, the mode select's set-up: the CD seek-and-pause (0x06018e70), the scene word 0x0605ad10 to 7,
// the screen (0x060193f4), 0x060210f6, a frame waited and the cue 0x0605a016 = 3.
void f_06008b04() {
    f_06018e70();
    G<uint>(0x0605ad10) = 7;
    f_060193f4();
    f_060210f6();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
}

// 0x06008b34: scene 7, the mode select: its input (0x060196a4), its drawing (0x0601950c) and a frame waited.
void f_06008b34() {
    f_060196a4();
    f_0601950c();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x06008b78: scene 8, the options' set-up (mode select item 3): the scene word 0x0605ad10 to 9, the screen
// (0x060198e0), a frame waited and the cue 0x0605a016 = 3.
void f_06008b78() {
    G<uint>(0x0605ad10) = 9;
    f_060198e0();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
}

// 0x06008b9c: scene 9, the options: the input and the row handlers (0x06019a48), the rows redrawn (0x06019928) and a
// frame waited.
void f_06008b9c() {
    f_06019a48();
    f_06019928();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x06008bd8: scene 0xa, the ranking's set-up (mode select item 2): the scene word 0x0605ad10 to 0xb, the screen
// (0x0601b160), a frame waited and the cue 0x0605a016 = 3.
void f_06008bd8() {
    G<uint>(0x0605ad10) = 0xb;
    f_0601b160();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
}

// 0x06008bfc: scene 0xb, the ranking (0x0601b418); when it ends (a non-zero result) the scene word goes to 6, the
// mode select's set-up.
int f_06008bfc() {
    const int r0 = f_0601b418();
    if (r0 != 0) G<uint>(0x0605ad10) = 6;
    return r0;
}

// 0x06008c14: scene 0x1e, after the race end: the save (0x0601f8c0); saved, the scene goes to 4 (the title) or, with
// 0x0605e0a2 set, 7 (the mode select), and 0x0605e0a2 is cleared; on a save failure to 0x1f. The cue 0x0605a016 = 3.
// Returns r0 (the last value tested).
char f_06008c14() {
    char r0 = char(f_0601f8c0());
    if (r0 != 0) {
        r0 = char(G<byte>(0x0605e0a2).get());
        G<uint>(0x0605ad10) = r0 == 0 ? 4u : 7u;
        G<byte>(0x0605e0a2) = 0;
    } else {
        G<uint>(0x0605ad10) = 0x1f;
    }
    G<ushort>(0x0605a016) = 3;
    return r0;
}

// 0x06008c76: scene 0x1f, the save failure's message (0x0601f900); when it is left, the scene goes to 4 (display off
// and a frame waited) or, with 0x0605e0a2 set, 6, and 0x0605e0a2 is cleared.
uint f_06008c76() {
    if (f_0601f900() == 0) return 0;
    if (G<byte>(0x0605e0a2).get() == 0) {
        G<uint>(0x0605ad10) = 4;
        f_060149e0();
        f_06026ce0();
    } else {
        G<uint>(0x0605ad10) = 6;
    }
    G<byte>(0x0605e0a2) = 0;
    return 0;
}

// 0x06008ccc: scene 4, after the demo race: 0x06078644 = 0, 0x060149e0, a frame waited, the title screen's set-up
// (0x0601d2dc, 0x0601b074), the frame counter 0x0607ebcc = 600, 0x06086024 = 0, the scene word to 5, flag 0x40000000
// in 0x0605b6d8 and a second frame waited; the cue 0x0605a016 = 3, and 0x06018ff8 runs once when 0x0607864b is 1.
void f_06008ccc() {
    G<uint>(0x06078644) = 0;
    f_060149e0();
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    f_0601d2dc();
    f_0601b074();
    G<uint>(0x0607ebcc) = 600;
    G<uint>(0x06086024) = 0;
    G<uint>(0x0605ad10) = 5;
    G<uint>(0x0605b6d8) |= 0x40000000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
    if (G<byte>(0x0607864b).get() == 1) {
        f_06018ff8();
        G<byte>(0x0607864b) = 0;
    }
}

// 0x06008d74: scene 5, the title screen: 0x06078644 = 2 when pad 2's word 0x06063da0 is 0x70; the counter 0x0607ebcc
// counts down and below 0 the scene word goes to 0 (0x060149e0), as it does on the pad bit 0x100 of 0x06063d9a; the
// screen's step 0x0601d3c0 runs, flag 4 is set in 0x0605b6d8 and a frame is waited.
void f_06008d74() {
    if (G<ushort>(0x06063da0).get() == 0x70) G<uint>(0x06078644) = 2;
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() < 0) {
        G<uint>(0x0605ad10) = 0;
        f_060149e0();
    }
    if ((G<ushort>(0x06063d9a).get() & 0x100) != 0) {
        G<uint>(0x0605ad10) = 0;
        f_060149e0();
    }
    f_0601d3c0();
    G<uint>(0x0605b6d8) |= 4;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x06008e00: scene 12, the selection screens' set-up: the VDP1 reset (0x0600a0c0), their sound data (0x06018fa4), the
// scene word to 0xd, the screens' textures and colours (0x0600ec78), 0x060210f6, flag 0x40000000 in 0x0605b6d8, a
// frame waited, the cue 0x0605a016 = 3 and CD-DA track 5 (0x06018ddc(5, 5, 0xf)).
void f_06008e00() {
    f_0600a0c0();
    f_06018fa4();
    G<uint>(0x0605ad10) = 0xd;
    f_0600ec78();
    f_060210f6();
    G<uint>(0x0605b6d8) |= 0x40000000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
    f_06018ddc(5, 5, 0xf);
}

// 0x06008e48: scene 13, the selection screens (course, car, transmission): their frame (0x0600f424) while the counter
// 0x0607ebcc is not below 0, else the scene word goes to 0xe and a frame is waited; leaving the scene runs the CD
// seek-and-pause (0x06018e70).
void f_06008e48() {
    if (G<int>(0x0607ebcc).get() < 0) {
        G<uint>(0x0605ad10) = 0xe;
        f_06026ce0();
        G<uint>(0x06059f44) = 0;
    } else {
        f_0600f424();
    }
    if (G<uint>(0x0605ad10).get() != 0xd) f_06018e70();
}

// 0x06008ebc: scene 14, the race's set-up after the selection screens: the VDP1 reset (0x0600a0c0); one player
// (0x06078634 = 1, 0x06078635 = 0), 0x0607ed88 = 8; the view (0x06078648 = 0..3) from pad 1's held buttons against the
// four view keys 0x06078656..0x0607865c when 0x0607865e is 0x8000, 0x0605ad08 is 0 and the karaoke flag 0x0605ab18 is
// clear; the race set-up and course load (0x06018a3c), the ghost data (0x0601f784), 0x06078662 = 3 (4 for a second
// player), the race state reset (0x0600eb14), the car colours (0x06010a5c), 0x06033aac, the pit crews (0x060321c0),
// the counter 0x0607ebcc = 0x96, the course's camera (0x060054ea), the intro's camera (0x060120c8), the race screens'
// text (0x06005788, 0x0601e100), the karaoke text (0x060268b0(1)); then the scene word to 0xf, flag 0x40000000 in
// 0x0605b6d8, a frame waited, the cue 0x0605a016 = 3 and 0x0607864a = 0.
void f_06008ebc() {
    f_0600a0c0();
    G<byte>(0x06078635) = 0;
    G<byte>(0x06078634) = 1;
    G<uint>(0x0607ed88) = 8;
    if (G<ushort>(0x0607865e).get() == 0x8000 && G<uint>(0x0605ad08).get() == 0 && G<byte>(0x0605ab18).get() == 0) {
        const std::uint16_t held = G<ushort>(0x06063d98);
        if ((held & G<ushort>(0x06078656).get()) != 0) G<byte>(0x06078648) = 0;
        else if ((held & G<ushort>(0x06078658).get()) != 0) G<byte>(0x06078648) = 1;
        else if ((held & G<ushort>(0x0607865a).get()) != 0) G<byte>(0x06078648) = 2;
        else if ((held & G<ushort>(0x0607865c).get()) != 0) G<byte>(0x06078648) = 3;
    }
    f_06018a3c();
    f_0601f784();
    G<byte>(0x06078662) = 3;
    if (G<byte>(0x06078635).get() == 0 && G<ushort>(0x0607ed8c).get() != 0) G<byte>(0x06078662) = 4;
    f_0600eb14();
    f_06010a5c(G<byte>(0x0607ed91).get());
    f_06033aac();
    f_060321c0();
    G<uint>(0x0607ebcc) = 0x96;
    f_060054ea(G<uint>(0x0605e158 + G<uint>(0x0607ead8).get() * 4).get());
    f_060120c8();
    f_06005788();
    f_0601e100();
    if (G<byte>(0x0605ab18).get() != 0) f_060268b0(1);
    G<uint>(0x0605ad10) = 0xf;
    G<uint>(0x0605b6d8) |= 0x40000000;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    G<ushort>(0x0605a016) = 3;
    G<byte>(0x0607864a) = 0;
}

}  // namespace spe::game
