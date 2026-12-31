---
name: yeetshot-blood-core
description: Entry point for the separate YeetShot Blood skill set, kept apart from the normal yeetshot-* skills. Use at the start of any Blood coding task in the disgustingusting-web/BloodShot fork (branch blood-rework) - adding portable launcher logic in blood/, changing the C ABI surface, or asking how the fork uses Blood. For Blood 0.0.28 patterns read yeetshot-blood-coding; for the ABI read yeetshot-blood-abi; for commands and checks read yeetshot-blood-build-test. Not for non-Blood launcher work.
---

# YeetShot's Blood core

The `blood/` workspace is specific to the `disgustingusting-web/BloodShot` fork (branch `blood-rework`). It rewrites portable Xbox launcher
logic in Blood 0.0.28 and builds a DLL the C++ launcher can call, plus a development CLI. The C++ launcher
stays the active path while shadow checks prove parity.

This is a separate skill set. The four `yeetshot-blood-*` skills live in `.claude/skills/` apart from the
upstream Longshot skills (`fix-with-test`, `measure`, `prior-work`, `release-benchmark`) and are saved
separately from the normal `yeetshot-*` account skills. Do not edit the normal `yeetshot-*` skills when
doing Blood work.

## Start here

1. Confirm the checkout is `disgustingusting-web/BloodShot` on branch `blood-rework` (based on its
   `xbox-series-5gb`, synced from `Yeetbot159/Yeetshot`). Its default branch is `xbox-series-5gb`; do not
   assume `main` is the default. Push Blood work to `BloodShot` only, never to `Yeetbot159/Yeetshot`.
2. Find the C++ file the task mirrors under `xbox/app/` and its checks in
   `xbox/app/test/test_app.cpp`. Read both before editing Blood.
3. Pick the focused skill:
   - `yeetshot-blood-coding` for Blood 0.0.28 syntax, effects, strings, `std.hot` and lint fixes.
   - `yeetshot-blood-abi` for `yscore_abi`, `ys_core.h`, export contracts and shadow mode.
   - `yeetshot-blood-build-test` for commands, test layers, packaging and CI checks.
4. Make the smallest change that keeps behavior equal to the C++ source. Do not change the launcher's
   active path unless the user asks for cutover.
5. Run the checks named in `yeetshot-blood-build-test` and report what was tested and what still needs a
   UWP/console run.

## Rules that apply to every Blood task

- **No game data leaves the PC.** Never add or share game files, keys, saves, ROMFS, ExeFS, built game
  modules, work folders, caches or logs from a game run. Blood tests use synthetic lines and temporary
  folders only.
- **Keep the C++ path active.** The launcher still uses its C++ results. Blood shadow mode only logs
  differences. Do not make Blood authoritative until PC parity and a console run show no differences.
- **Do not hand-edit generated files.** `blood/build/ys_core.h`, `ys_core.dll`, `ys_core.lib`,
  `ysctl.exe` and `xbox/out/` come from Blood or the build scripts.
- **Preserve unrelated working-tree edits.** Do not revert or rewrite changes the task did not make,
  such as other branch work or notes outside the Blood paths.
- **Do not commit or push** unless the user asks.
- **Be exact about verification.** PC tests do not prove UWP or console behavior, especially for
  `std.sys.SystemFs` and `std.hot` handle calls.

## Code map

