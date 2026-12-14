// Question: can `play`'s save file (hornet.sav, Hornet D0004) start from nothing and be read back at the next start?
// With no image the internal backup memory is empty; the image written from it (bup_save_image, what play writes at
// each save) must load again (bup_load_bytes refuses an unformatted internal memory, which would stop the next start).
#include <filesystem>
#include <string>
#include <vector>

#include "check.h"
#include "game/lib.h"

int main() {
    std::string error;
    const std::string missing = (std::filesystem::temp_directory_path() / "hornet_test_saves_missing.bin").string();
    std::filesystem::remove(missing);
    CHECK(spe::game::bup_load_image(missing, error));  // (no file: an empty internal memory, no cartridge)
    std::vector<std::uint8_t> image;
    CHECK(spe::game::bup_save_image(image, error));
    CHECK(image.size() >= 0x8000 + 0x80000);
    CHECK(spe::game::bup_load_bytes(image, error));
    if (!error.empty()) std::fprintf(stderr, "error: %s\n", error.c_str());
    CHECK_EQ(spe::game::bup_save_count(0), std::size_t(0));
    CHECK_EQ(spe::game::bup_save_count(1), std::size_t(0));  // (no cartridge)
    std::vector<std::uint8_t> again;
    CHECK(spe::game::bup_save_image(again, error));
    CHECK(again == image);
    return spe::test::result();
}
