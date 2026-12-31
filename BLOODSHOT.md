# BloodShot

**BloodShot** is the `disgustingusting-web` fork of [Yeetbot159/Yeetshot](https://github.com/Yeetbot159/Yeetshot), synced to upstream `xbox-series-5gb` and tracking our **Blood 0.0.28 launcher core rework**, **static-CRT `ys_core.dll` packaging**, and **Xbox Series S testing**.

No game files, keys, saves, ROMFS/ExeFS, or crash dumps are stored in this repository.

## What we worked on (Blood rework — local fork branch)

The Blood rework lives in a separate local branch based on `xbox-v4.0.43` and is not yet rebased onto the synced `xbox-series-5gb` tip. Summary of what was built and tested on PC:

- **Pinned toolchain:** Blood `0.0.28` (`#905363dd`), workspace members `yscore`, `yscore_abi`, and `ysctl`.
- **Portable core (`blood/yscore/`):** `profiles`, `settings`, `build_progress`, `optimise_progress`, `last_run`, and `logs`, with `MemFs`-backed Blood tests matching the C++ launcher rules.
- **C ABI (`blood/yscore_abi/`):** ABI version `2`, **30 exports** (`ys_core.dll`, generated `ys_core.h`, `ys_core.lib`), caller-owned `@repr(C)` progress structs, opaque `std.hot` handles for `LastRun`, strict UTF-8 for paths/versions/status lines, lossy UTF-8 for builder output lines, and no heap pointers crossing the boundary.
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

## PC verification results (Blood 0.0.28 default profile)

| Check | Result |
| --- | --- |
| `blood check` / `blood lint` | `ok: check`, **0 lint findings** |
| `blood test` | **47 passed, 0 failed** |
| `ys_core.dll` size (static CRT) | **472,064 bytes** (dynamic baseline was 337,920 bytes; +134,144) |
| `ys_core.dll` SHA-256 | `b4098e50918553842c5fda39d9936b0a50ba0b743353b1ec12d63c1c0244976e` |
| Direct import DLLs | `KERNEL32.dll`, `WS2_32.dll`, `api-ms-win-core-synch-l1-2-0.dll`, `bcrypt.dll` |
| `uwp_gap.py --pe ys_core.dll --strict` | **108 of 108** imports in `WindowsApp.lib` (**0 outside**) |
| `blood_shadow_test.exe` (`/MT`, no `vcruntime140.dll`) | **all passed (0 failed)**; 136-check self-test, 0 differences (ABI 2) |
| Local `-NoTools` smoke MSIX | `1.0.0.0`, 3.26 MB, 19 entries, 11 required files; `package.ps1 -D3D12 -NoTools` passed |

## Still unverified / next steps

- **Console UWP load test:** `ys_core.dll` (static CRT, `std.sys.SystemFs`, `std.hot`) has **not** yet been loaded inside a real UWP app on an Xbox Series S/X. The local `1.0.0.0` smoke package used `-NoTools`, a placeholder D3D12 renderer, and a self-signed cert.
- **Rebase Blood rework onto synced `xbox-series-5gb`:** port `blood/`, `xbox/app/blood_shadow.{h,cpp}`, the packaging checks, and the four `yeetshot-blood-*` skills cleanly onto the latest upstream tip on a feature branch.
- **Series S next console test (#45 on `v4.2.0.168+`):** collect the Precompile `shared memory:` lines, green-cube timing, bright/opal/missing character checks, and bare-foliage visual check (RGTC1 64x64 BC4 volume lead from Test 13).
