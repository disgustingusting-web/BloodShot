---
name: yeetshot-blood-coding
description: Blood 0.0.28 coding patterns used by the YeetShot fork's blood/ workspace. Part of the separate YeetShot Blood skill set, not the normal yeetshot-* skills. Use when writing or changing .blood files, porting C++ launcher logic to yscore, adding std.hot handles or @repr(C) structs, using std.sys.Fs with MemFs tests, fixing Blood lint findings, or matching C++ parsing and formatting quirks. Covers effects, ownership, strings, bytes, numeric conversions, closures and compiler traps. Do not use for non-Blood YeetShot launcher work.
---

# Blood 0.0.28 patterns in YeetShot

These are the patterns that work in this fork's `blood/` workspace. The compiler is pinned to 0.0.28
(`blood/workspace.blood`); do not assume newer Blood syntax.

## Compiler and package layout

- On this PC the compiler is usually `"$HOME/AppData/Local/Programs/Blood/bin/blood.exe"` (Windows:
  `%LOCALAPPDATA%\Programs\Blood\bin\blood.exe`). It may not be on the bash `PATH`.
- Run `blood` commands from `Yeetshot/blood`. `Get-BloodExe` in `xbox/common.ps1` finds `-Blood`,
  `BLOOD_BIN_DIR`, `PATH`, then the default install folder; see `yeetshot-blood-build-test` for commands.
- A package has `namespace x`, a `Package { name version deps }` file, and `.blood` sources. Local
  dependencies use `Dep { name: "yscore", source: .Path { path: "../yscore" } }`.
- An ABI package lists every `@export` name in `package.blood`:
  `ffi: Ffi { windows: Link { libs: ["libucrt", "libvcruntime"] } symbols: ["ys_...", ...] }`. A missing symbol fails the cdylib build.
- For static CRT on Windows in Blood 0.0.28, keep both `"libucrt"` and `"libvcruntime"` in `Ffi.windows.libs` (order does not matter). Do not use `"libcmt"` (duplicate symbols with `vcruntime.lib`), do not rely on `"libucrt"` alone (leaves 11 `vcruntime140.dll` imports) or `"libvcruntime"` alone (leaves 20 UCRT API-set imports), and do not put `/NODEFAULTLIB` in `ld_flags` (0.0.28 rejects it).
- Tests are normal `test "name" { ... }` blocks in the package; files ending `_tests.blood` hold them.

## Signatures, effects and receivers

- Return type comes before `needs`/`fails`:
  `pub fn f(x: u64) -> str needs { std.sys.Fs } { ... }`.
- Methods: `pub fn Type.method(mut r: Type, ...) -> R needs { ... }`; a method that mutates uses a
  `mut` receiver. Void functions omit `-> ()`.
- `mut` arguments and `mut` receivers need a place. Pass a local (`mut p`), field or element, never a
  literal or call result. Bind a temporary first:
  `let run = LastRun.new(file); run.started("v")`, not `LastRun.new(file).started("v")`.
- `try { call()? } catch { ... }` handles failures. `?? fallback` defaults a failing call or an `Option`:
  `std.num.parse_f64(token) ?? 0.0`, `s.find(marker) ?? std.u64.MAX`, `std.sys.Fs.remove(path) ?? ()`.
- Catching a failure with an empty `()` or `""` triggers lint `empty_catch_swallow`. Prefer `?? ()` /
  `?? ""` for deliberate best-effort behavior, or log/re-fail. Keep `blood lint` at 0 findings.
- Name expected error types in catches when useful; strict UTF-8 decode fails `Malformed`:
  `let text = std.text.from_utf8_slice(bytes) catch { Malformed { .. } => return 0 }`.
- Pure value structs and enums usually need `@derive(Copy)` / `@derive(Copy, Eq, Show)` to satisfy lint
  `unmarked_copy`. Mutable state structs that carry strings are not marked `Copy` unless needed.

## Files and effects

