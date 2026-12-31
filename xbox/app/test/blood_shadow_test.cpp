// The Blood core in shadow on a PC: the ys_core.dll C ABI calls match the C++ launcher function they mirror
// (profiles, renderer memory cap, the default empty-option game settings text, optimise progress, JSON text, build
// start and the last run), using the DLL built from blood/. The synced C++ BuildProgress is time-based while ABI 2 is
// frozen, so the build progress block checks the ABI 2 contract itself. Its last-run section follows
// xbox/app/test/test_app.cpp.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "../blood_shadow.h"
#include "../build_progress.h"
#include "../last_run.h"
#include "../optimise_progress.h"
#include "ys_core.h"

namespace fs = std::filesystem;
namespace lx = longshot_xbox;

namespace {

const uint8_t* bytes_of(const std::string& s) {
    return reinterpret_cast<const uint8_t*>(s.data());
}

std::string text_of(const std::vector<uint8_t>& buf, uint64_t n) {
    return std::string(reinterpret_cast<const char*>(buf.data()), static_cast<size_t>(n));
}

std::string abi_build_words(const yscore_BuildProgress& b) {
    std::vector<uint8_t> buf(256, 0);
    const uint64_t n = ys_build_progress_words(&b, buf.data(), buf.size());
    return text_of(buf, n);
}

std::string abi_optimise_words(const yscore_OptimiseProgress& o) {
    std::vector<uint8_t> buf(256, 0);
    const uint64_t n = ys_optimise_words(&o, buf.data(), buf.size());
    return text_of(buf, n);
}

std::string abi_json_text(const std::string& line, const char* key) {
    std::vector<uint8_t> buf(256, 0);
    const std::string k(key);
    const uint64_t n = ys_json_text(bytes_of(line), line.size(), bytes_of(k), k.size(), buf.data(), buf.size());
    return text_of(buf, n);
}

std::string abi_start_words(uint64_t seconds) {
    std::vector<uint8_t> buf(128, 0);
    const uint64_t n = ys_start_words(seconds, buf.data(), buf.size());
    return text_of(buf, n);
}

bool abi_start_failed(const std::string& line) {
    return ys_start_failed(bytes_of(line), line.size()) != 0;
}

bool abi_last_run_place(uint64_t h, const std::string& file) {
    return ys_last_run_place(h, bytes_of(file), file.size()) != 0;
}

bool abi_last_run_started(uint64_t h, const std::string& version) {
    return ys_last_run_started(h, bytes_of(version), version.size()) != 0;
}

bool abi_last_run_status(uint64_t h, const std::string& line) {
    return ys_last_run_status(h, bytes_of(line), line.size()) != 0;
}

std::string abi_last_run_before(uint64_t h) {
    std::vector<uint8_t> buf(2048, 0);
    const uint64_t n = ys_last_run_before(h, buf.data(), buf.size());
    return text_of(buf, n);
}

std::string path_utf8(const fs::path& p) {
    const std::u8string u = p.generic_u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}

}  // namespace

