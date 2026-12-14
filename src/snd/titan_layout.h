// Titan's work area and bank pointers (the 68000's A6-relative layout, as sound-RAM addresses). Shared by the driver's
// parts (titan.cpp: reset, queue, commands; titan_voice.cpp: channel events and notes; titan_seq.cpp: the sequencer).
#pragma once

#include <cstdint>

namespace spe::snd::titan_layout {

constexpr std::uint32_t kWork = 0x2000;             // A6
constexpr std::uint32_t kTracks = kWork + 0x500;    // 8 track records of 0x20 bytes (track 0, then the pool)
constexpr std::uint32_t kVoices = kWork + 0x600;    // 32 voice records of 0x10 bytes
constexpr std::uint32_t kVoicesEnd = kWork + 0x800;  // the voice ring's end (the 68000's cmpa.l #$2800)
constexpr std::uint32_t kQueue = kWork + 0x800;     // 256 longs
constexpr std::uint32_t kMailbox = kWork + 0xC20;
constexpr std::uint32_t kChannels = kWork + 0xC40;  // 20 channel records of 0x10 bytes
constexpr std::uint32_t kWave = kWork + 0xC00;      // the pending one-shot record (0x0C00, 0x0C24/0x0C28 handshake)
constexpr std::uint32_t kHandshake = kWork + 0xC24;  // 0x0C24: the voice pending marker (open; see titan_voice.cpp)
constexpr std::uint32_t kHandshake2 = kWork + 0xC28;  // 0x0C28: the handshake word (open)
constexpr std::uint32_t kQueueWrite = kWork + 0xD84;
constexpr std::uint32_t kQueueRead = kWork + 0xD86;
constexpr std::uint32_t kQueueCount = kWork + 0xD8C;
constexpr std::uint32_t kVelocityLevel = kWork + 0xD8D;  // 0x0D8D: current volume (table 0x3028)
constexpr std::uint32_t kPanValue = kWork + 0xD8E;       // 0x0D8E: current pan (table 0x1910 index)
constexpr std::uint32_t kNote = kWork + 0xD8F;           // 0x0D8F: the note being keyed
constexpr std::uint32_t kWaveRecord = kWork + 0xD90;     // 0x0D90: current wave record pointer (long)
constexpr std::uint32_t kPause = kWork + 0xD97;
constexpr std::uint32_t kVoiceMask = kWork + 0xD98;
constexpr std::uint32_t kSounding0 = kWork + 0xDA0;  // sounding voices, classes 0 and 1
constexpr std::uint32_t kSounding1 = kWork + 0xDA1;
constexpr std::uint32_t kCount2 = kWork + 0xDA2;     // class 0 / 1 counts compared with 0x307E / 0x307D
constexpr std::uint32_t kCount3 = kWork + 0xDA3;
constexpr std::uint32_t kRoundRobin = kWork + 0xDA4;
constexpr std::uint32_t kLastEvent = kWork + 0xDA8;
constexpr std::uint32_t kMasterScale = kWork + 0xDA9;
constexpr std::uint32_t kFade = kWork + 0xDAB;
constexpr std::uint32_t kFadeSaved = kWork + 0xDAF;
constexpr std::uint32_t kPanIndex = kWork + 0xDB0;
constexpr std::uint32_t kHighWater = kWork + 0xDBA;
constexpr std::uint32_t kMono = kWork + 0xDBB;
constexpr std::uint32_t kOk = kWork + 0xDBC;
constexpr std::uint32_t kSwap = kWork + 0xDBE;
constexpr std::uint32_t kD96 = kWork + 0xD96;  // 0x0D96: the first byte of the current wave record (0x80 for a sound start)
constexpr std::uint32_t kBend = kWork + 0xD94;  // 0x0D94: the pitch bend word
constexpr std::uint32_t kBendTable = kWork + 0xDC0;  // 0x0DC0: 16 words, the channel bend
constexpr std::uint32_t kPanTable = kWork + 0xDE0;   // 0x0DE0: 32 bytes, per-channel pan (modulation)
constexpr std::uint32_t kExpression = kWork + 0xDF0;  // 0x0DF0: 32 bytes, per-channel expression (breath)
constexpr std::uint32_t kDynamicScale = kWork + 0xDA9;  // (same byte as kMasterScale)
constexpr std::uint32_t kWaveSwaps = kWork + 0xDAA;   // 0x0DAA: wave records repointed by controller 0x3A
constexpr std::uint32_t kWaveSaved = kWork + 0xE20;   // 0x0E20: their saved first longs
constexpr std::uint32_t kWaveCopy = kWork + 0xC30;    // 0x0C30: the copy request (source, length, destination)

// The bank header (absolute sound RAM pointers).
constexpr std::uint32_t kBankWave = 0x3000;
constexpr std::uint32_t kBankRelative = 0x3004;  // the instrument key map (relative table)
constexpr std::uint32_t kBankChannels = 0x300C;
constexpr std::uint32_t kBankChannels2 = 0x3010;
constexpr std::uint32_t kBankPans = 0x3014;
constexpr std::uint32_t kBankDsp = 0x3018;
constexpr std::uint32_t kBankIndex = 0x301C;
constexpr std::uint32_t kBankWaveLists = 0x3020;  // relative table: the wave lists of controller 0x3A
constexpr std::uint32_t kBankVelocity = 0x3028;  // relative table: velocity levels
constexpr std::uint32_t kBankWaveDest = 0x3034;  // where controller 0x3A places its waves
constexpr std::uint32_t kBankGroups = 0x3050;
constexpr std::uint32_t kBankControls = 0x3054;
constexpr std::uint32_t kBankHoldOff = 0x307B;   // controller 0x40's value that ends the hold
constexpr std::uint32_t kBankMaxVoices = 0x307C;
constexpr std::uint32_t kBankVoiceShift = 0x307D;
constexpr std::uint32_t kBankClassLimit = 0x307E;
constexpr std::uint32_t kBankMode = 0x307F;

constexpr std::uint32_t kTimerTable = 0x020C;  // the driver's 10 initial timer and interrupt words

// Tables in SOUNDS.BIN (read from sound RAM at these addresses; the contents are game data).
constexpr std::uint32_t kTableRateEg = 0x0950;    // 32 words: the wave's rate index table
constexpr std::uint32_t kTableLevel = 0x1990;     // velocity/ attenuation words
constexpr std::uint32_t kTablePitch = 0x1B10;     // pitch words
constexpr std::uint32_t kTableKeyScale = 0x1910;  // 128 bytes: key scale (pan index)
constexpr std::uint32_t kTableControllers = 0x0C2C;  // controller jump table (words)

}  // namespace spe::snd::titan_layout
