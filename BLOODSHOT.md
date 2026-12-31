# BloodShot

**BloodShot** is the `disgustingusting-web` fork of [Yeetbot159/Yeetshot](https://github.com/Yeetbot159/Yeetshot). Its `xbox-series-5gb` branch mirrors upstream `xbox-series-5gb` so it can fast-forward cleanly; the fork notes live on the `bloodshot` branch. The fork tracks our **Blood 0.0.28 launcher core rework**, **static-CRT `ys_core.dll` packaging**, and **Xbox Series S testing**.

No game files, keys, saves, ROMFS/ExeFS, or crash dumps are stored in this repository.

BloodShot is an unofficial fork. It is not endorsed by Yeetbot159, the YeetShot maintainers or the contributors credited in the upstream `README.md`. Releases, downloads, support and the upstream issue tracker stay with [Yeetbot159/Yeetshot](https://github.com/Yeetbot159/Yeetshot).

## Branches

| Branch | What it holds | Base |
| --- | --- | --- |
| `xbox-series-5gb` | Exact mirror of upstream `xbox-series-5gb`; fast-forward only, with no fork commits | Upstream `xbox-series-5gb` (kept in sync) |
| `bloodshot` | Fork notes: this file and the fork notice in `README.md` | Upstream `xbox-series-5gb` plus the fork-notes commits |
| `blood-rework` | The Blood 0.0.28 launcher core rework and its checks | Fork `xbox-series-5gb` `28e9a3a1` (upstream `09a66b72` plus the earlier `BLOODSHOT.md` commit) |

## What we worked on (Blood rework — `blood-rework` branch)

The Blood rework lives on the fork branch `blood-rework`, based on `28e9a3a1` (upstream `09a66b72` plus the earlier `BLOODSHOT.md` commit). It does not change `Yeetbot159/Yeetshot`. Summary of what was built and tested on PC:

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
- **CI:** `.github/actions/blood-setup` downloads pinned Blood 0.0.28; `.github/workflows/release.yml` runs the launcher/Blood checks on the renderer part and sets up Blood for the package job.
- **Skills:** the four `yeetshot-blood-*` skills are in `.claude/skills/` on `blood-rework`.

## PC verification results on `blood-rework` (base `28e9a3a1`, Blood 0.0.28 default profile)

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

- **Console UWP load test:** `ys_core.dll` (static CRT, `std.sys.SystemFs`, `std.hot`) has **not** yet been loaded inside a real UWP app on an Xbox Series S/X. The local `1.0.0.0` smoke package used `-NoTools`, a placeholder D3D12 renderer, and a self-signed cert.
- **Series S next console test (#45 on a nightly newer than `v4.2.0.171`):** collect the Precompile `shared memory:` lines, green-cube timing, bright/opal/missing character checks, and bare-foliage visual check (RGTC1 64x64 BC4 volume lead from Test 13; BC4 block targets `7fbf7850` and the later fixes are not in `v4.2.0.171`).
- **Future sync:** `xbox-series-5gb` mirrors upstream directly, so fast-forward it from `Yeetbot159/Yeetshot`; `bloodshot` holds this file and its README notice on top of the current upstream tip; `blood-rework` is based on the older base `28e9a3a1` (upstream `09a66b72`), so bring newer upstream commits into it only when needed, re-run the PC checks, and keep ABI 2 frozen or bump its version when its exports change.

## Credit and license

BloodShot is a fork of YeetShot by Yeetbot159, which is a fork of Longshot, which is a fork of Hookshot by NotRexed. All credit for the launcher, renderer, builder, optimisers, mods and the other upstream work belongs to YeetShot, Longshot, Hookshot and their contributors; the upstream `README.md` has the full Credits and License sections, and BloodShot keeps them. The fork's own changes are under the same GPL-3.0-or-later license.
