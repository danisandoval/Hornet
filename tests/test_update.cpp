// Question: do the update check's decisions and the updater's swap (D0008) keep their contracts? Versions parse and
// compare as documented; the release answer's tag and the package's SHA-256 are read from the top level only; the
// offer is made once per release; the download's redirects stay on GitHub; the zip reader takes the package's entries,
// stored and deflated, and refuses a broken or cut one; the swap puts the program and the docs in place, keeps the old
// program aside, touches nothing else and leaves everything as it was when it fails. No network.
#include <process.h>

#include <filesystem>
#include <string>
#include <vector>

#include "check.h"
#include "host/atomic_file.h"
#include "host/update_check.h"
#include "host/update_install.h"
#include "host/update_net.h"

namespace fs = std::filesystem;
using namespace spe::host;
using namespace spe::host::update;

namespace {

// A package as scripts/package.py makes it, in miniature (Python's zipfile, every byte written as \xNN): Hornet/hornet.exe
// ("MZ" + "hornet " x 12, deflated), README.txt ("read me\r\n", stored), LICENSE ("GPL " x 10), THIRD_PARTY_NOTICES.txt
// ("notices"), and two decoys the swap must not take: hornet.ini ("[game]\r\n") and Play.bat ("@echo off").
const char kZip[] =
    "\x50\x4b\x03\x04\x14\x00\x00\x00\x08\x00\x00\x00\x21\x5c\xaf\x51"
    "\xe3\x76\x0d\x00\x00\x00\x56\x00\x00\x00\x11\x00\x00\x00\x48\x6f"
    "\x72\x6e\x65\x74\x2f\x68\x6f\x72\x6e\x65\x74\x2e\x65\x78\x65\xf3"
    "\x8d\xca\xc8\x2f\xca\x4b\x2d\x51\xa0\x2a\x05\x00\x50\x4b\x03\x04"
    "\x14\x00\x00\x00\x00\x00\x00\x00\x21\x5c\x7d\xc5\x19\x0d\x09\x00"
    "\x00\x00\x09\x00\x00\x00\x11\x00\x00\x00\x48\x6f\x72\x6e\x65\x74"
    "\x2f\x52\x45\x41\x44\x4d\x45\x2e\x74\x78\x74\x72\x65\x61\x64\x20"
    "\x6d\x65\x0d\x0a\x50\x4b\x03\x04\x14\x00\x00\x00\x08\x00\x00\x00"
    "\x21\x5c\x40\x3f\xd4\x58\x09\x00\x00\x00\x28\x00\x00\x00\x0e\x00"
    "\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x4c\x49\x43\x45\x4e\x53\x45"
    "\x73\x0f\xf0\x51\x70\x27\x02\x03\x00\x50\x4b\x03\x04\x14\x00\x00"
    "\x00\x08\x00\x00\x00\x21\x5c\xd2\x61\x2c\x6e\x09\x00\x00\x00\x07"
    "\x00\x00\x00\x1e\x00\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x54\x48"
    "\x49\x52\x44\x5f\x50\x41\x52\x54\x59\x5f\x4e\x4f\x54\x49\x43\x45"
    "\x53\x2e\x74\x78\x74\xcb\xcb\x2f\xc9\x4c\x4e\x2d\x06\x00\x50\x4b"
    "\x03\x04\x14\x00\x00\x00\x08\x00\x00\x00\x21\x5c\x10\x00\x92\xbc"
    "\x0a\x00\x00\x00\x08\x00\x00\x00\x11\x00\x00\x00\x48\x6f\x72\x6e"
    "\x65\x74\x2f\x68\x6f\x72\x6e\x65\x74\x2e\x69\x6e\x69\x8b\x4e\x4f"
    "\xcc\x4d\x8d\xe5\xe5\x02\x00\x50\x4b\x03\x04\x14\x00\x00\x00\x08"
    "\x00\x00\x00\x21\x5c\xca\xa9\xc4\x91\x0b\x00\x00\x00\x09\x00\x00"
    "\x00\x0f\x00\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x50\x6c\x61\x79"
    "\x2e\x62\x61\x74\x73\x48\x4d\xce\xc8\x57\xc8\x4f\x4b\x03\x00\x50"
    "\x4b\x01\x02\x14\x00\x14\x00\x00\x00\x08\x00\x00\x00\x21\x5c\xaf"
    "\x51\xe3\x76\x0d\x00\x00\x00\x56\x00\x00\x00\x11\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x00\x80\x01\x00\x00\x00\x00\x48\x6f\x72"
    "\x6e\x65\x74\x2f\x68\x6f\x72\x6e\x65\x74\x2e\x65\x78\x65\x50\x4b"
    "\x01\x02\x14\x00\x14\x00\x00\x00\x00\x00\x00\x00\x21\x5c\x7d\xc5"
    "\x19\x0d\x09\x00\x00\x00\x09\x00\x00\x00\x11\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x00\x80\x01\x3c\x00\x00\x00\x48\x6f\x72\x6e"
    "\x65\x74\x2f\x52\x45\x41\x44\x4d\x45\x2e\x74\x78\x74\x50\x4b\x01"
    "\x02\x14\x00\x14\x00\x00\x00\x08\x00\x00\x00\x21\x5c\x40\x3f\xd4"
    "\x58\x09\x00\x00\x00\x28\x00\x00\x00\x0e\x00\x00\x00\x00\x00\x00"
    "\x00\x00\x00\x00\x00\x80\x01\x74\x00\x00\x00\x48\x6f\x72\x6e\x65"
    "\x74\x2f\x4c\x49\x43\x45\x4e\x53\x45\x50\x4b\x01\x02\x14\x00\x14"
    "\x00\x00\x00\x08\x00\x00\x00\x21\x5c\xd2\x61\x2c\x6e\x09\x00\x00"
    "\x00\x07\x00\x00\x00\x1e\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
    "\x00\x80\x01\xa9\x00\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x54\x48"
    "\x49\x52\x44\x5f\x50\x41\x52\x54\x59\x5f\x4e\x4f\x54\x49\x43\x45"
    "\x53\x2e\x74\x78\x74\x50\x4b\x01\x02\x14\x00\x14\x00\x00\x00\x08"
    "\x00\x00\x00\x21\x5c\x10\x00\x92\xbc\x0a\x00\x00\x00\x08\x00\x00"
    "\x00\x11\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x80\x01\xee"
    "\x00\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x68\x6f\x72\x6e\x65\x74"
    "\x2e\x69\x6e\x69\x50\x4b\x01\x02\x14\x00\x14\x00\x00\x00\x08\x00"
    "\x00\x00\x21\x5c\xca\xa9\xc4\x91\x0b\x00\x00\x00\x09\x00\x00\x00"
    "\x0f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x80\x01\x27\x01"
    "\x00\x00\x48\x6f\x72\x6e\x65\x74\x2f\x50\x6c\x61\x79\x2e\x62\x61"
    "\x74\x50\x4b\x05\x06\x00\x00\x00\x00\x06\x00\x06\x00\x82\x01\x00"
    "\x00\x5f\x01\x00\x00\x00\x00";
const std::string_view kZipBytes(kZip, sizeof kZip - 1);

// Where README.txt's stored text lies in kZip: its local header (at 60) and the 17-character name.
constexpr std::size_t kReadmeData = 60 + 30 + 17;

std::string repeat(const std::string& s, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) out += s;
    return out;
}

