// Question: does the settings menu (Hornet D0006) find Daytona's 8 x 8 font on the owner's disc and draw with it, and
// do its lines leave out the rows Hornet does not do yet? The font: SCROLL.BIN, characters 0-0x7f at 0x2f108
// (app/settings_font.h); 'A' and 'g' drawn with the letter and shadow colours, a space with none. The menu: drawn whole
// at 320 x 240 with something on it, and the same picture twice (no state in draw). Skips (77) without a disc.
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "app/settings_font.h"
#include "app/settings_menu.h"
#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "check.h"

using namespace spe::cd;
namespace fs = std::filesystem;

namespace {

int lit(const spe::app::Canvas& c) {
    int n = 0;
    for (std::size_t i = 3; i < c.rgba.size(); i += 4) n += c.rgba[i] != 0;
    return n;
}

}  // namespace

int main() {
    std::vector<fs::path> found;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(fs::path(SPE_SOURCE_DIR) / "local", ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) {
        std::printf("skipped: no .chd in local/\n");
        return 77;
    }
    std::sort(found.begin(), found.end());
    std::string error;
    auto disc = ChdDisc::open(found.front().string(), error);
    CHECK(disc != nullptr);
    if (!disc) return spe::test::result();
    auto iso = Iso9660::mount(*disc, error);
    CHECK(iso.has_value());
    if (!iso) return spe::test::result();

    spe::app::SettingsFont font;
    CHECK(font.load(*iso, error));
    if (!font.loaded()) {
        std::fprintf(stderr, "font: %s\n", error.c_str());
        return spe::test::result();
    }
    spe::app::Canvas c;
    c.reset(32, 16);
    CHECK_EQ(font.draw(c, 0, 0, " ", spe::app::Ink::White), 8);
    CHECK_EQ(lit(c), 0);
    CHECK_EQ(font.draw(c, 0, 0, "Ag", spe::app::Ink::White), 16);
    const int letters = lit(c);
    CHECK(letters > 30);
    // Only rows 4-11 of the cell (the 8 x 8 glyph).
    int outside = 0;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 32; ++x)
            if ((y < 4 || y > 11) && c.rgba[(std::size_t(y) * 32 + std::size_t(x)) * 4 + 3]) ++outside;
    CHECK_EQ(outside, 0);

    spe::host::Settings s;
    spe::app::SettingsMenu menu(fs::temp_directory_path() / "hornet_test_settings_menu.ini", s, s, {}, false,
                                {"aspect", "hud", "renderer"});
    CHECK(menu.load_font(*iso));
    CHECK(menu.available());
    CHECK(!menu.wants_first_open());  // (may_write false)
    menu.open();
    CHECK(menu.is_open());
    spe::app::Canvas a, b;
    menu.draw(a);
    menu.draw(b);
    CHECK_EQ(a.width, spe::app::SettingsMenu::kWidth);
    CHECK_EQ(a.height, spe::app::SettingsMenu::kHeight);
    CHECK(lit(a) > 1000);
    CHECK(a.rgba == b.rgba);
    // B closes it without writing (may_write false).
    spe::app::MenuInput in;
    menu.input(in);  // (releases the keys held at open)
    in.pads[0] = 1u << 8;
    menu.input(in);
    CHECK(!menu.is_open());
    CHECK(!fs::exists(fs::temp_directory_path() / "hornet_test_settings_menu.ini"));
    return spe::test::result();
}
