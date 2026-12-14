// 0x06009000-0x06009FFF: the race scene handlers 15-17 of the table at 0x0600307c (D0002).
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The race screen's common tail: the "REPLAY" / blank caption while a ghost plays (0x0607ed8c), the pause text
// 0x0605a1c8 at 0x82 of screen 8 while 0x06086030 is set.
void replay_caption() {
    if (G<ushort>(0x0607ed8c).get() != 0) f_060033e6();
}

void pause_text() {
    if (G<byte>(0x06086030).get() != 0) f_060283e0(8, 0x82, -0x1000, Ptr<char>(0x0605a1c8));  // 0xf000
}

}  // namespace

// 0x06009098: scene 15, the race intro: Start (0x800) leaves for scene 0x12 with 0x0607eacc = 15; the counter
// 0x0607ebcc counts down; the karaoke text (0x0605ab18); for each of the 0x06078634 cars driven here (with the ghost
// 0x06078635: the ghost car 0x06078b68 replays the record, the player 0x06078900 drives with the record index stepped
// back) the controls (0x060302c6), engine (0x0602eff0, 0x0602f0e8) and object update (0x0600de54), then course 0 goes
// to scene 0x10 once 0x0607ead0 is clear, the others (0x0600c302) when the counter reaches 0. Then the engine sound
// (0x0602f7ea, or 0x06034900 with 0x06083255), the intro camera (0x06012198), the view (0x0600bb94 and 0x060053ac with
// 0x06078654 = 1, else 0x060055bc), 0x0600bffc, the pause text and the frame end 0x060078dc.
void f_06009098() {
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        G<uint>(0x0607eacc) = 15;
        G<uint>(0x0605ad10) = 0x12;
    }
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<byte>(0x0605ab18).get() != 0) f_060268b0(0);
    replay_caption();
    for (std::uint8_t car = 0; car < G<byte>(0x06078634).get(); ++car) {
        if (G<byte>(0x06078635).get() != 0) {
            if (car == 0) {
                G<ushort>(0x0607ed8c) = 1;
                G<uint>(0x0607e944) = 0x06078b68;
                G<uint>(0x0607e940) = 0x06078b68;
            } else {
                G<ushort>(0x0607ed8c) = 0;
                G<uint>(0x0607e944) = 0x06078900;
                G<uint>(0x0607e940) = 0x06078900;
                // (On sub-step 0 at 60, D0007: the ghost's index moved by a tick there only.)
                if (rate::full()) G<int>(0x0607ed88) = G<int>(0x0607ed88).get() - 2;
            }
        }
        f_060302c6();
        f_0602eff0();
        f_0602f0e8();
        f_0600de54();
        if (G<uint>(0x0607ead8).get() == 0) {
            if (G<uint>(0x0607ead0).get() == 0) G<uint>(0x0605ad10) = 0x10;
        } else {
            f_0600c302();
            if (G<uint>(0x0607ebcc).get() == 0) G<uint>(0x0605ad10) = 0x10;
        }
    }
    if (G<byte>(0x06083255).get() == 0)
        f_0602f7ea();
    else
        f_06034900();
    f_06012198();
    if (G<byte>(0x06078654).get() == 1) {
        f_0600bb94();
        f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
    } else {
        f_060055bc();
    }
    f_0600bffc();
    pause_text();
    f_060078dc();
}

// 0x06009290: scene 16, the start: scene word 0x11, one more intro camera frame (0x06012198 on course 0, else
// 0x060121a8), 0x0605a016 = 4.
void f_06009290() {
    G<uint>(0x0605ad10) = 0x11;
    if (G<uint>(0x0607ead8).get() == 0)
        f_06012198();
    else
        f_060121a8();
    G<ushort>(0x0605a016) = 4;
}

