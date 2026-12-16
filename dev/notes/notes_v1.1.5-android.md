## gluqlo v1.1.5-android (prerelease)

Build: Android arm64-v8a APK only. This is the first Android release and the first release
tagged on the `android` branch rather than `l-space`. No desktop binary changed: the source
is `v1.1.5` plus the Android port, so the desktop packages in v1.1.5 remain current.

### What is in it

- **Phase 1 of the Android port.** A fullscreen app that runs the whole scene — backdrop,
  sky and hill events, Game of Life, fractals, demoscene, ships — through SDL3 and SDL3_ttf
  built from source inside the Gradle native build. Everything links statically into
  `libmain.so`; there is no `libSDL3.so` to load.
- **Fonts ship in the APK.** `gluqlo.ttf`, `Audiowide-Regular.ttf` and `ChakraPetch-Bold.ttf`
  are copied into the asset tree at build time by the `syncGluqloAssets` task and opened
  straight out of the APK by `SDL_IOFromFile`. No extraction step, no install-time assets.
- **Dates are numeric.** The non-Latin date fallback (Pango/Cairo/Fontconfig/GLib) is
  compiled out — the NDK ships none of them, and bionic `setlocale(LC_TIME, "")` always
  returns `"C"`. Localized dates fall back to `YYYY · MM · DD`. Localized dates are phase 2.
- **Screen held awake.** `SDL_DisableScreenSaver()` is called explicitly; SDL does not do it
  just because a window is fullscreen.

### Device results

Installed and run on two devices on 2026-12-16: a phone, which goes **portrait**, and a
tablet, which goes **landscape**. Orientation is not locked — it follows the physical
display, because the manifest declares no `android:screenOrientation` and SDL takes the
hint from the window size we pass from `SDL_GetDisplayBounds()`. That is confirmed working,
and for a wall clock it is probably the wrong default; locking landscape is a one-line change
pending a decision.

Not yet measured: whether the screen really stays awake, heat after ten minutes, battery
drain, and how the numeric date reads on a device set to a non-Latin locale.

### Caveats

- **Debug-signed.** Signed with the universal Android debug key. It installs with
  `adb install -r` and is sideload-only; there is no release keystore, so this APK cannot go
  to an app store and cannot be upgraded by one that does.
- **arm64-v8a only.** No `armeabi-v7a`, no `x86_64`. Pass `GLUQLO_ABIS` to
  `dev/android/build_apk.sh` for other ABIs.
- **minSdk 21, targetSdk 35.** Touchscreen declared not-required, GLES 2 required.
- **Not built by CI.** `.github/workflows/release.yml` has no Android job. This APK was built
  in the Android codespace by `dev/android/build_apk.sh` and uploaded to the release by hand.
  The workflow was deliberately not started for this tag — running it would have rebuilt and
  re-shipped the desktop packages from `l-space`.
- **versionName mismatch.** The APK reports `0.0.1-android-preview` (versionCode 1) while the
  tag is `v1.1.5-android`. The tag names the gluqlo source it was built from; the versionName
  names the Android port stage. Worth reconciling before the next Android release.

### Artifact

`app-debug.apk`, 3.6 MB, arm64-v8a, `lib/arm64-v8a/libmain.so` at 10.7 MB.
SHA-256 `a7ab10081c08ddcfe155826fe93fcde97778b2f7420cdf67651aed300f381c49`.

Built from the `android` branch head, which is `v1.1.5` plus the port commits and the
documentation that records the device runs. Full build and handoff notes:
`dev/android/README.md`.
