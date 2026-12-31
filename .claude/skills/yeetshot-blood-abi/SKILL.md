---
name: yeetshot-blood-abi
description: C ABI and launcher shadow contract for the YeetShot fork's Blood core (yscore_abi -> ys_core.dll and ys_core.h). Part of the separate YeetShot Blood skill set, not the normal yeetshot-* skills. Use when adding or changing ys_core exports, caller-owned @repr(C) progress structs, LastRun handle calls, output buffer rules, ABI version bumps, shadow-mode checks in blood_shadow.cpp, or packaging ys_core.dll for the Xbox UWP app. Do not use for non-Blood YeetShot launcher work.
---

# YeetShot Blood C ABI and shadow mode

`blood/yscore_abi/abi.blood` is the only code the C++ launcher calls in Blood. It builds a cdylib
(`ys_core.dll`) and generated header (`ys_core.h`) plus import library (`ys_core.lib`) under
`blood/build/`. Keep the boundary thin and expose only what the launcher needs.

## Export surface (ABI version 2 on 2026-12-31)

| Group | Exports | Contract |
| --- | --- | --- |
| Version | `ys_abi_version` | Returns `2`. Bump when an export's meaning/signature changes or a caller must check a new export. |
| Profiles/settings | `ys_profile_index`, `ys_profile_memory_mb`, `ys_compile_jobs`, `ys_renderer_memory_cap_mb`, `ys_game_settings` | Index maps: mode 0 auto, 1 series_s, 2 series_x; console 0 unknown, 1 series_s, 2 series_x, 3 series_x_devkit, 4 xbox_one. Settings text is UTF-8 and returns its length, or 0 if input is not UTF-8 or output is too small. |
| Build progress | `ys_build_progress_init`, `ys_build_progress_line`, `ys_build_progress_words`, `ys_json_text` | Caller owns `yscore_BuildProgress` (`fraction: f64`, `seconds_left/files_done/files: u32`, `forecast: bool`). Line input is a byte slice; words output copies UTF-8 into `out`. |
| Optimise progress/start | `ys_optimise_init`, `ys_optimise_begin`, `ys_optimise_bytes`, `ys_optimise_line`, `ys_optimise_words`, `ys_start_words`, `ys_start_failed` | Caller owns `yscore_OptimiseProgress` (`fraction: f64`, `step: u32`, `done/total: u64`). Steps 0 copy, 1 downscale, 2 mips, 3 heaps, 4 models, 5 sizes. `ys_optimise_line` returns 1 when it parsed a progress line, else 0. |
| Last run | `ys_last_run_new`, `ys_last_run_free`, `ys_last_run_place`, `ys_last_run_started`, `ys_last_run_status`, `ys_last_run_suspended`, `ys_last_run_ended`, `ys_last_run_before` | Opaque shared `std.hot` handle (u64) holding file/version/status/free_mb/running state. Methods return 1 on an accepted call and 0 on invalid/stale/busy handle or invalid UTF-8. `before` returns message bytes or 0 (a crash notice for state `running` or `crashed`; none for `suspended`). |

The full generated declarations are in `blood/build/ys_core.h` after a build; never edit that file.
`yeetshot-blood-build-test` owns the build, check, package and UWP scan commands.

**Synced-base note (ABI 2 stays frozen):** the synced `xbox-series-5gb` C++ moved past ABI 2 in several
places: `BuildProgress` is time-based and words(now) has another format; `LastRun` writes a 4th `free_mb`
line and has a `crashed` state, and `before()` returns a `Before` struct; `game_settings` has four optional
lines. ABI 2 keeps the old signatures and meanings. `blood_shadow_test.cpp` checks the frozen progress
exports against their own contract, compares LastRun state/version/status with `Before`, and still checks
profiles, cap and default game settings (136 checks, 0 differences). ABI 2 `ys_game_settings` covers the
empty-option text only: `profiles.blood`'s `game_settings_with` mirrors the four optional rows and has
Blood unit tests, but no ABI export uses it.

## Buffer, UTF-8 and error rules

- No heap pointer crosses the boundary. Inputs are borrowed slices; outputs are caller-owned buffers.
- `write_text(text, mut out)` in `abi.blood` writes only when `bytes.len() <= out.len()` and returns the
  byte length, otherwise 0. Empty text, a too-small buffer and failed parsing all use 0 as the sentinel;
  callers size for the known text (there is no required-size query).
- `ys_last_run_before` gets the room left in `out` and calls `before_fitting(capacity)`. If the notice does
  not fit it returns 0 and leaves the state file intact for a later call. Keep this property when changing
  the ABI or `LastRun`.