// 0x060092d0: scene 17, the race: Start leaves for scene 0x12 with 0x0607eacc = 0x11; the race step (0x0600a33c);
// outside Saturn mode and while 0x0607ead0 is clear the time 0x0607eaac counts down and at 0 ends the race (0x060192ca,
// 0x06078638 = the player's +0x240, scene 0x18); bit 0 of 0x0607ebf4 (the goal) ends it to scene 0x14 (0x060192ca,
// 0x06018e70), else 0x0607ebd0 counts the frames while 0x0607ead0 is clear; the hurry-up call 0xae1134ff once at time
// 200 (0x06086054 = 40 holds it); the intro camera while 0x06078636 is set; the time trial's panels (0x0601de50, and
// 0x0601dbb8 off course 0); the karaoke text; 0x0605a1c4 = 1 goes to scene 0x1c; course 2's extra (0x06033bc8); the
// object pass (0x0600de70, 0x0600a914), the view (0x0600bb94, 0x060053ac), 0x0601d9b0, 0x0600bffc, the replay caption,
// the pause text, 0x0600a084 while the player's +0xbc is positive, and the frame end 0x060078dc.
void f_060092d0() {
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        G<uint>(0x0607eacc) = 0x11;
        G<uint>(0x0605ad10) = 0x12;
    }
    f_0600a33c();
    // At 60 (D0007) the race timer, the lap clock and the hurry-up call count ticks: sub-step 0.
    const bool tick = rate::full();
    if (tick && G<byte>(0x06085ff4).get() == 0 && G<uint>(0x0607ead0).get() == 0) {
        G<int>(0x0607eaac) = G<int>(0x0607eaac).get() - 1;
        if (G<int>(0x0607eaac).get() < 1) {
            f_060192ca();
            G<uint>(0x06078638) = G<uint>(G<uint>(0x0607e944).get() + 0x240).get();
            G<uint>(0x0605ad10) = 0x18;
        }
    }
    if ((G<uint>(0x0607ebf4).get() & 1) != 0) {
        G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() & ~1u;
        f_060192ca();
        G<uint>(0x0605ad10) = 0x14;
        f_06018e70();
    } else if (tick && G<uint>(0x0607ead0).get() == 0) {
        G<uint>(0x0607ebd0) = G<uint>(0x0607ebd0).get() + 1;
    }
    if (tick && G<ushort>(0x06086054).get() == 0 && G<int>(0x0607eaac).get() == 200) {
        f_0601d5f4(0, 0xae1134ff);
        G<ushort>(0x06086054) = 40;
    }
    if (G<byte>(0x06078636).get() != 0) {
        if (G<uint>(0x0607ead8).get() == 0)
            f_06012198();
        else
            f_060121a8();
    }
    if (G<uint>(0x0607eae0).get() != 0) {
        f_0601de50();
        if (G<uint>(0x0607ead8).get() != 0) f_0601dbb8();
    }
    if (G<byte>(0x0605ab18).get() != 0) f_060268b0(0);
    if (G<uint>(0x0605a1c4).get() == 1) G<uint>(0x0605ad10) = 0x1c;
    if (G<uint>(0x0607ead8).get() == 2) f_06033bc8();
    f_0600de70();
    f_0600a914();
    f_0600bb94();
    f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
    f_0601d9b0();
    f_0600bffc();
    replay_caption();
    pause_text();
    if (G<int>(G<uint>(0x0607e944).get() + 0xbc).get() > 0) f_0600a084();
    f_060078dc();
}