void test_versions() {
    CHECK(parse_version("0.9.0") == (Version{0, 9, 0}));
    CHECK(parse_version("1.0.1") == (Version{1, 0, 1}));
    CHECK(parse_version("v1.10.0") == (Version{1, 10, 0}));
    CHECK(parse_version("V2.0.0") == (Version{2, 0, 0}));
    CHECK(!parse_version("1.0"));
    CHECK(!parse_version("1.0.1.2"));
    CHECK(!parse_version("1.0.1-rc1"));
    CHECK(!parse_version(" 1.0.1"));
    CHECK(!parse_version("1..1"));
    CHECK(!parse_version("1.0.1234567890"));
    CHECK(!parse_version(""));
    CHECK_EQ(version_text({1, 2, 3}), std::string("1.2.3"));
    CHECK(is_newer({1, 10, 0}, {1, 9, 9}));
    CHECK(is_newer({2, 0, 0}, {1, 99, 99}));
    CHECK(is_newer({1, 0, 2}, {1, 0, 1}));
    CHECK(!is_newer({1, 0, 1}, {1, 0, 1}));
    CHECK(!is_newer({1, 0, 0}, {1, 0, 1}));
}

void test_answer() {
    const std::string answer =
        "{\"url\":\"x\",\"author\":{\"tag_name\":\"v9.9.9\"},\"tag_name\":\"v1.0.2\",\"name\":\"Hornet 1.0.2\","
        "\"assets\":[{\"name\":\"Hornet-1.0.2-win64.zip.sha256\",\"digest\":\"sha256:" + repeat("1", 64) +
        "\"},{\"name\":\"Hornet-1.0.2-win64.zip\",\"size\":2490271,\"digest\":\"sha256:" + repeat("AB", 32) +
        "\",\"uploader\":{\"name\":\"Hornet-1.0.2-win64.zip\"}}],\"body\":\"tag_name: \\\"v8.0.0\\\"\"}";
    CHECK(extract_tag_name(answer) == std::optional<std::string>("v1.0.2"));
    CHECK(extract_asset_sha256(answer, "Hornet-1.0.2-win64.zip") == std::optional<std::string>(repeat("ab", 32)));
    CHECK(extract_asset_sha256(answer, "Hornet-1.0.2-win64.zip.sha256") == std::optional<std::string>(repeat("1", 64)));
    CHECK(!extract_asset_sha256(answer, "Hornet-1.0.3-win64.zip"));
    CHECK(!extract_tag_name("{\"author\":{\"tag_name\":\"v1.0.2\"}}"));                   // nested only
    CHECK(!extract_tag_name("{\"tag_name\":\"v1.0\\u002e2\"}"));                           // an escape: refused
    CHECK(!extract_tag_name("{\"tag_name\":null}"));
    CHECK(!extract_tag_name("[{\"tag_name\":\"v1.0.2\"}]"));                               // not an object
    CHECK(!extract_tag_name("{\"tag_name\":\"v1.0.2\""));                                  // cut short
    CHECK(!extract_tag_name("<html>rate limited</html>"));
    CHECK(!extract_asset_sha256("{\"assets\":[{\"name\":\"a.zip\",\"digest\":\"sha512:" + repeat("0", 64) + "\"}]}",
                                "a.zip"));
    CHECK(!extract_asset_sha256("{\"assets\":[{\"name\":\"a.zip\"}]}", "a.zip"));
    CHECK(!extract_asset_sha256("{\"assets\":[{\"name\":\"a.zip\",\"digest\":\"sha256:" + repeat("g", 64) + "\"}]}",
                                "a.zip"));
}

