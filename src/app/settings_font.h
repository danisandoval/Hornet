// The settings menu's text in Daytona USA's own 8 x 8 font (Hornet D0006, after Stratos's settings_font.h), read from
// the player's disc at run time; nothing from the disc is built in or written out. SCROLL.BIN (the VDP2 data the
// game loads to work RAM-L 0x002a0000, 0x06012e62) holds at offset 0x2f108 the 128 characters of an ASCII font, 4 bits
// a dot (colour 1 the letter, colour 2 its shadow), that the game copies to VDP2 VRAM 0x25e00000 (characters 0-0x7f)
// and writes its text with on NBG3 (0x060283e0: a character's number is its ASCII code), as the options' music and
// sound test names. Read on the host, never through game code: game memory is not touched. The inks are the options
// screen's colours.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "cd/iso9660.h"

namespace spe::app {

// An RGBA picture (straight alpha), rows top to bottom: what the settings menu draws into.
struct Canvas {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
    void reset(int w, int h);
    // A rectangle of one colour, blended over what is there by its alpha (0..255).
    void fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a);
};

enum class Ink : std::uint8_t { White, Grey, Yellow, Orange };

class SettingsFont {
public:
    // A character's cell in the menu's layout (Stratos's 8 x 16 cells): the 8 x 8 glyph sits in rows 4 to 11.
    static constexpr int kAdvance = 8, kHeight = 16;
    static constexpr std::uint32_t kOffset = 0x2f108;  // in SCROLL.BIN: character 0
    // Reads SCROLL.BIN from the disc and takes the font; false and `error` set when the file is not as expected.
    bool load(const cd::Iso9660& iso, std::string& error);
    bool loaded() const { return loaded_; }
    // Draws `text` with its cell's top-left at (x, y), at `alpha` (0..255) over the canvas; characters outside
    // 0x20-0x7e are drawn as spaces. Returns the width drawn.
    int draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha = 255) const;

private:
    std::array<std::array<std::uint8_t, 8 * 8>, 128> glyphs_{};  // colour indices, 0 = transparent
    bool loaded_ = false;
};

}  // namespace spe::app
