---
name: yeetshot-blood-build-test
description: Build and check the YeetShot fork's Blood core. Part of the separate YeetShot Blood skill set, not the normal yeetshot-* skills. Use for blood check, lint, test, Blood 0.0.28 setup, building ys_core.dll and ys_core.h, running xbox/app/test/blood.ps1 or run.ps1, Blood parity tests in blood_shadow_test.cpp, full MSIX packaging with ys_core.dll, UWP import scans, and reporting exactly what ran on PC versus console. Do not use for non-Blood YeetShot launcher work.
---

# Building and checking the Blood core

Blood work in `disgustingusting-web/BloodShot` (branch `blood-rework`, based on the synced `xbox-series-5gb`)
uses Blood 0.0.28, Visual Studio `cl`, and the PowerShell scripts under `xbox/app/`. Keep synthetic data
only in tests; never add game files, saves or ROMFS. Push to `BloodShot` only, never to `Yeetbot159/Yeetshot`.

**The normal game-free suite (`mise run test` / `tests/run_all.py`) does not run the Blood workspace
checks.** CI covers Blood through `xbox/app/test/run.ps1` in `.github/workflows/release.yml` and the
launcher package build. Run the Blood commands below explicitly.

## Blood compiler and workspace commands

The pinned compiler is `0.0.28` (`blood/workspace.blood`). Locally it is usually at
`$HOME/AppData/Local/Programs/Blood/bin/blood.exe` in Git Bash or
`%LOCALAPPDATA%\Programs\Blood\bin\blood.exe` on Windows; it may not be on `PATH`. `Get-BloodExe` in
`xbox/common.ps1` resolves `-Blood`, `BLOOD_BIN_DIR`, `PATH`, then the default folder. CI uses
`.github/actions/blood-setup`, which downloads the pinned zip (SHA-256
`096ab95093b94792736121437f43f5eed7a240d14030196c126db79dd1f6aa0b`), checks it, and sets `BLOOD_BIN_DIR`.

From `Yeetshot/blood`:

```sh
BLOOD="$HOME/AppData/Local/Programs/Blood/bin/blood.exe"   # adjust to the local install
"$BLOOD" check
"$BLOOD" lint
"$BLOOD" test
"$BLOOD" build ysctl.main -o 'build\ysctl.exe'
"$BLOOD" build yscore_abi --emit cdylib --emit-header 'build\ys_core.h' -o 'build\ys_core.dll'
```

`blood check`, `blood lint` (0 findings required) and `blood test` are mandatory before reporting Blood
work done. `Build-BloodCore` in `xbox/common.ps1` runs both builds and verifies that `ys_core.dll`,
`ys_core.h`, `ys_core.lib` and `ysctl.exe` exist in `blood/build/`. `ysctl.exe` is a development CLI and
is not copied into the MSIX.

## Launcher tests

- `xbox/app/test/blood.ps1` runs Blood `check`, `lint`, `test`, builds the core, compiles
  `blood_shadow_test.cpp` + `xbox/app/blood_shadow.cpp` + `profiles.cpp` with MSVC `cl` against
  `blood/build/ys_core.lib`, copies `ys_core.dll` beside the test, removes any old
  `vcruntime140*.dll` from an earlier dynamic-CRT run, and runs the parity test.
- `xbox/app/test/run.ps1` first builds/runs `test_app.exe` (portable C++ parts, uses Visual Studio `cl`
  or `-Mingw <llvm-mingw>` for `test_app.cpp` only) and then calls `blood.ps1` (which always needs `cl` and
  Blood).
- From the repo root:

```powershell
powershell -ExecutionPolicy Bypass -File xbox\app\test\blood.ps1
powershell -ExecutionPolicy Bypass -File xbox\app\test\run.ps1
```

- `blood_shadow_test.cpp` includes `ys_core.h`, so a header/ABI mismatch shows up as a compile error.
  It links `ys_core.lib`, reads `blood_last_trap_code()` immediately after shadow calls (a trap is a
  difference even when the returned value equals C++), and uses temporary folders under the system temp
  directory for `LastRun` tests; it removes them afterward.

## Test layers to update

1. **Blood unit tests** (`blood/yscore/*_tests.blood`): mirror the matching section of
   `xbox/app/test/test_app.cpp` with synthetic data. Use `provide { std.sys.MemFs }` for `LastRun` file
   tests, cover missing/partial lines, reset/default state, clamping and invalid values. `LastRun` also has
   a test that a too-small `before_fitting` leaves the file for the next call.
2. **ABI tests** (`blood/yscore_abi/abi_tests.blood`): call exported functions directly as Blood functions.
   Check ABI version, struct init/reset, output-buffer 0 sentinel, invalid UTF-8, stale/double-free handle
   behavior, and state transitions.
3. **C++ parity tests** (`xbox/app/test/blood_shadow_test.cpp`): keep the profile/cap/default game-settings
   checks (136-check self-test, 0 differences; the ABI 2 game settings check covers the empty-option text, and
   the four optional rows are covered by Blood unit tests for `game_settings_with`); for
   JSON/optimise/start/last-run compare Blood ABI results with the
   C++ classes (`LastRun` now returns a `Before` struct, so compare its crash state, version and status with
   the Blood notice). The synced C++ `BuildProgress` is time-based (`line(s, now)`, `words(now)`) with a new
   words format, so the ABI 2 BuildProgress block checks its frozen contract only; the launcher does not
   call those progress exports. Cover the too-small buffer paths.