void test_offer() {
    Question q;
    q.current = {0, 9, 0};
    CHECK(!update_to_offer(q));  // no answer
    q.latest_tag = "v1.0.2";
    CHECK(update_to_offer(q) == (Version{1, 0, 2}));
    q.enabled = false;
    CHECK(!update_to_offer(q));
    q.enabled = true;
    q.notified = "1.0.2";
    CHECK(!update_to_offer(q));  // asked already
    q.notified = "1.0.3";
    CHECK(!update_to_offer(q));  // a later one asked about
    q.notified = "0.9.0";
    CHECK(update_to_offer(q) == (Version{1, 0, 2}));
    q.notified = "nonsense";
    CHECK(update_to_offer(q) == (Version{1, 0, 2}));
    q.latest_tag = "v0.9.0";
    CHECK(!update_to_offer(q));  // the running one
    q.latest_tag = "v1.0.2-beta";
    CHECK(!update_to_offer(q));
    CHECK_EQ(asset_name({1, 0, 2}), std::string("Hornet-1.0.2-win64.zip"));
    CHECK_EQ(asset_path({1, 0, 2}),
             std::string("/danisandoval/Hornet/releases/download/v1.0.2/Hornet-1.0.2-win64.zip"));
}

void test_urls() {
    const auto u = parse_url("https://Release-Assets.githubusercontent.com/github-production/1?sp=r&sig=x#frag");
    CHECK(u && u->https && u->port == 443 && u->host == "release-assets.githubusercontent.com");
    CHECK(u && u->path == "/github-production/1?sp=r&sig=x");
    const auto l = parse_url("http://localhost:8765");
    CHECK(l && !l->https && l->port == 8765 && l->host == "localhost" && l->path == "/");
    CHECK(!parse_url("ftp://github.com/x"));
    CHECK(!parse_url("https://user@github.com/x"));
    CHECK(!parse_url("https://github.com:0/x"));
    CHECK(!parse_url("https:///x"));
    const auto ok = [](const char* url, std::string_view test) { return redirect_allowed(*parse_url(url), test); };
    CHECK(ok("https://github.com/a", ""));
    CHECK(ok("https://objects.githubusercontent.com/a", ""));
    CHECK(ok("https://release-assets.githubusercontent.com/a", ""));
    CHECK(!ok("http://objects.githubusercontent.com/a", ""));
    CHECK(!ok("https://githubusercontent.com.evil.example/a", ""));
    CHECK(!ok("https://evilgithubusercontent.com/a", ""));
    CHECK(!ok("https://github.com.evil.example/a", ""));
    CHECK(!ok("https://example.com/a", ""));
    CHECK(ok("http://localhost:8765/a", "localhost"));
    CHECK(!ok("https://github.com/a", "localhost"));
    // Without a test base, endpoints() points at GitHub.
    const Endpoints e = endpoints();
    CHECK(e.test_host.empty() || e.test_host == "localhost" || e.test_host == "127.0.0.1");
    CHECK(e.test_host.empty() ? e.api.host == "api.github.com" && e.api.https : !e.api.https);
}