- Portable `yscore` code declares `needs { std.sys.Fs }`; it calls `std.sys.write_text(path, text)`,
  `std.sys.Fs.read_text(path)`, `std.sys.Fs.remove(path)` and `std.sys.Fs.exists(path)`. These fail
  `IoError` (and `read_text` can fail `Malformed` for invalid UTF-8).
- Tests provide `std.sys.MemFs`:
  `provide { std.sys.MemFs } { ... std.sys.Fs.exists("/x")? ... }`.
- A C ABI export declares no `needs`, so wrap calls that use Fs in `provide { std.sys.SystemFs } { ... }`
  (around the `std.hot` closure when one is used). A CLI entry point such as `ysctl.main` declares
  `needs { std.sys.Fs, std.sys.Stdio, std.sys.Env }` instead; do not wrap its body in `provide`.
- `Fs.read_text` rejects invalid UTF-8. For untrusted line/key bytes use `std.text.from_utf8_lossy(bytes)`;
  for strict paths/versions/status lines use `from_utf8_slice` and return 0 on `Malformed`.
- File errors in the launcher's status file are ignored on purpose (the C++ class ignores stream errors
  too): `std.sys.write_text(...) ?? ()`, `Fs.remove(...) ?? ()`.

## Strings, bytes and numbers

- Strings are UTF-8 with methods `.len()`, `.byte(i)`, `.find(marker)`, `.contains(s)`, `.starts_with(s)`,
  `.is_empty()`, `.clone()`, `.push(s)`, `.lines()`. Interpolate with `"text ${value}"`.
- Slicing is `s[a..b]` with byte offsets. Keep endpoints on ASCII delimiters or valid UTF-8 boundaries.
- A string literal that ends with an escaped backslash (`"x\\"`) is rejected by this version's tokenizer.
  Build a trailing backslash from bytes:
  `let b = std.bytes.Bytes.new(); b.push_byte(92); let slash = std.bytes.Bytes.into_str_lossy(move b)`.
- Bytes output: `let out = std.bytes.Bytes.new(); out.push_byte(c); std.bytes.Bytes.into_str_lossy(move out)`.
  For raw text copies use `std.bytes.of_str(text)`.
- Mutable output buffers in tests: `let out = std.Vec.zeroed_u8(160)`, pass `mut out` to `mut out: [u8]`
  parameters, decode `std.text.from_utf8_lossy(out[0..n])`.
- Numeric conversions: `.to_u64()`, `.to_u32()`, `.to_f64()`; f64 cast truncates toward zero. Avoid
  unsigned underflow traps: for wrapping negation write `std.u64.MAX - value + 1`.
- Formatting: `std.text.fmt_f64_fixed_ties_even(value, 1)` matches C `%.1f` at ties (used for GB display).
  Build `%` values with `(fraction * 100.0).to_u64()` for non-negative fractions.
- `std.text.from_utf8_lossy` never fails; `std.num.parse_f64` / `parse_u64` fail or default with `??`.

## Options, matches and closures

- `Option` uses `.Some(x)` / `.None`, `Result` uses `.Ok(x)` / `.Err(x)`. `??` gives a default.
- `match` arms are exhaustive and may `return`; nested options match as
  `.Some(.Some(t)) => t, .Some(.None) => return 0, .None => ""`.
- Generic calls use angle brackets after the function: `std.hot.try_box_drop<yscore.LastRun>(handle)`.
- Closures go directly into calls; they can capture outer strings and values:
  `std.hot.try_with_box_mut(handle, |mut r: yscore.LastRun| { r.place(path) })`.
  Use a block whose last expression is the closure result.

## `std.hot` shared handles

- To keep owned state across C calls or threads, store a `std.Portable + std.Storable` value (for example
  `LastRun`, which holds `str` fields) in a shared box:
  `std.hot.try_box_new_shared(value)` returns `Result<u64, T>`; `.Ok(h) => h, .Err(_) => 0`.
- Access it with `std.hot.try_with_box_mut(handle, |mut r: T| { ... })`, which returns `Option<R>`.
  It is non-blocking: a concurrent call returns `.None` instead of waiting. Document the serialization
  contract at the boundary; the future launcher wrapper must hold a mutex like the C++ `LastRun`.