// 0x06009508: scene 0x1c, the pit stop's first frame (entered from the race when 0x0602d9f0 set 0x0605a1c4 = 1): the
// goal bit 0 of 0x0607ebf4 is cleared (its scene 0x14 is overwritten at once), else 0x0607ebd0 counts while 0x0607ead0
// is clear; scene 0x1d; the pit stop's set-up 0x0600dfd0, the view (0x0600bb94, 0x060053ac), the pit frame's drawing
// 0x0600c218 and the frame end 0x060078dc (a tail call).
void f_06009508() {
    if ((G<uint>(0x0607ebf4).get() & 1) != 0) {
        G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() & ~1u;
        G<uint>(0x0605ad10) = 0x14;
    } else if (rate::full() && G<uint>(0x0607ead0).get() == 0) {  // (ticks at 60, D0007)
        G<uint>(0x0607ebd0) = G<uint>(0x0607ebd0).get() + 1;
    }
    G<uint>(0x0605ad10) = 0x1d;
    f_0600dfd0();
    f_0600bb94();
    f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
    f_0600c218();
    f_060078dc();
}

// 0x0600955e: scene 0x1d, the pit stop: Start leaves for the pause (0x12) with 0x0607eacc = 0x1d; the goal bit ends it
// to scene 0x14, else 0x0607ebd0 counts while 0x0607ead0 is clear; the karaoke text; the pit stop's step 0x0600e060,
// the view, 0x0600c218, the replay caption, the pause text, 0x0600a084 while the player's +0xbc is positive and the
// frame end 0x060078dc; then, unless the player's +0x214 has a bit of 0xcc, the map block *0x06063798 at 0x900 of
// screen 4 (0x06028400); when the crew is done (0x0605a1c4 back to 0) the race again (0x11).
void f_0600955e() {
    if ((G<ushort>(0x06063d9a).get() & 0x800) != 0) {
        G<uint>(0x0607eacc) = 0x1d;
        G<uint>(0x0605ad10) = 0x12;
    }
    if ((G<uint>(0x0607ebf4).get() & 1) != 0) {
        G<uint>(0x0607ebf4) = G<uint>(0x0607ebf4).get() & ~1u;
        G<uint>(0x0605ad10) = 0x14;
    } else if (rate::full() && G<uint>(0x0607ead0).get() == 0) {  // (ticks at 60, D0007)
        G<uint>(0x0607ebd0) = G<uint>(0x0607ebd0).get() + 1;
    }
    if (G<byte>(0x0605ab18).get() != 0) f_060268b0(0);
    f_0600e060();
    f_0600bb94();
    f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
    f_0600c218();
    replay_caption();
    pause_text();
    if (G<int>(G<uint>(0x0607e944).get() + 0xbc).get() > 0) f_0600a084();
    f_060078dc();
    if ((G<uint>(G<uint>(0x0607e944).get() + 0x214).get() & 0xcc) == 0)
        f_06028400(4, Ptr<short>(G<uint>(0x06063798).get()), 0x900, G<int>(0x0606379c).get());
    if (G<uint>(0x0605a1c4).get() == 0) G<uint>(0x0605ad10) = 0x11;
}

// 0x060096dc: scene 0x12, the pause's set-up: the car sounds and music off (0x06009ffc), scene 0x13; the view mode
// 0x06078654 kept in 0x06078652 and set to 0, the pause counter 0x06078650 to 0; "PAUSE" (0x060446cc) at 0x51c of
// screen 8 and two blank cells (0x0605acca, 0x0605accb) at 0x61c and 0x49c; flag 4 in 0x0605b6d8 (set before the
// frame wait), one frame waited, 0x06059f44 = 0 and the pause sound 0xae0004ff (a tail call).
void f_060096dc() {
    f_06009ffc();
    G<uint>(0x0605ad10) = 0x13;
    G<byte>(0x06078652) = G<byte>(0x06078654).get();
    G<byte>(0x06078654) = 0;
    G<ushort>(0x06078650) = 0;
    f_060284ae(8, 0x51c, 0x90, Ptr<char>(0x060446cc));
    f_060283e0(8, 0x61c, -0x1000, Ptr<char>(0x0605acca));  // 0xf000
    f_060283e0(8, 0x49c, -0x1000, Ptr<char>(0x0605accb));
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 4;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
    f_0601d5f4(0, 0xae0004ff);
}