4. **Packaging checks** (`xbox/app/test/package.ps1`): requires `ys_core.dll` and `blood-LICENSE.txt`,
   rejects an app-local `vcruntime140*.dll` at the package root (`^vcruntime140[^/]*\.dll$`; the separate
   `tools/python/vcruntime140*.dll` for bundled Python is allowed), and extracts `ys_core.dll` to run
   `uwp_gap.py --pe ys_core.dll --strict` so any import outside `WindowsApp.lib` fails (the static-CRT core
   needs none); D3D12 packages also need `longshot_d3d12.dll`, `spirv_to_dxil.dll`,
   `spirv_to_dxil-LICENSE.txt`, `dxil.dll`.

## Full launcher build and package

- `xbox/app/build.ps1` calls `Build-BloodCore` first, compiles `Longshot.exe` with `cl` and links
  `ys_core.lib`, copies `ys_core.dll` and `blood-LICENSE.txt` (no root `vcruntime140.dll`: the Blood core
  links the C runtime statically and `Longshot.exe` is `/MT`), then packages.
- In CI (`.github/workflows/release.yml`) the Blood setup action runs on the renderer part before
  `xbox/app/test/run.ps1`; the release package job sets up Blood again before `xbox/app/build.ps1` and
  `package.ps1 -D3D12 -Version ...`. Do not weaken these steps when editing Blood packaging.
- For a local PC-only smoke build when the console toolchain/inputs are unavailable, the fork's verification
  used real `libc++.dll`/`libunwind.dll` where available and a placeholder D3D12 renderer (earlier runs used
  dummy 8-byte DLLs) with:

```powershell
powershell -ExecutionPolicy Bypass -File xbox\app\build.ps1 -NoTools -Version 1.0.0.0 `
  -Mingw <folder with bin\libc++.dll and libunwind.dll> `
  -RendererD3D12 <dummy or real DLL>
powershell -ExecutionPolicy Bypass -File xbox\app\test\package.ps1 -Msix xbox\out\Longshot.msix -D3D12 -NoTools -Version 1.0.0.0
```

  Label this as a build-graph/package check, not a runtime or console test. Real packaging needs the
  repository toolchain and renderers; clean temporary dummy folders afterward. Python must be on `PATH`
  for `build.ps1`'s manifest/asset steps.

## UWP import scan

```sh
python -I xbox/tools/uwp_gap.py --pe blood/build/ys_core.dll
```

The static-CRT build reports **108 of 108** imports in `WindowsApp.lib` (0 outside; no `vcruntime140.dll`
and no UCRT API-set imports). Re-run it after adding filesystem or OS calls and report any new gap. This
scan does not prove the console runs the API; a UWP/console run is still required for `std.sys.SystemFs`
and `std.hot`.

## When to run which check

- Every Blood change: `blood check`, `blood lint`, `blood test`.
- Any change to the ABI, its header, `blood_shadow`, or the tests: `xbox/app/test/run.ps1` (or
  `blood.ps1` when `test_app.cpp` did not change).
- A change to the DLL or package contents: full launcher build and `package.ps1` too.
- A change to OS calls, `SystemFs` or imports: `uwp_gap.py --pe blood/build/ys_core.dll` too.
- Do not commit or push unless asked. Clean temporary test/dummy folders.
- Report only what you saw: commands run, pass/fail counts, build/package result, and what could not be
  checked. Say clearly when a console/UWP run is still unverified.
- Known benign warnings in C++ headers: MSVC warns C4996 for `sscanf` in `build_progress.h`, `last_run.h`
  and `crash_report.h`, and `fopen` in `d3d_storetrial.h`; they are pre-existing, not caused by Blood changes.

## Current snapshot (2026-12-31)

- Toolchain `0.0.28`; ABI version `2`; branch `blood-rework` on `disgustingusting-web/BloodShot`, based on
  `xbox-series-5gb` `28e9a3a1`.
- Blood `check` and `lint` (0 findings) passed; `blood test` passed all 48 tests (after the synced-base
  updates to profiles, settings, last-run, JSON text). `test_app` passed all checks; `blood_shadow_test`
  passed all checks (136-check self-test, 0 differences) with the static-CRT `ys_core.dll` in a folder with
  no `vcruntime140.dll`.
- Full launcher build with the Blood core and placeholder renderer passed; `ys_core.dll` is 478,208 bytes
  (SHA-256 `84b31722f82dc4fccda79f793144d7eb1ecc7a9ec00c09ea283003018bcbc976`); `package.ps1` accepted the
  11 required files in the 3.41 MB, 19-entry package, rejected a root `vcruntime140.dll`, and checks the
  extracted `ys_core.dll` with `uwp_gap.py --strict` (108 of 108 imports in `WindowsApp.lib`, 0 outside).
- Shadow self-test covers profiles, renderer cap and the ABI 2 default game settings text. Progress, JSON,
  start and `LastRun` ABI calls are checked by `blood_shadow_test.cpp` on a PC; the launcher does not call
the progress exports yet.
- The file-backed `LastRun` ABI and `std.sys.SystemFs` have not run in a UWP/console process; the static-CRT
  `ys_core.dll` has not yet been loaded inside a UWP package or on a Series S/X.
