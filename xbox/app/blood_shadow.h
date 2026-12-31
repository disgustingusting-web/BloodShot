// Shadow mode for the Blood core (blood/yscore_abi -> ys_core.dll): calls the profile, renderer-cap and game-settings
// ABI functions next to the C++ launcher functions they mirror and reports differences. Portable C++ (no WinRT), so a
// PC test checks it (xbox/app/test). The progress and last-run ABI functions are checked on a PC by
// xbox/app/test/blood_shadow_test.cpp; they join these shadow calls when the launcher moves to them.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "profiles.h"

namespace longshot_xbox::blood_shadow {

struct Result {
    unsigned checks = 0;
    unsigned differences = 0;
};

// (the launcher writes these lines to launcher.log: one summary line per call and one line per difference)
using Log = std::function<void(const std::string&)>;

// Calls the ys_core.dll profile, cap and game settings ABI functions next to the C++ functions they mirror: all modes
// and consoles, the renderer cap at several app memory limits, and the game settings text at two output resolutions. It
// reads Blood's trap code directly after every call. It changes no launcher state or behavior: the C++ path stays in use.
Result selftest(const Log& log);

// Checks the profile the launcher is about to use (active_profile's chosen profile, the app memory limit and the
// Output resolution row) and its cap and game settings text. active_profile's Auto + low-memory fallback to Series S
// is the launcher shell's rule, not a yscore_abi call: this checks the chosen profile as an explicit mode. It
// changes no launcher state or behavior.
Result check_active(const Profile& profile, uint64_t expected_limit_bytes, const std::string& output_res, const Log& log);

}  // namespace longshot_xbox::blood_shadow