int main() {
    int failures = 0;
    const auto check = [&](bool ok, const char* what) {
        std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    std::vector<std::string> lines;
    const auto log = [&](const std::string& s) {
        lines.push_back(s);
        std::printf("  %s\n", s.c_str());
    };

    const auto all = lx::blood_shadow::selftest(log);
    check(all.checks > 0 && all.differences == 0,
          "the Blood DLL matches the C++ profiles, caps and settings for every mode and console");
    check(!lines.empty() && lines.back().find("0 differences") != std::string::npos,
          "the self-test logs one summary line with 0 differences");

    lines.clear();
    const uint64_t limits[] = {0, 5ull << 30, 8ull << 30};
    for (uint64_t limit : limits) {
        const auto s = lx::blood_shadow::check_active(lx::series_s(), limit, "1280x720", log);
        const auto x = lx::blood_shadow::check_active(lx::series_x(), limit, "1920x1080", log);
        check(s.checks > 0 && s.differences == 0 && x.checks > 0 && x.differences == 0,
              "the active Series S and Series X profile, cap and settings match at this limit");
    }
    check(lines.size() == size_t{6} && lines.back().find("0 differences") != std::string::npos,
          "each active check logs one summary line with 0 differences");

    // (a difference is reported: a profile whose memory and job count differ from the Blood core logs a line per field)
    lines.clear();
    lx::Profile fake = lx::series_s();
    fake.memory_mb += 1;
    fake.compile_jobs += 1;
    const auto bad = lx::blood_shadow::check_active(fake, 0, "1280x720", log);
    bool logged_memory = false;
    for (const auto& line : lines) {
        if (line.find("difference in ys_profile_memory_mb") != std::string::npos) logged_memory = true;
    }
    check(bad.differences == 2 && logged_memory, "a mismatched profile logs a difference line for each changed field");

    // (the build's progress bar, from longshot-builder's own lines: the frozen ABI 2 BuildProgress contract. The synced
    //  base's C++ BuildProgress is now time-based (line(s, now), words(now)) with another words format, so this checks
    //  the ABI's own output; the launcher does not call these progress exports yet.)
    {
        yscore_BuildProgress b{};
        ys_build_progress_init(&b);
        check(b.fraction < 0 && abi_build_words(b).empty(),
              "Blood ABI: no build bar before the builder says anything");
        const auto feed = [&](const std::string& line) {
            ys_build_progress_line(&b, bytes_of(line), line.size());
        };
        const auto same = [&](const char* words) {
            return abi_build_words(b) == words;
        };
        feed(R"({"v":1,"type":"progress","stage":"read","fraction":0.5,"overall":0.075})");
        check(same("7%"), "Blood ABI: the build's share, not the step's, before the forecast");
        feed(R"({"v":1,"type":"compile_plan","changed":2,"total":3})");
        feed(R"({"v":1,"type":"unit","name":"lifted_1.ll","seconds":0.0,"result":"cached"})");
        feed(R"({"v":1,"type":"unit","name":"lifted_2.ll","seconds":4.0,"result":"failed"})");
        feed(R"({"v":1,"type":"unit","name":"lifted_2.ll","seconds":9.0,"result":"retried"})");
        feed(R"({"v":1,"type":"build_progress","fraction":0.42,"seconds":1061})");
        check(same("42%  |  2 of 3 files  |  about 18 min left"),
              "Blood ABI: the build's share, the files and the time left");
        feed(R"({"v":1,"type":"progress","stage":"compile","fraction":0.9,"overall":0.8})");
        feed(R"({"v":1,"type":"build_progress","fraction":0.40,"seconds":7500})");
        check(same("42%  |  2 of 3 files  |  about 2 h 5 min left"),
              "Blood ABI: the build bar follows the forecast and never goes back");
        feed(R"({"v":1,"type":"build_progress","fraction":1.0,"seconds":0})");
        check(b.fraction < 1, "Blood ABI: not full before the build is done");
        feed("clang: error: not a line of JSON \"type\":");
        feed(R"({"v":1,"type":"done","folder":"x","seconds":812.0})");
        check(same("100%  |  2 of 3 files"), "Blood ABI: full when the build is done");
        uint8_t tiny[1] = {};
        check(ys_build_progress_words(&b, tiny, sizeof tiny) == 0,
              "Blood ABI: an output buffer too small for the build words returns 0");
        ys_build_progress_init(&b);
        check(b.fraction < 0 && b.seconds_left == 0 && b.files_done == 0 && b.files == 0 && !b.forecast &&
                  abi_build_words(b).empty(),
              "Blood ABI: build progress init resets the state");
    }
    check(abi_json_text(R"({"v":1,"type":"error","text":"clang: \"a.o\" in E:\\Longshot\\work\nis not for \u001bit"})", "text") ==
              R"(clang: "a.o" in E:\Longshot\work is not for  it)" &&
              abi_json_text(R"({"type":"log"})", "text").empty() &&
              abi_json_text(R"({"text":"cut short\)", "text") == "cut short\\",
          "Blood ABI: a builder's message is whole past a quoted name, its paths as they are");

    {
        const std::string line = R"({"v":1,"type":"error","text":"clang: \"a.o\""})";
        const std::string key = "text";
        uint8_t tiny[1] = {};
        check(ys_json_text(bytes_of(line), line.size(), bytes_of(key), key.size(), tiny, sizeof tiny) == 0,
              "Blood ABI: an output buffer too small for a JSON text field returns 0");
    }

    // (Optimise ROMFS: one bar over its steps: Blood ABI next to the C++ OptimiseProgress)
    {
        yscore_OptimiseProgress o{};
        ys_optimise_init(&o);
        lx::OptimiseProgress cpp;
        check(o.fraction < 0 && abi_optimise_words(o).empty(), "Blood ABI: no optimise bar before the optimiser starts");
        const auto same = [&](const char* words) {
            return abi_optimise_words(o) == words && cpp.words() == words && o.fraction == cpp.fraction;
        };
        ys_optimise_begin(&o, 0);
        cpp.begin(lx::OptimiseProgress::copy);
        ys_optimise_bytes(&o, 4ull << 30, 16ull << 30);
        cpp.bytes(4ull << 30, 16ull << 30);
        check(same("5%  |  step 1 of 6  |  4.0 of 16.0 GB"), "Blood ABI: the copy's share and its bytes");
        ys_optimise_begin(&o, 2);
        cpp.begin(lx::OptimiseProgress::mips);
        check(same("30%  |  step 3 of 6"), "Blood ABI: a step left out is behind it");
        const std::string progress_line = "progress: 100/200";
        const bool line_blood = ys_optimise_line(&o, bytes_of(progress_line), progress_line.size()) != 0;
        const bool line_cpp = cpp.line(progress_line);
        uint8_t tiny_opt[1] = {};
        check(ys_optimise_words(&o, tiny_opt, sizeof tiny_opt) == 0,
              "Blood ABI: an output buffer too small for the optimise words returns 0");
        check(line_blood && line_cpp && same("47%  |  step 3 of 6  |  100 of 200 files"),
              "Blood ABI: an optimiser's own line moves the bar");
        const std::string mip_line = "  500 mip-dropped, 0 skipped";
        const std::string soon_line = "progress: soon";
        check(ys_optimise_line(&o, bytes_of(mip_line), mip_line.size()) == 0 &&
                  ys_optimise_line(&o, bytes_of(soon_line), soon_line.size()) == 0 &&
                  ys_optimise_line(&o, nullptr, 0) == 0 && !cpp.line(mip_line) && !cpp.line(soon_line) && !cpp.line(""),
              "Blood ABI: an optimiser's other lines are messages");
        ys_optimise_begin(&o, 5);
        cpp.begin(lx::OptimiseProgress::sizes);
        const std::string zero_line = "progress: 0/0", past_line = "progress: 9/3";
        const bool zero_blood = ys_optimise_line(&o, bytes_of(zero_line), zero_line.size()) != 0;
        const bool past_blood = ys_optimise_line(&o, bytes_of(past_line), past_line.size()) != 0;
        const bool zero_cpp = cpp.line(zero_line);
        const bool past_cpp = cpp.line(past_line);
        check(zero_blood && past_blood && zero_cpp && past_cpp && o.fraction == 1 && cpp.fraction == 1,
              "Blood ABI: optimise progress never goes past the end");
        const double at = o.fraction;
        ys_optimise_begin(&o, 0);
        cpp.begin(lx::OptimiseProgress::copy);
        check(o.fraction == at && cpp.fraction == at, "Blood ABI: nor back");
        ys_optimise_init(&o);
        check(o.fraction < 0 && o.step == 0 && o.done == 0 && o.total == 0 && abi_optimise_words(o).empty(),
              "Blood ABI: optimise init resets the state");
    }
    check(abi_start_words(7) == "Starting the game  |  7 s" && abi_start_words(125) == "Starting the game  |  2 min 05 s" &&
              lx::start_words(7) == "Starting the game  |  7 s" && lx::start_words(125) == "Starting the game  |  2 min 05 s",
          "Blood ABI: how long the game's start has taken");
    {
        uint8_t tiny[1] = {};
        check(ys_start_words(125, tiny, sizeof tiny) == 0,
              "Blood ABI: an output buffer too small for the start words returns 0");
    }
    check(abi_start_failed("The Direct3D 12 renderer did not start, so the game has sound and no picture.") &&
              abi_start_failed("rx: device lost") &&
              !abi_start_failed("No picture after 60 seconds: the renderer is still starting") &&
              !abi_start_failed("rx: the Direct3D 12 back end did not start: Vulkan instead"),
          "Blood ABI: the start's bar stops once no picture will come, not before");

    // (the game's last run: what the next start says of one that nobody closed: Blood ABI next to the C++ LastRun)
    {
        const fs::path dir = fs::temp_directory_path() / "longshot-last-run-blood";
        const fs::path file = dir / "last_run.txt";
        fs::remove_all(dir);
        fs::create_directories(dir);
        const std::string path = path_utf8(file);
        const std::string version = "v4.0.43.0";
        const std::string status = "status: 22:05:09, 3:00 in: 4100 MB in use";

        uint64_t h = ys_last_run_new();
        check(h != 0 && abi_last_run_place(h, path), "Blood ABI: last run handle placed on its file");
        check(abi_last_run_before(h).empty(), "Blood ABI: no run before: nothing to say");
        check(abi_last_run_status(h, "status: too early") && !fs::exists(file), "Blood ABI: a status with no game kept nothing");
        check(abi_last_run_started(h, version) && abi_last_run_status(h, status), "Blood ABI: the run starts and keeps its status");
        check(abi_last_run_before(h).empty() && fs::exists(file), "Blood ABI: the run that goes on is not the one before");
        check(ys_last_run_free(h) == 1 && ys_last_run_free(h) == 0 && !abi_last_run_place(h, path),
              "Blood ABI: a last run handle is freed once");

        h = ys_last_run_new();
        const bool second_placed = abi_last_run_place(h, path);
        uint8_t tiny_last[8] = {};
        check(second_placed && ys_last_run_before(h, tiny_last, sizeof tiny_last) == 0 && fs::exists(file),
              "Blood ABI: a too-small last run output buffer returns 0 and keeps the notice");
        const std::string said = abi_last_run_before(h);
        check(said.find("v4.0.43.0") != std::string::npos && said.find("4100 MB in use") != std::string::npos &&
                  ys_last_run_free(h) == 1,
              "Blood ABI: a game that just stopped is told, with its last status");
        h = ys_last_run_new();
        check(abi_last_run_place(h, path) && abi_last_run_before(h).empty() && ys_last_run_free(h) == 1,
              "Blood ABI: and once");

        // (the C++ class on another file: the same crash state, version and status as the Blood ABI notice)
        const fs::path cpp_file = dir / "last_run_cpp.txt";
        {
            lx::LastRun run(cpp_file);
            run.started(version);
            run.status(status);
        }
        const lx::LastRun::Before cpp_last = lx::LastRun(cpp_file).before();
        check(cpp_last.crashed && cpp_last.version == version && cpp_last.status == status &&
                  said.find(version) != std::string::npos && said.find(status) != std::string::npos,
              "Blood ABI: the last run notice matches the C++ LastRun state and status");

        h = ys_last_run_new();
        check(abi_last_run_place(h, path) && abi_last_run_started(h, "v") && ys_last_run_suspended(h, 1) &&
                  ys_last_run_free(h) == 1,
              "Blood ABI: a suspended last run is kept");
        h = ys_last_run_new();
        check(abi_last_run_place(h, path) && abi_last_run_before(h).empty() && ys_last_run_free(h) == 1,
              "Blood ABI: one the console froze first was closed as usual");

        h = ys_last_run_new();
        check(abi_last_run_place(h, path) && abi_last_run_started(h, "v") && ys_last_run_suspended(h, 1) &&
                  ys_last_run_suspended(h, 0) && ys_last_run_free(h) == 1,
              "Blood ABI: a last run that went on after the freeze is kept");
        h = ys_last_run_new();
        const bool resumed_placed = abi_last_run_place(h, path);
        const std::string resumed_said = abi_last_run_before(h);
        check(resumed_placed && !resumed_said.empty() && ys_last_run_free(h) == 1,
              "Blood ABI: but not one that went on after it");

        h = ys_last_run_new();
        check(abi_last_run_place(h, path) && abi_last_run_started(h, "v") && ys_last_run_ended(h) == 1 &&
                  abi_last_run_status(h, "status: late") && ys_last_run_suspended(h, 0) && ys_last_run_free(h) == 1,
              "Blood ABI: an ended last run takes no more status or suspend");
        h = ys_last_run_new();
        check(!fs::exists(file) && abi_last_run_place(h, path) && abi_last_run_before(h).empty() &&
                  ys_last_run_free(h) == 1,
              "Blood ABI: a game that ended itself leaves nothing");
        fs::remove_all(dir);
    }

    // (a bad Blood call returns 0 and puts its trap code where blood_last_trap_code() finds it; the shadow compares
    //  read it directly after every call because the next Blood call replaces it)
    {
        uint8_t buf[64] = {};
        const uint64_t n = ys_game_settings(0, 1, buf, sizeof(buf), buf, sizeof(buf));   // (overlapping writable output)
        const int32_t trap = blood_last_trap_code();
        check(n == 0 && trap != 0, "a trapped Blood call returns 0 and reports its trap code at once");
    }

    std::printf("%s (%d failed)\n", failures ? "FAILED" : "all passed", failures);
    return failures != 0;
}
