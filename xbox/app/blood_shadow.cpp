// Shadow mode for the Blood core (blood/yscore_abi -> ys_core.dll): the profile, cap and game settings calls are made
// next to the C++ functions they mirror and only differences are logged. All launcher results still come from the C++
// functions; nothing here changes behavior. The C++ path stays active until a console run shows 0 differences.
#include "blood_shadow.h"

#include <cstring>
#include <string>
#include <vector>

#include "ys_core.h"

namespace longshot_xbox::blood_shadow {
namespace {

constexpr uint32_t kAbiVersion = 2;

// (the ABI's index maps: yscore_abi/abi.blood and yscore/profiles.blood)
uint32_t mode_index(Mode mode) {
    switch (mode) {
    case Mode::series_s: return 1;
    case Mode::series_x: return 2;
    case Mode::automatic: return 0;
    }
    return 0;
}

uint32_t console_index(Model console) {
    switch (console) {
    case Model::series_s: return 1;
    case Model::series_x: return 2;
    case Model::series_x_devkit: return 3;
    case Model::xbox_one: return 4;
    case Model::unknown: return 0;
    }
    return 0;
}

// (one ys_core.dll call next to the C++ value: blood_last_trap_code() is read at once because the next Blood call
//  replaces it; a trap is a difference even when the returned zero sentinel happens to equal the C++ value)
template <typename T, typename Call>
void compare_call(const Log& log, Result& r, const std::string& what, Call&& call, T cpp) {
    const T blood = call();
    const int32_t trap = blood_last_trap_code();
    ++r.checks;
    if (blood != cpp) {
        ++r.differences;
        log("Blood shadow: difference in " + what + ": Blood " + std::to_string(blood) + ", C++ " +
            std::to_string(cpp) + ".");
    }
    if (trap != 0) {
        ++r.differences;
        log("Blood shadow: difference in trap code after " + what + ": Blood " + std::to_string(trap) + ", C++ 0.");
    }
}

// (the three profile fields every mode/console pair and the active profile expose: index 1 is Series X, 0 Series S)
void compare_profile(const Log& log, Result& r, const Profile& cpp, uint32_t mi, uint32_t ci,
                     const std::string& where) {
    const bool cpp_series_x = cpp.key && std::string(cpp.key) == "series_x";
    compare_call(log, r, "ys_profile_index" + where, [&] { return ys_profile_index(mi, ci); },
                 cpp_series_x ? 1u : 0u);
    compare_call(log, r, "ys_profile_memory_mb" + where, [&] { return ys_profile_memory_mb(mi, ci); },
                 static_cast<uint64_t>(cpp.memory_mb));
    compare_call(log, r, "ys_compile_jobs" + where, [&] { return ys_compile_jobs(mi, ci); },
                 static_cast<uint64_t>(cpp.compile_jobs));
}

void compare_cap(const Log& log, Result& r, const Profile& cpp, uint32_t mi, uint32_t ci,
                 const std::string& where, uint64_t limit) {
    compare_call(log, r, "ys_renderer_memory_cap_mb" + where + " limit " + std::to_string(limit),
                 [&] { return ys_renderer_memory_cap_mb(mi, ci, limit); },
                 static_cast<uint64_t>(renderer_memory_cap_mb(cpp, limit)));
}

// (the settings text is compared byte for byte; a difference line gives the lengths, not the text, so it stays one log line)
void compare_settings(const Log& log, Result& r, const std::string& what, uint32_t mode, uint32_t console,
                      const std::string& output_res, const Profile& cpp_profile) {
    const std::string cpp_text = game_settings(cpp_profile, output_res);
    std::vector<uint8_t> buf(cpp_text.size() + 256, 0);
    const uint64_t n = ys_game_settings(mode, console, reinterpret_cast<const uint8_t*>(output_res.data()),
                                        output_res.size(), buf.data(), buf.size());
    const int32_t trap = blood_last_trap_code();
    const bool same = n == cpp_text.size() && std::memcmp(buf.data(), cpp_text.data(), cpp_text.size()) == 0;
    ++r.checks;
    if (!same) {
        ++r.differences;
        const std::string got = n == cpp_text.size() ? "different text (" + std::to_string(n) + " bytes)"
                                                     : std::to_string(n) + " bytes";
        log("Blood shadow: difference in " + what + ": Blood gave " + got + ", C++ text is " +
            std::to_string(cpp_text.size()) + " bytes.");
    }
    if (trap != 0) {
        ++r.differences;
        log("Blood shadow: difference in trap code after " + what + ": Blood " + std::to_string(trap) + ", C++ 0.");
    }
}

}  // namespace

Result selftest(const Log& log) {
    Result r;
    const uint32_t abi = ys_abi_version();
    const int32_t abi_trap = blood_last_trap_code();
    ++r.checks;
    if (abi_trap != 0) {
        ++r.differences;
        log("Blood shadow: difference in trap code after ys_abi_version: Blood " + std::to_string(abi_trap) +
            ", C++ 0.");
    }
    if (abi != kAbiVersion) {
        ++r.differences;
        log("Blood shadow: difference in ys_abi_version: Blood " + std::to_string(abi) + ", C++ expects " +
            std::to_string(kAbiVersion) + "; self-test skipped.");
        return r;
    }
    const Mode modes[] = {Mode::automatic, Mode::series_s, Mode::series_x};
    const Model consoles[] = {Model::unknown, Model::series_s, Model::series_x, Model::series_x_devkit, Model::xbox_one};
    const uint64_t limits[] = {0, 1ull << 20, 5ull << 30, 8ull << 30};
    const char* resolutions[] = {"1280x720", "1920x1080"};
    for (Mode mode : modes) {
        for (Model console : consoles) {
            const Profile& cpp = profile_for(mode, console);
            const uint32_t mi = mode_index(mode), ci = console_index(console);
            const std::string where = "(" + std::to_string(mi) + ", " + std::to_string(ci) + ")";
            compare_profile(log, r, cpp, mi, ci, where);
            for (uint64_t limit : limits) compare_cap(log, r, cpp, mi, ci, where, limit);
            for (const char* res : resolutions) {
                const std::string res_text(res);
                compare_settings(log, r, "ys_game_settings" + where + " " + res_text, mi, ci, res_text, cpp);
            }
        }
    }
    log("Blood shadow: self-test " + std::to_string(r.checks) + " checks, " + std::to_string(r.differences) +
        " differences (ABI " + std::to_string(abi) + ").");
    return r;
}

Result check_active(const Profile& profile, uint64_t expected_limit_bytes, const std::string& output_res, const Log& log) {
    Result r;
    // (the profile the launcher actually uses: active_profile's Auto + Series X <= 5.5 GB fallback to Series S is the
    //  launcher shell's rule and is not in yscore_abi. An explicit mode makes the ABI return the chosen profile
    //  whatever the console index is; the profile fields, cap and settings are then checked for that profile.)
    const std::string key = profile.key ? profile.key : "?";
    const bool series_x = key == "series_x";
    const uint32_t mi = series_x ? 2u : 1u;
    const uint32_t ci = 0;
    const std::string where = "(active " + key + ")";
    compare_profile(log, r, profile, mi, ci, where);
    compare_cap(log, r, profile, mi, ci, where, expected_limit_bytes);
    compare_settings(log, r, "ys_game_settings" + where + " " + output_res, mi, ci, output_res, profile);
    log("Blood shadow: active profile " + key + ", " + std::to_string(r.checks) + " checks, " +
        std::to_string(r.differences) + " differences.");
    return r;
}

}  // namespace longshot_xbox::blood_shadow