| Path | What it is |
| --- | --- |
| `blood/workspace.blood` | Workspace members `yscore`, `yscore_abi`, `ysctl`; pins toolchain `0.0.28`. |
| `blood/yscore/` | Portable logic and tests: `profiles`, `settings`, `build_progress`, `optimise_progress`, `last_run`, `logs`, each with `*_tests.blood`. Effects use `std.sys.Fs`; tests use `MemFs`. |
| `blood/yscore_abi/` | The C ABI cdylib: `abi.blood` exports, `abi_tests.blood`, and `package.blood` `ffi.symbols` list. |
| `blood/ysctl/` | Development/demo CLI over `yscore`: `profile`, `estimate`, `scan`, `build-scan`. Built by `Build-BloodCore`, but not copied into the MSIX. |
| `xbox/app/` | Active C++ launcher code the Blood modules mirror: `profiles.*`, `settings.*`, `build_progress.h`, `optimise_progress.h`, `last_run.h`, `modules.*`. |
| `xbox/app/blood_shadow.{h,cpp}` | Launcher shadow mode for profile, cap and game-settings ABI calls. |
| `xbox/app/test/` | C++ tests: `test_app.cpp` (C++ parts), `blood_shadow_test.cpp` (ABI parity for profiles/cap/settings, optimise/start/last-run, and frozen ABI 2 progress checks), `blood.ps1`, `run.ps1`, `package.ps1` (rejects root `vcruntime140*.dll`, runs `uwp_gap.py --pe ys_core.dll --strict`). |
| `xbox/common.ps1` | `Get-BloodExe` (finds the pinned compiler) and `Build-BloodCore` (builds `ys_core` and `ysctl`). |
| `xbox/app/build.ps1` | Full launcher/package build; builds Blood first and bundles the static-CRT `ys_core.dll` and `blood-LICENSE.txt` (no root `vcruntime140.dll`). |
| `.github/actions/blood-setup/action.yml` | CI step that downloads pinned Blood 0.0.28 and sets `BLOOD_BIN_DIR`. |
| `.github/workflows/release.yml` | Runs the launcher/Blood checks and builds/packages the release with Blood. |
| `blood/LICENSE` | MIT notice for the Blood compiler/runtime; packaged as `blood-LICENSE.txt`. |

## Synced upstream notes (base 28e9a3a1)

- `profiles.blood` mirrors the synced `profiles.cpp`: Series S lines `resolution=3`, `sharpness=30`,
  `anisotropic_filtering=0`, and Series X `anisotropic_filtering=0`. `game_settings_with` mirrors the
  optional Game language, overlay (the two `fps_counter` keys), Upscaler (`dlss`) and Frame generation rows.
  ABI 2 `ys_game_settings` still writes only the empty-option lines with `output_res`.
- `settings.blood` mirrors the synced `settings.cpp`: new fields for game language, overlay, upscaler and
  frame generation, `shadow_res` default 1024, and an empty `game_language=` clears a saved language as in C++.
- `last_run.blood` mirrors the synced 4-line file (`state`, `version`, `status`, `free_mb`); state `crashed`
  is a crash notice. ABI 2 has no `free_mb` input or `crashed` export yet.
- The synced C++ `BuildProgress` is time-based (`line(s, now)`, `words(now)`) with a new words format. The
  ABI 2 progress exports stay frozen; `blood_shadow_test.cpp` checks their own contract because the
  launcher does not call them.

## Ownership boundaries

- `yscore` owns portable rules, state and file effects. It must not know about C ABI types or launcher UI.
- `yscore_abi` is a thin boundary: convert input slices, call `yscore`, copy output text into caller buffers.
  Do not duplicate parser or progress logic there.
- `blood_shadow` compares C++ results with ABI results. It must never change what the launcher uses.
- `ysctl` is a demonstration tool over `yscore`; keep it thin and do not add it to the package.
- Tests live beside the code they cover: Blood unit tests in the package, ABI tests in `yscore_abi`, C++
  parity tests under `xbox/app/test/`.

## Change order for a Blood port

1. Read the C++ header and source, then the matching `test_app.cpp` section. List the exact strings,
   edge cases and quirks the C++ code relies on.
2. Port the pure logic to `blood/yscore/<name>.blood` and add a `*_tests.blood` that mirrors the C++
   checks with synthetic inputs.
3. If the launcher needs it, add only the needed exports in `blood/yscore_abi/abi.blood`, add their names
   to `package.blood`, bump the ABI version in both `abi.blood` and `xbox/app/blood_shadow.cpp`, and extend
   `abi_tests.blood`.
4. Extend `xbox/app/test/blood_shadow_test.cpp` so the ABI matches the C++ class on the same scenarios.
5. Use `yeetshot-blood-build-test` for the exact check commands and reporting rules. Verify the current
   ABI version and shadow scope in `abi.blood` and `blood_shadow.h` before relying on a detail here.