- Use strict `from_utf8_slice` for paths, versions and status lines (0 on invalid UTF-8). Use
  `from_utf8_lossy` for builder output lines and JSON keys so odd bytes cannot trap a parser call.
- `LastRun` file operations use `std.sys.SystemFs` inside `provide { std.sys.SystemFs } { ... }`; the
  handle calls must not overlap. `std.hot.try_with_box_mut` is non-blocking and returns `.None` when busy;
  a future launcher wrapper must serialize calls with its own mutex, like the C++ `LastRun` class does.
  Freeing a stale handle returns 0 without trapping.
- C++ `LastRun` reads raw bytes and locks its own mutex. The Blood core reads UTF-8 text and leaves locking
  to the caller. State strings from the launcher are UTF-8; keep this difference in mind if adding tests.

## Changing the ABI safely

1. Add the `yscore` function/type first, with Blood tests beside it.
2. Add a thin `@export("ys_...")` wrapper in `abi.blood`. Do not duplicate parser logic in the ABI; convert
   slices, call `yscore`, copy output.
3. Add every new export name to `ffi: Ffi { symbols: [...] }` in `blood/yscore_abi/package.blood`.
4. Bump `ys_abi_version` in `blood/yscore_abi/abi.blood` **and** `kAbiVersion` in
   `xbox/app/blood_shadow.cpp`; also update the version assertion in `blood/yscore_abi/abi_tests.blood`.
5. Add ABI tests in `abi_tests.blood` (direct calls are plain Blood function calls).
6. Extend `xbox/app/test/blood_shadow_test.cpp` against the generated header and C++ classes.
7. Rebuild with `Build-BloodCore` and check the generated header's `static_assert` sizes/alignments and C/C++
   compatibility.
8. Run the checks owned by `yeetshot-blood-build-test` (launcher test, package build/check when the DLL
   or package content changed, and the UWP import scan).

## Shadow mode and the C++ path

- `xbox/app/blood_shadow.{h,cpp}` is compiled into the launcher. `selftest()` calls the profile, renderer
  cap and game settings exports next to the C++ functions for all modes/consoles/limits/resolutions and
  logs differences; `check_active()` checks the active profile, cap and settings. Every call reads
  `blood_last_trap_code()` immediately; a trap counts as a difference even if the value matches.
- Shadow mode changes no launcher behavior. The launcher still uses the C++ results. Do not switch call
  sites to the Blood ABI until PC parity and a console run show 0 differences.
- Progress, JSON, start and `LastRun` exports are covered by the PC test `blood_shadow_test.cpp`. The
  launcher does not call them yet. Keep `blood_shadow.h/.cpp` comments accurate about that scope.
- `kAbiVersion` in `blood_shadow.cpp` must match `ys_abi_version()`; otherwise selftest logs a version
  difference and skips its parity checks.

## Header and packaging details

- `Build-BloodCore` in `xbox/common.ps1` builds `ys_core.dll`, `ys_core.h`, `ys_core.lib` and `ysctl.exe`.
  Commands and expected outputs are in `yeetshot-blood-build-test`.
- Generated header definitions: a `@repr(C)` struct `yscore.BuildProgress` becomes
  `typedef struct yscore_BuildProgress { ... } yscore_BuildProgress;` with C `_Static_assert` and C++
  `static_assert` size/alignment checks. `mut s: yscore.BuildProgress` is a pointer; by-value struct
  parameters appear as `const ... *`.
- `xbox/app/build.ps1` builds Blood first and packages `ys_core.dll` and `blood-LICENSE.txt` beside
  `Longshot.exe`. `ys_core.dll` links the C runtime statically (`blood/yscore_abi/package.blood` uses
  `windows: Link { libs: ["libucrt", "libvcruntime"] }`), so the package root has no app-local
  `vcruntime140.dll` (bundled `tools/python/vcruntime140*.dll` is separate); `ysctl.exe` is not packaged.
- `xbox/app/test/package.ps1` requires `ys_core.dll` and `blood-LICENSE.txt` in the MSIX, rejects a root
  `vcruntime140*.dll` (`^vcruntime140[^/]*\.dll$`), and runs `uwp_gap.py --pe ys_core.dll --strict` on the
  extracted DLL. Keep those checks in sync with packaging changes.
- UWP/AppContainer: `uwp_gap.py --pe` reads the DLL's import table. Standard file APIs used by `SystemFs`
  must stay inside `WindowsApp.lib`; the static-CRT build has **108 of 108** imports in `WindowsApp.lib`
  (0 outside, no `vcruntime140.dll` or UCRT API-set imports). Desktop parity tests do not prove
  UWP/console behavior; say so in the result.