- Free with `std.hot.try_box_drop<T>(handle) -> bool`; a stale or invalid handle returns `false` without
  trapping. Never trap on invalid handles in an ABI entry point that promises a 0/1 result.

## `@repr(C)` structs and exports

```blood
@repr(C)
@derive(Copy)
pub struct BuildProgress {
    pub fraction: f64,
    pub seconds_left: u32,
    pub files_done: u32,
    pub files: u32,
    pub forecast: bool,
}
```

- Put every field used by caller-owned state in the struct; the generated header emits
  `typedef struct yscore_BuildProgress { ... } yscore_BuildProgress;` plus size/alignment static asserts.
- A `mut` parameter becomes a pointer in the header; slices become `const uint8_t *` + `size_t`, and
  `mut out: [u8]` becomes `uint8_t *out_ptr, size_t out_len`.
- `@export("ys_name")` goes on a `pub fn`; all exports must be in `ffi.symbols`.
- Output text convention: copy into the caller buffer and return the byte length, or return 0 when the
  text is empty, does not fit, or input is invalid. Do not return the required size. Check `bytes.len() >
  out.len()` before writing so a small buffer is never partly written.

## Behavior parity rules

When porting C++ launcher code, match its quirks instead of "fixing" them:

- `json_text` takes the first substring match of `"key":`, skips spaces after the colon, needs an opening
  quote, reads to the next quote, turns `\n`/`\r`/`\t` into a space, turns `\u` into one space and skips 4
  more bytes, keeps a trailing backslash, and returns an empty string when the marker or quoted value is
  absent.
- Build progress numbers parse the builder's JSON number forms (optional sign, digits, optional fraction
  and exponent) with C `strtod` prefix behavior. Non-JSON forms such as hex floats are not matched
  exactly, and invalid UTF-8 input is read lossily. `build_progress` sets the hidden forecast state and
  ignores later `progress.overall`; the bar never goes back and caps at 0.99 until a `done` line sets 1.0.
  Files done counts every `unit` whose `result` is not `failed`.
- Optimise progress lines follow `sscanf("progress: %llu/%llu")`: skip C whitespace after the literal
  `progress:`, optional sign, digits, literal `/`, then second number; trailing text is ignored. Step ends
  are `0.20, 0.30, 0.65, 0.66, 0.98, 1.0`; the bar never goes back; GB text uses one decimal and ties-even.
- `LastRun` file lines are `state\nversion\nstatus\nfree_mb\n`; `started_with_free(version, free_mb)`
  mirrors C++ `started(version, free_mb)` and plain `started(version)` passes `0`. `before()` consumes the
  file and returns a crash notice when the first line is `running` or `crashed`; `suspended` gives no crash
  notice (`crashed()` writes `crashed` and stops the run). `before_fitting(capacity)` removes the file only
  when the notice fits, so a too-small ABI buffer keeps the one-time notice for a later call.
- Profiles and settings mirrors follow the synced `profiles.cpp`/`settings.cpp`: Series S uses
  `resolution=3`, `sharpness=30`, and both profiles add `anisotropic_filtering=0`; `game_settings_with`
  mirrors the four optional rows (`fps_counter` pair, `dlss`, `frame_generation` 2/0), while ABI 2
  `ys_game_settings` writes the empty-option text. Settings default `shadow_res` is 1024, round-trip the
  game-language, overlay, upscaler and frame-generation lines, and an empty `game_language=` clears the
  saved language.
- The ABI 2 `BuildProgress` functions keep the old integer-percent words. The synced C++ `BuildProgress`
  is time-based and has a new words format; do not change the ABI output to match it without an ABI
  version bump and new exports for the time parameter.

Add only synthetic inputs. Use `MemFs` for filesystem tests in `yscore`; keep the real filesystem for the
C++ ABI parity test. Commands and the full check order are in `yeetshot-blood-build-test`.
