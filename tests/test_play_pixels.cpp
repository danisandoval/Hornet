// Question: does `hornet play` show the same pictures as `hornet run` for the same input (Hornet D0004)? A scripted
// play (tools/oracle/inputs/to_menu.inp with Start pressed at field 250: the attract demo, then the title) in a hidden
// window on WARP writes the pictures it presented (Renderer::read_presented) at four fields; `run` with the same script
// writes its frames at the same fields; every pair must be equal byte for byte. Both start from an empty backup memory.
// Skips (77) without a disc (SPE_DISC, else the first .chd in local/). About 20 s (every VDP1 list drawn on WARP).
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"

namespace fs = std::filesystem;

namespace {

std::string find_disc() {
    if (const char* env = std::getenv("SPE_DISC"); env && *env && fs::exists(env)) return env;
    std::vector<fs::path> found;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(fs::path(SPE_SOURCE_DIR) / "local", ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) return {};
    std::sort(found.begin(), found.end());
    return found.front().string();
}

std::vector<char> read_all(const fs::path& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// Runs `hornet <args>` through cmd (the whole line quoted once more, as cmd /c wants it); its exit code.
int hornet(const std::string& args, const fs::path& log) {
    const std::string line = "\"\"" HORNET_EXE "\" " + args + " > \"" + log.string() + "\" 2>&1\"";
    return std::system(line.c_str());
}

std::string q(const fs::path& p) { return "\"" + p.string() + "\""; }

}  // namespace

int main() {
    const std::string disc = find_disc();
    if (disc.empty()) {
        std::printf("skipped: no disc (SPE_DISC or a .chd in local/)\n");
        return 77;
    }
    const fs::path tmp = fs::temp_directory_path() / "hornet_test_play_pixels";
    std::error_code ec;
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp);
    // The original picture (the question above); hornet.ini's default is the enhanced one (Hornet D0005).
    { std::ofstream(tmp / "hornet.ini") << "[video]\nresolution = original\n"; }
    const fs::path script = fs::path(SPE_SOURCE_DIR) / "tools/oracle/inputs/to_menu.inp";
    const std::string fields = "200,300,400,600";
    const std::string common = "--fields 601 --input " + q(script) + " --input-offset 4050 --shot-at " + fields;
    // run: --saveram names a missing file (an empty backup memory); play: a new save file (the same).
    const int run_rc = hornet("--disc " + q(disc) + " run " + common + " --out " + q(tmp / "run") + " --saveram " +
                                  q(tmp / "none.bin"),
                              tmp / "run.log");
    const int play_rc = hornet("--disc " + q(disc) + " play " + common + " --out " + q(tmp / "play") + " --settings " +
                                   q(tmp / "hornet.ini") + " --save " + q(tmp / "play.sav") +
                                   " --warp --unpaced --hidden --mute",
                               tmp / "play.log");
    CHECK_EQ(run_rc, 0);
    CHECK_EQ(play_rc, 0);
    std::vector<char> previous;
    int distinct = 0;
    for (const char* f : {"200", "300", "400", "600"}) {
        const std::string name = std::string("frame_") + f + ".ppm";
        const std::vector<char> a = read_all(tmp / "run" / name), b = read_all(tmp / "play" / name);
        CHECK(a.size() > 1000);
        CHECK(a == b);
        if (a != b) std::fprintf(stderr, "%s differs (logs and frames in %s)\n", name.c_str(), tmp.string().c_str());
        if (a != previous) ++distinct;
        previous = a;
    }
    CHECK(distinct >= 3);  // (the demo, then the title after Start: the shots are not all one picture)
    if (spe::test::failures == 0) fs::remove_all(tmp, ec);
    return spe::test::result();
}