// 0x06009788: scene 0x13, the pause. Held 0x06063d98 and new presses 0x06063d9a are read first. The karaoke text;
// with the track-select flag 0x0607864a the track 0x06078649 steps with Up (0x8000, to 99) and Down (0x4000, from 1)
// and is drawn at 0xccc (0x0602834a) with "Track No." at 0xcb8. Start after 20 pause frames (and the flag not 1)
// resumes: 0xae0004ff, the texts at 0x526, 0x694 and 0x79c blanked, the scene back to 0x0607eacc, the view mode back
// from 0x06078652, and with the flag set the flag cleared and the track played (0x06018ddc(n, n, 15)) with its line
// blanked. Else X, Y and Z held (0x70) end the race: 0x0600a1b8, flag 0x80000000 in 0x0605b6d8; in a replay
// (0x0607ed8c) the replay skips to the race end (0x0607ebf4 = 1, 0x0607ed8c = 2, scene 0x18, a frame waited,
// 0x06059f44 = 0), otherwise the game restarts (0x0605ad08 = 1, scene 0xe). Else the counter 0x06078650 counts and
// the help text "PRESS X, Y AND Z BUTTON" / "TO RESTART GAME" ("TO SKIP REPLAY" in a replay) blinks at 0x694 / 0x79c
// (16 frames on, 16 blank). Then the replay caption, the cheat flag's text, flag 4 in 0x0605b6d8, one frame waited
// and 0x06059f44 = 0.
void f_06009788() {
    const ushort held = G<ushort>(0x06063d98);
    const ushort pressed = G<ushort>(0x06063d9a);
    if (G<byte>(0x0605ab18).get() != 0) f_060268b0(0);
    if (G<byte>(0x0607864a).get() != 0) {
        const byte track = G<byte>(0x06078649);
        if ((pressed & 0x8000) != 0) {
            if (track < 99) G<byte>(0x06078649) = byte(track + 1);
        } else if ((pressed & 0x4000) != 0 && track > 1) {
            G<byte>(0x06078649) = byte(track - 1);
        }
        f_0602834a(8, 0xccc, -0x1000, G<byte>(0x06078649).get());
        f_060283e0(8, 0xcb8, -0x1000, Ptr<char>(0x060446e0));
    }
    if ((pressed & 0x800) != 0 && G<ushort>(0x06078650).get() >= 20 && std::int8_t(G<byte>(0x0607864a).get()) != 1) {
        f_0601d5f4(0, 0xae0004ff);
        f_060284ae(8, 0x526, 0x90, Ptr<char>(0x0605acd7));
        f_060284ae(8, 0x694, 0x90, Ptr<char>(0x0605acc4));
        f_060284ae(8, 0x79c, 0x90, Ptr<char>(0x0605acca));
        G<uint>(0x0605ad10) = G<uint>(0x0607eacc).get();
        G<byte>(0x06078654) = G<byte>(0x06078652).get();
        if (G<byte>(0x0607864a).get() != 0) {
            G<byte>(0x0607864a) = 0;
            const byte track = G<byte>(0x06078649);
            f_06018ddc(track, track, 15);
            f_060283e0(8, 0xcb8, -0x1000, Ptr<char>(0x060446ec));
        }
    } else if ((held & 0x70) == 0x70) {
        f_0600a1b8();
        G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x80000000u;
        if (G<ushort>(0x0607ed8c).get() != 0) {
            G<uint>(0x0607ebf4) = 1;
            G<ushort>(0x0607ed8c) = 2;
            G<uint>(0x0605ad10) = 0x18;
            f_06026ce0();
            G<uint>(0x06059f44) = 0;
        } else {
            G<uint>(0x0605ad08) = 1;
            G<uint>(0x0605ad10) = 0xe;
        }
    } else {
        // (Ticks at 60, D0007: the 20 frames before Start resumes and the 16-frame blink.)
        const ushort count = ushort(G<ushort>(0x06078650).get() + (rate::full() ? 1 : 0));
        G<ushort>(0x06078650) = count;
        if ((count & 0x10) != 0) {
            f_060284ae(8, 0x694, 0x90, Ptr<char>(0x0605acc4));
            f_060284ae(8, 0x794, 0x90, Ptr<char>(0x0605acc4));
        } else {
            f_060284ae(8, 0x694, 0x90, Ptr<char>(0x060446fc));
            f_060284ae(8, 0x79c, 0x90, Ptr<char>(G<ushort>(0x0607ed8c).get() != 0 ? 0x06044718u : 0x0604472cu));
        }
    }
    replay_caption();
    pause_text();
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 4;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x06009a60: scene 0x14, the goal's set-up (the player 0x0607e944 taken first): 0x06014a04, 0x060210f6, the car
// sounds off (0x06009ffc), CD-DA track view + 10 (0x06078648, a signed byte; 0x06018ddc); the place +0x224 (its low
// byte) into 0x06078637, +0x240 into 0x06078638, 0x060786a4 into 0x0607863c; in Saturn mode (0x06083255) with
// 0x0605ad00 above 1, first place and no time trial (0x0607eae0) bit 8 in 0x0605ab17; in the Saturn-mode game
// (0x06085ff4) with 0x0605ad04 above 1 and no time trial: places 1-3 set bit 1/2/4 of 0x0605ab16 for courses 0/1/2,
// first place the same bits of 0x0605ab17. The record kept (0x0600a1b8). 0x06083261: 2 with flag 8 of the player's
// byte +3, else by course: 0: 1 unless z +0x18 is below -0x480000 (then 0); 1: 1 unless x +0x10 is above -0x13a0000
// (then 0); 2: 0; other courses keep it. The player's +0x40 = 0, scene 0x15, 0x0607ebcc = 0x56, the view mode
// 0x06078654 = 4 and 0x0605a016 = 4.
void f_06009a60() {
    const std::uint32_t obj = G<uint>(0x0607e944);
    f_06014a04();
    f_060210f6();
    f_06009ffc();
    const int track = int(std::int8_t(G<byte>(0x06078648).get())) + 10;
    f_06018ddc(undefined1(track), undefined1(track), 0);
    G<byte>(0x06078637) = byte(G<uint>(G<uint>(0x0607e944).get() + 0x224).get());
    G<uint>(0x06078638) = G<uint>(G<uint>(0x0607e944).get() + 0x240).get();
    G<uint>(0x0607863c) = G<uint>(0x060786a4).get();
    const std::int8_t place = std::int8_t(G<byte>(0x06078637).get());
    if (G<byte>(0x06083255).get() != 0 && G<int>(0x0605ad00).get() > 1 && place == 0 &&
        G<uint>(0x0607eae0).get() == 0)
        G<byte>(0x0605ab17) = byte(G<byte>(0x0605ab17).get() | 8);
    if (G<byte>(0x06085ff4).get() != 0 && G<int>(0x0605ad04).get() > 1 && G<uint>(0x0607eae0).get() == 0) {
        const std::uint32_t course = G<uint>(0x0607ead8);
        const auto course_bit = [&](std::uint32_t addr) {
            if (course == 0) G<byte>(addr) = byte(G<byte>(addr).get() | 1);
            else if (course == 1) G<byte>(addr) = byte(G<byte>(addr).get() | 2);
            else if (course == 2) G<byte>(addr) = byte(G<byte>(addr).get() | 4);
        };
        if (place < 3) course_bit(0x0605ab16);
        if (std::int8_t(G<byte>(0x06078637).get()) == 0) course_bit(0x0605ab17);
    }
    f_0600a1b8();
    if ((G<byte>(obj + 3).get() & 8) != 0) {
        G<byte>(0x06083261) = 2;
    } else {
        const std::uint32_t course = G<uint>(0x0607ead8);
        if (course == 0) G<byte>(0x06083261) = G<int>(obj + 0x18).get() < -0x480000 ? 0 : 1;
        else if (course == 1) G<byte>(0x06083261) = G<int>(obj + 0x10).get() > -0x13a0000 ? 0 : 1;
        else if (course == 2) G<byte>(0x06083261) = 0;
    }
    G<uint>(G<uint>(0x0607e944).get() + 0x40) = 0;
    G<uint>(0x0605ad10) = 0x15;
    G<uint>(0x0607ebcc) = 0x56;
    G<byte>(0x06078654) = 4;
    G<ushort>(0x0605a016) = 4;
}

// 0x06009c48: scene 0x15, the goal: the effects (0x06014a42); in a time trial (0x0607eae0) its panels (0x0601df88,
// and 0x0601dbb8 off course 0); the objects after the goal (0x0600df66), 0x0600a914, the view (0x0600bb94,
// 0x060053ac), 0x0600bffc; 0x060033e6 while replaying (0x0607ed8c); 0x0600a084 while the player's +0xbc is positive;
// the frame end 0x060078dc (a tail call).
void f_06009c48() {
    f_06014a42();
    if (G<uint>(0x0607eae0).get() != 0) {
        f_0601df88();
        if (G<uint>(0x0607ead8).get() != 0) f_0601dbb8();
    }
    f_0600df66();
    f_0600a914();
    f_0600bb94();
    f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
    f_0600bffc();
    if (G<ushort>(0x0607ed8c).get() != 0) f_060033e6();
    if (G<int>(G<uint>(0x0607e944).get() + 0xbc).get() > 0) f_0600a084();
    f_060078dc();
}

// 0x06009cfc: scene 0x18, the race end's set-up: 0x0605a016 = 3, the result screen (0x06014a74), the result's sound
// data (0x06019058), the record kept (0x0600a1b8), scene 0x19, the view mode 0x06078654 = 6, 0x060032d4, 0x060210f6,
// the player's +8 = 0, flag 0x40000000 in 0x0605b6d8, one frame waited and 0x06059f44 = 0.
void f_06009cfc() {
    G<ushort>(0x0605a016) = 3;
    f_06014a74();
    f_06019058();
    f_0600a1b8();
    G<uint>(0x0605ad10) = 0x19;
    G<byte>(0x06078654) = 6;
    f_060032d4();
    f_060210f6();
    G<uint>(G<uint>(0x0607e944).get() + 8) = 0;
    G<uint>(0x0605b6d8) = G<uint>(0x0605b6d8).get() | 0x40000000u;
    f_06026ce0();
    G<uint>(0x06059f44) = 0;
}

// 0x06009d4e: scene 0x19, the race end: the result screen's step (0x06014d2c); unless 0x06085f8a is set the view
// (0x0600bb94, 0x060053ac) and 0x0600bffc; the frame end 0x060078dc (a tail call).
void f_06009d4e() {
    f_06014d2c();
    if (G<byte>(0x06085f8a).get() == 0) {
        f_0600bb94();
        f_060053ac(Ptr<int>(0x06063ef8), Ptr<int>(0x06063eec), G<uint>(0x06063e24));
        f_0600bffc();
    }
    f_060078dc();
}

// 0x06009dd0: scene 0x1a, the name entry's set-up: 0x060190b8, scene 0x1b, 0x0607ebcc = 600, 0x06028560, the screen
// (0x06012f80), 0x0605a016 = 3 and CD-DA track 0x13 (0x06018ddc, a tail call).
void f_06009dd0() {
    f_060190b8();
    G<uint>(0x0605ad10) = 0x1b;
    G<uint>(0x0607ebcc) = 600;
    f_06028560();
    f_06012f80();
    G<ushort>(0x0605a016) = 3;
    f_06018ddc(0x13, 0x13, 0);
}

// 0x06009e02: scene 0x1b, the name entry: 0x0607ebcc counts down and at 0 the scene is 0x1e (the save); the step
// 0x0601389e; when the scene changed 0x06018e70; 0x0607864b = 1.
void f_06009e02() {
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() == 0) G<uint>(0x0605ad10) = 0x1e;
    f_0601389e();
    if (G<uint>(0x0605ad10).get() != 0x1b) f_06018e70();
    G<byte>(0x0607864b) = 1;
}