void test_zip() {
    std::vector<ZipEntry> out;
    std::string error;
    CHECK(read_zip(kZipBytes, package_entries(), out, error));
    CHECK_EQ(out.size(), std::size_t(4));
    if (out.size() == 4) {
        CHECK_EQ(out[0].name, std::string("Hornet/hornet.exe"));
        CHECK_EQ(out[0].data, "MZ" + repeat("hornet ", 12));
        CHECK_EQ(out[1].data, std::string("read me\r\n"));
        CHECK_EQ(out[2].data, repeat("GPL ", 10));
        CHECK_EQ(out[3].data, std::string("notices"));
    }
    CHECK(!read_zip(kZipBytes, {"Hornet/missing.txt"}, out, error));
    CHECK(!read_zip(kZipBytes.substr(0, kZipBytes.size() - 22), package_entries(), out, error));  // cut: no end record
    CHECK(!read_zip("", package_entries(), out, error));
    std::string broken(kZipBytes);
    broken[52] = char(broken[52] ^ 0x5a);  // inside hornet.exe's deflated bytes
    CHECK(!read_zip(broken, package_entries(), out, error));
    std::string stored(kZipBytes);
    stored[kReadmeData] = 'X';  // README.txt's stored text: its CRC-32 no longer matches
    CHECK(!read_zip(stored, {"Hornet/README.txt"}, out, error));
    CHECK(error.find("CRC") != std::string::npos);
}

void test_install(const fs::path& dir) {
    fs::create_directories(dir);
    const fs::path exe = dir / "hornet.exe";
    std::string error;
    CHECK(write_file_atomic(exe, "MZold", error));
    CHECK(write_file_atomic(dir / "hornet.ini", "[game]\r\nmine = 1\r\n", error));
    CHECK(write_file_atomic(dir / "hornet.sav", "save", error));
    CHECK(write_file_atomic(dir / "Play.bat", "@echo off", error));
    CHECK(write_file_atomic(dir / "README.txt", "old readme", error));
    std::vector<ZipEntry> entries;
    CHECK(read_zip(kZipBytes, package_entries(), entries, error));
    // A package whose program is not one: nothing changes.
    std::vector<ZipEntry> bad = entries;
    bad[0].data = "not a program";
    std::vector<std::string> notes;
    CHECK(!install(exe, bad, notes, error));
    std::string text;
    CHECK(read_file(exe, text, error) && text == "MZold");
    CHECK(!fs::exists(dir / "hornet.exe.new") && !fs::exists(dir / "hornet.exe.old"));
    // The swap.
    CHECK(install(exe, entries, notes, error));
    CHECK(notes.empty());
    CHECK(read_file(exe, text, error) && text == "MZ" + repeat("hornet ", 12));
    CHECK(read_file(dir / "hornet.exe.old", text, error) && text == "MZold");
    CHECK(read_file(dir / "README.txt", text, error) && text == "read me\r\n");
    CHECK(read_file(dir / "LICENSE", text, error) && text == repeat("GPL ", 10));
    CHECK(read_file(dir / "hornet.ini", text, error) && text == "[game]\r\nmine = 1\r\n");
    CHECK(read_file(dir / "hornet.sav", text, error) && text == "save");
    CHECK(read_file(dir / "Play.bat", text, error) && text == "@echo off");
    CHECK(!fs::exists(dir / "hornet.exe.new"));
    // A second update replaces the first one's leftover; the next start removes it.
    CHECK(install(exe, entries, notes, error));
    CHECK(remove_old_program(exe));
    CHECK(!fs::exists(dir / "hornet.exe.old"));
    CHECK(remove_old_program(exe));
    CHECK(fs::exists(exe));
}

void test_sha256() {
    const std::string empty = sha256_hex("");
    CHECK(empty.empty() || empty == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
#ifdef _WIN32
    CHECK_EQ(sha256_hex("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
#endif
}

}  // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / ("hornet_test_update_" + std::to_string(::_getpid()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    test_versions();
    test_answer();
    test_offer();
    test_urls();
    test_zip();
    test_install(dir);
    test_sha256();
    fs::remove_all(dir, ec);
    return spe::test::result();
}
