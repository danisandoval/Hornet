#include "app/settings_font.h"

#include <algorithm>

namespace spe::app {

namespace {

constexpr std::size_t kScrollSize = 327736;  // SCROLL.BIN of Daytona USA (USA)

struct InkColours {
    std::uint8_t face[3];
    std::uint8_t shadow[3];
};
// The options screen's text colours (a row's name white, the chosen value yellow, the others grey), the shadow dark.
constexpr InkColours kInks[4] = {
    {{248, 248, 248}, {16, 16, 48}},  // White
    {{144, 144, 152}, {16, 16, 48}},  // Grey
    {{248, 232, 0}, {40, 24, 0}},     // Yellow
    {{248, 144, 0}, {40, 16, 0}},     // Orange
};

}  // namespace

void Canvas::reset(int w, int h) {
    width = w, height = h;
    rgba.assign(std::size_t(w) * std::size_t(h) * 4, 0);
}

void Canvas::fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(width, x + w), y1 = std::min(height, y + h);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) {
            std::uint8_t* p = &rgba[(std::size_t(yy) * std::size_t(width) + std::size_t(xx)) * 4];
            // "over" with straight alpha
            const unsigned sa = a, da = p[3];
            const unsigned oa = sa + da * (255 - sa) / 255;
            if (oa == 0) continue;
            const auto mix = [&](unsigned s, unsigned d) { return std::uint8_t((s * sa + d * da * (255 - sa) / 255) / oa); };
            p[0] = mix(r, p[0]), p[1] = mix(g, p[1]), p[2] = mix(b, p[2]), p[3] = std::uint8_t(oa);
        }
}

bool SettingsFont::load(const cd::Iso9660& iso, std::string& error) {
    loaded_ = false;
    const cd::FileEntry* file = iso.find("SCROLL.BIN");
    if (!file) {
        error = "SCROLL.BIN is not on the disc";
        return false;
    }
    std::vector<std::uint8_t> data;
    if (!iso.read(*file, data, error)) return false;
    if (data.size() != kScrollSize) {
        error = "SCROLL.BIN is " + std::to_string(data.size()) + " bytes, not Daytona USA's";
        return false;
    }
    for (std::size_t c = 0; c < glyphs_.size(); ++c)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                const std::uint8_t b = data[kOffset + c * 32 + std::size_t(y) * 4 + std::size_t(x / 2)];
                glyphs_[c][std::size_t(y * 8 + x)] = std::uint8_t(x % 2 == 0 ? b >> 4 : b & 15);
            }
    // The font's place, checked: the space is empty, 'A' and '0' are drawn with colours 1 and 2 only.
    const auto used = [&](int c) {
        int n = 0;
        for (std::uint8_t v : glyphs_[std::size_t(c)]) {
            if (v > 2) return -1;
            n += v != 0;
        }
        return n;
    };
    if (used(' ') != 0 || used('A') <= 8 || used('0') <= 8) {
        error = "SCROLL.BIN holds no font where Daytona USA's is";
        return false;
    }
    loaded_ = true;
    return true;
}

int SettingsFont::draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha) const {
    const InkColours& colours = kInks[int(ink)];
    int at = x;
    for (char ch : text) {
        const auto c = static_cast<unsigned char>(ch);
        if (c > 0x20 && c < 0x7f) {
            const auto& g = glyphs_[c];
            for (int gy = 0; gy < 8; ++gy)
                for (int gx = 0; gx < 8; ++gx) {
                    const std::uint8_t v = g[std::size_t(gy * 8 + gx)];
                    if (v == 0) continue;
                    const std::uint8_t* rgb = v == 1 ? colours.face : colours.shadow;
                    canvas.fill(at + gx, y + 4 + gy, 1, 1, rgb[0], rgb[1], rgb[2], alpha);
                }
        }
        at += kAdvance;
    }
    return at - x;
}

}  // namespace spe::app