// 0x06009e60: scene 0x16, the ending's set-up: the result sound data (0x06019058), maps 4, 8 and 12 off (0x0602853e),
// 0x06028560, screens 8, 0x10 and 0x20 at (0, 0) (0x06014884), 0x060032d4; 0x0607ebcc = 1000, scene 0x17, the state
// 0x06087804 = 0 (halfword), 0x0600eb14, 0x06033aac, 0x0605a016 = 4 and CD-DA track view + 14 (0x06078648 signed;
// 0x06018ddc, a tail call).
void f_06009e60() {
    f_06019058();
    f_0602853e(4);
    f_0602853e(8);
    f_0602853e(0xc);
    f_06028560();
    f_06014884(8, 0, 0);
    f_06014884(0x10, 0, 0);
    f_06014884(0x20, 0, 0);
    f_060032d4();
    G<uint>(0x0607ebcc) = 1000;
    G<uint>(0x0605ad10) = 0x17;
    G<ushort>(0x06087804) = 0;
    f_0600eb14();
    f_06033aac();
    G<ushort>(0x0605a016) = 4;
    const int track = int(std::int8_t(G<byte>(0x06078648).get())) + 14;
    f_06018ddc(undefined1(track), undefined1(track), 0);
}

// 0x06009f10: scene 0x17, the ending: the music cues (0x0600a294); 0x0607ebcc counts down; below 0 the player's
// place +0x224 (0x06078637, signed), +0x240 (0x06078638) and 0x060786a4 (0x0607863c) come back, scene 0x18 and the
// state 0x06087804 = 3. Else course 2's extra (0x06033ea8), the ending's camera and text (0x0601fd74); unless the state
// is 3: the player's byte +1 gets bit 0x80, the objects (0x0600de40), 0x0600a914, 0x060055bc, 0x0600bffc and the
// frame end 0x060078dc; in state 3 0x0605a00c = 0 and a frame waited (0x06026ce0).
void f_06009f10() {
    f_0600a294();
    if (rate::full()) G<int>(0x0607ebcc) = G<int>(0x0607ebcc).get() - 1;  // (ticks at 60, D0007)
    if (G<int>(0x0607ebcc).get() < 0) {
        G<int>(G<uint>(0x0607e944).get() + 0x224) = int(std::int8_t(G<byte>(0x06078637).get()));
        G<uint>(G<uint>(0x0607e944).get() + 0x240) = G<uint>(0x06078638).get();
        G<uint>(0x060786a4) = G<uint>(0x0607863c).get();
        G<uint>(0x0605ad10) = 0x18;
        G<ushort>(0x06087804) = 3;
        return;
    }
    if (G<uint>(0x0607ead8).get() == 2) f_06033ea8();
    f_0601fd74();
    if (G<ushort>(0x06087804).get() != 3) {
        G<byte>(0x06078901) = byte((G<byte>(0x06078901).get() & 0x7f) | 0x80);
        f_0600de40();
        f_0600a914();
        f_060055bc();
        f_0600bffc();
        f_060078dc();
        return;
    }
    G<uint>(0x0605a00c) = 0;
    f_06026ce0();
}

// 0x06009ffc: the car sounds off (types 1, 3 and 2 to 0) and the commands 0xae0001ff and 0xae0600ff.
void f_06009ffc() {
    f_0601d5f4(1, 0);
    f_0601d5f4(3, 0);
    f_0601d5f4(2, 0);
    f_0601d5f4(0, 0xae0001ff);
    f_0601d5f4(0, 0xae0600ff);
}

}  // namespace spe::game
