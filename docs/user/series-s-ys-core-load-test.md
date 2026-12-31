# Series S load-test checklist: `ys_core.dll` (BloodShot fork)

First console check that the signed test app starts on a Series S with the static-CRT `ys_core.dll` in the package, and that the Blood shadow check logs zero differences. This is a load test, not a game or performance test.

## What you need

- [ ] An Xbox Series S in Developer Mode, and a PC or phone on the same network.
- [ ] A USB drive formatted as NTFS with your own game files at `Longshot\game\romfs` and `Longshot\game\exefs` (with `main`). No built game is needed. With a ROMFS folder selected, the launcher writes `Longshot\launcher.log` on the USB drive; without one the log stays in the app's local storage.
- [ ] A **signed** test package `Longshot.msix` from the current `bloodshot` commit: run the **Signed Test Package** workflow by hand with the version (or build locally with `build.ps1` (no `-Unsigned`), `-RendererD3D12` and `-NoTools`). The unsigned BloodShot CI artifact cannot be installed through Device Portal.
- [ ] A package version higher than any YeetShot or test package already installed (for example `4.3.1.0`, above the `4.3.0.0` release). On a console with no YeetShot, `1.0.0.x` is fine.
- [ ] `LongshotXbox.cer` kept on the PC (the console does not need it).
- [ ] The commit, build command, package SHA-256 and certificate thumbprint written down.

## Safety steps

- [ ] Back up saves first: plug in the USB drive with your game files, start the **existing** YeetShot once, check that the ROMFS row shows the USB folder, then check that `Longshot\save-backups` exists on the drive.
- [ ] Do not uninstall YeetShot first. Install over it. Uninstall deletes settings, saves and any game stored internally.
- [ ] Use a version higher than the installed app. Windows cannot downgrade; recovery may need an uninstall.
- [ ] Do not share game files, keys or crash dumps. Check logs for private folder names before posting.
- [ ] Keep YeetShot on the screen; leaving the app pauses it.
- [ ] Stop after the shadow lines are logged. Do not press Build or start the game in this test.

## Install

- [ ] In Dev Home, turn on Remote Access. Open the Device Portal address `https://<console ip>:11443` and ignore the browser certificate warning.
- [ ] Choose **Add**, pick `Longshot.msix`, and install it.
- [ ] In Dev Home select YeetShot, press **View**, choose **View details**, and set **App type** to **Game** (about 5 GB of memory; **App** gives about 1 GB).

## Run the check

- [ ] Start YeetShot and wait for the launcher screen. Check the header: app version, **Series S**, about 5,120 MB for the app, D3D12, mode.
- [ ] Press **Play** only when no built game is in the chosen Build storage. The self-test runs first, then the launcher stops because there is no built game. If a built game is there, use a USB drive without one.
- [ ] Collect `Longshot\launcher.log` (USB drive, or app local storage if no ROMFS was selected), `launcher_previous.log` if present, and any `crash_reports\crash_*.txt`.
- [ ] Do not collect `longshot_log.txt` unless a game started.

## Expected `Blood shadow` log lines

The launcher writes these lines to `launcher.log`, not on screen:

- [ ] `Blood shadow: self-test 136 checks, 0 differences (ABI 2).`
- [ ] `Blood shadow: active profile <profile key>, 5 checks, 0 differences.` This line is not expected when no built game exists; it appears only if the game-start or Precompile path runs.
- [ ] None of these failure lines: `Blood shadow: difference in ...`, `Blood shadow: difference in trap code after ...`, `Blood shadow: difference in ys_abi_version: ...; self-test skipped.`

## Pass or stop

Pass when:

- [ ] The package installs and the app opens to the launcher screen. This shows `ys_core.dll` loaded with its imports.
- [ ] The header shows Series S, about 5,120 MB for the app, and D3D12.
- [ ] The log has the self-test line with 0 differences; the active-profile line (if it runs) also has 0 differences; no difference, trap or version line appears.
- [ ] The app stays open and makes no crash report.

Stop and collect the log when:

- [ ] The package does not install (certificate, publisher or version error).
- [ ] The app does not open or closes at once. Note any error code.
- [ ] The launcher opens but no `Blood shadow:` line appears after Play.
- [ ] Any difference line, trap line, or `self-test skipped` line appears.
- [ ] The app crashes, freezes, restarts the console, or shows about 1 GB.
- [ ] A game or long build starts by accident.

## What to report

- [ ] The commit, build command, package version and SHA-256, certificate thumbprint, and the PC check results.
- [ ] The launcher header and every `Blood shadow:` line from `launcher.log`.
- [ ] The console model and the memory shown for the app.

A pass shows only that the static-CRT core loads and its PC shadow checks pass on the console. Game-play parity still needs the next Series S test.
