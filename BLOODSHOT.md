# BloodShot

**BloodShot** is the `disgustingusting-web` fork of [Yeetbot159/Yeetshot](https://github.com/Yeetbot159/Yeetshot). Its default branch is `bloodshot`, where the fork notes, the **Blood 0.0.28 launcher core rework**, **static-CRT `ys_core.dll` packaging** and fork CI live. Its `xbox-series-5gb` branch mirrors upstream `xbox-series-5gb` so it can fast-forward cleanly. The fork also tracks **Xbox Series S testing**.

No game files, keys, saves, ROMFS/ExeFS, or crash dumps are stored in this repository.

BloodShot is an unofficial fork. It is not endorsed by Yeetbot159, the YeetShot maintainers or the contributors credited in the upstream `README.md`. Releases, downloads, support and the upstream issue tracker stay with [Yeetbot159/Yeetshot](https://github.com/Yeetbot159/Yeetshot). This fork publishes no releases of its own.

## Branches

| Branch | What it holds | Base |
| --- | --- | --- |
| `xbox-series-5gb` | Mirror of upstream `xbox-series-5gb`; fast-forward only, with no fork commits | Upstream `xbox-series-5gb` (fast-forwarded from upstream) |
| `bloodshot` | Default branch: fork notes (this file and the fork notice in `README.md`), the Blood 0.0.28 launcher core rework, the guarded upstream workflows and BloodShot CI | Upstream `xbox-series-5gb` plus the fork commits and the merge of `blood-rework` |
| `blood-rework` | The Blood 0.0.28 launcher core rework and its checks (merged into `bloodshot`) | Fork `xbox-series-5gb` `28e9a3a1` (upstream `09a66b72` plus the earlier `BLOODSHOT.md` commit) |

## Fork workflows and CI

- **Guarded upstream workflows:** `release.yml` (Xbox Release), `pc-release.yml` (PC Release) and `website.yml` (Update the website) run every job only when `github.repository == 'Yeetbot159/Yeetshot'`; `codefloe.yml` has the same guard on its jobs. On `bloodshot` (the default branch) and `blood-rework` every job is skipped, so a scheduled Xbox Release run no longer fails for a missing `RELEASE_SIGNING_KEY`, and these workflows cannot publish a release or a nightly from the fork or tell the upstream website to update. Refs that still carry upstream's workflow files unguarded (the pure mirror `xbox-series-5gb` and older topic branches) keep upstream's failing path on a manual run or tag; the fork has no signing or site secrets, so those runs cannot publish a release or update the website either.
- **BloodShot CI (`bloodshot-ci.yml`):** runs on pushes to `bloodshot` and `blood-rework`, on pull requests and by hand (`workflow_dispatch`). It sets up pinned Blood 0.0.28 (`.github/actions/blood-setup`), runs `blood check`, `blood lint` and `blood test`, runs the launcher tests with the Blood shadow parity check (`xbox/app/test/run.ps1`), runs the static-CRT/UWP import gate (`uwp_gap.py --pe ys_core.dll --strict`), and builds an unsigned `-NoTools` test package (`Longshot.msix`) with the D3D12 renderer. `package.ps1 -D3D12 -NoTools` checks the package (required files, no app-local `vcruntime140*.dll` at the package root and the same import gate on the packaged `ys_core.dll`). The unsigned MSIX is uploaded as the `BloodShot-xbox-test-unsigned` artifact (7 days). It needs no signing key and publishes no release. The workflow also has a `website` job that installs the website dependencies with `npm ci` and runs the production build with `npm run build` on Node.js 24.
- **Signed test package (`signed-test-package.yml`):** manual `workflow_dispatch` workflow with a `version` input (default `4.3.1.0`). It builds the D3D12 renderer and a signed `-NoTools` `Longshot.msix` with the same self-signed `CN=LongshotXbox` certificate flow as the local build, runs `package.ps1 -D3D12 -NoTools`, verifies the package signature with `signtool verify /pa`, and uploads the `BloodShot-xbox-test-signed` artifact (7 days) with `Longshot.msix`, `LongshotXbox.cer` and `test-package-info.txt` (commit, version, SHA-256, certificate). It needs no signing key and publishes no release.
- **Unsigned package build:** `xbox/app/build.ps1 -Unsigned` packs the `.msix` with `makeappx` and skips `signtool` and the certificate export.

## What we worked on (Blood rework)

The Blood rework lives on the fork branch `blood-rework`, based on `28e9a3a1` (upstream `09a66b72` plus the earlier `BLOODSHOT.md` commit), and is merged into `bloodshot`. It does not change `Yeetbot159/Yeetshot`. Summary of what was built and tested on PC:

- **Pinned toolchain:** Blood `0.0.28` (`#905363dd`), workspace members `yscore`, `yscore_abi`, and `ysctl`.
- **Portable core (`blood/yscore/`):** `profiles`, `settings`, `build_progress`, `optimise_progress`, `last_run`, and `logs`, with `MemFs`-backed Blood tests matching the C++ launcher rules. Updated for the synced base:
  - profiles: Series S `resolution=3`, `sharpness=30`, and `anisotropic_filtering=0` on both profiles; `game_settings_with` mirrors the C++ optional Game language, overlay, Upscaler and Frame generation rows (ABI 2 `ys_game_settings` keeps the empty-option text).
  - settings: `shadow_res` default 1024 and the game-language, overlay, upscaler and frame-generation fields; an empty `game_language=` clears the language as in C++.
  - last run: the 4-line file (`state`, `version`, `status`, `free_mb`) and the `crashed` state.
  - JSON text: spaces after the colon and quoted values handled as in the synced C++.
- **C ABI (`blood/yscore_abi/`):** ABI version `2`, **30 exports** (`ys_core.dll`, generated `ys_core.h`, `ys_core.lib`), caller-owned `@repr(C)` progress structs, opaque `std.hot` handles for `LastRun`, strict UTF-8 for paths/versions/status lines, lossy UTF-8 for builder output lines, and no heap pointers crossing the boundary. ABI 2 stays frozen: the synced C++ `BuildProgress` is now time-based and `LastRun` has a 4th `free_mb` line and a `crashed` state, which the ABI 2 exports do not expose yet.
- **Shadow mode (`xbox/app/blood_shadow.{h,cpp}`):** Runs Blood exports beside the active C++ launcher functions and logs any difference (including traps via `blood_last_trap_code()`). The C++ path remains active until console parity is proven.
- **Static-CRT recipe for `ys_core.dll`:**

  ```blood
  ffi: Ffi {
      windows: Link { libs: ["libucrt", "libvcruntime"] }
      symbols: [...]
  }
  ```

  - Eliminates all `vcruntime140.dll` and UCRT API-set imports from `ys_core.dll`.
  - Blood 0.0.28 notes: both `libucrt` and `libvcruntime` are required (`libcmt` causes duplicate symbols; `/NODEFAULTLIB` is rejected in `ld_flags`).
- **Packaging & UWP gates (`xbox/app/build.ps1`, `xbox/app/test/package.ps1`, `xbox/app/test/blood.ps1`):**
  - Packages `ys_core.dll` and `blood-LICENSE.txt` beside `Longshot.exe` (does not package `ysctl.exe`).
  - Rejects any app-local `vcruntime140*.dll` at the package root (`^vcruntime140[^/]*\.dll$`; bundled `tools/python/vcruntime140*.dll` stays separate).
  - Extracts `ys_core.dll` and runs `uwp_gap.py --pe ys_core.dll --strict` so any import outside `WindowsApp.lib` fails packaging.
- **CI:** `.github/actions/blood-setup` downloads pinned Blood 0.0.28; `.github/workflows/bloodshot-ci.yml` runs the Blood checks, launcher tests, static-CRT import gate and the unsigned test package, and also has a `website` job that installs and builds the website; `.github/workflows/release.yml` (upstream-only) runs the launcher/Blood checks on the renderer part and sets up Blood for the package job.
- **Skills:** the four `yeetshot-blood-*` skills are in `.claude/skills/` on `blood-rework`.

## PC verification results (recorded on `blood-rework`, base `28e9a3a1`, Blood 0.0.28 default profile)

| Check | Result |
| --- | --- |
| `blood check` / `blood lint` | `ok: check`, **0 lint findings** |
| `blood test` | **48 passed, 0 failed** |
| `test_app` (synced C++ launcher tests) | **all passed** |
| `ys_core.dll` size (static CRT) | **478,208 bytes** |
| `ys_core.dll` SHA-256 | `84b31722f82dc4fccda79f793144d7eb1ecc7a9ec00c09ea283003018bcbc976` |
| Direct import DLLs | `KERNEL32.dll`, `bcrypt.dll`, `api-ms-win-core-synch-l1-2-0.dll` |
| `uwp_gap.py --pe ys_core.dll --strict` | **108 of 108** imports in `WindowsApp.lib` (**0 outside**) |
| `blood_shadow_test.exe` (`/MT`, no `vcruntime140.dll`) | **all passed (0 failed)**; 136-check self-test, 0 differences (ABI 2; game settings check covers the empty-option text) |
| Local `-NoTools` smoke MSIX | `1.0.0.0`, 3.41 MB, 19 entries, 11 required files; `package.ps1 -D3D12 -NoTools` passed |

## Still unverified / next steps

- **Console UWP load test:** `ys_core.dll` (static CRT, `std.sys.SystemFs`, `std.hot`) has **not** yet been loaded inside a real UWP app on an Xbox Series S/X. The local `1.0.0.0` smoke package used `-NoTools`, a placeholder D3D12 renderer, and a self-signed cert. See the [Series S `ys_core.dll` load-test checklist](docs/user/series-s-ys-core-load-test.md).
- **Series S next console test (#45 on a nightly newer than `v4.2.0.171`):** collect the Precompile `shared memory:` lines, green-cube timing, bright/opal/missing character checks, and bare-foliage visual check (RGTC1 64x64 BC4 volume lead from Test 13; BC4 block targets `7fbf7850` and the later fixes are not in `v4.2.0.171`).
- **Future sync:** `xbox-series-5gb` mirrors upstream directly, so fast-forward it from `Yeetbot159/Yeetshot`; merge the mirror into `bloodshot` (the default branch) to keep the fork current. `bloodshot-ci.yml` runs the PC checks and the website install and production build on every push to `bloodshot` and `blood-rework`; bring newer upstream commits into `blood-rework` only when needed, re-run the PC checks, and keep ABI 2 frozen or bump its version when its exports change.

## Upstream maintainer notes (issues #45 and #46)

After the 4.3.0 nightly (`ecc5d254`), the upstream maintainer added these notes to `handover.md` for issues that remain open:

- **Issue #45 (green cubes, warping water):** No explanation yet. Ask when they appear; look for draws whose texture is missing. Testers should report which nightly they see them on and what the log shows around those frames.
- **Issue #46 (closes with the memory full):** Two large shaders made at once; that is stopped since 4.2.0.175. A crash report from 4.3.0, if it still happens, would help confirm whether the fix holds.

Both issues are tracked upstream. BloodShot's `xbox-series-5gb` mirror now includes the 4.3.0 nightly commit (`4e95e300`) that carries the issue 48 pool-parts fix and the handover notes above.

## Credit and license

BloodShot is a fork of YeetShot by Yeetbot159, which is a fork of Longshot, which is a fork of Hookshot by NotRexed. All credit for the launcher, renderer, builder, optimisers, mods and the other upstream work belongs to YeetShot, Longshot, Hookshot and their contributors; the upstream `README.md` has the full Credits and License sections, and BloodShot keeps them. The fork's own changes are under the same GPL-3.0-or-later license.
