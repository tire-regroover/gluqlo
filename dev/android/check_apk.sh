#!/usr/bin/env bash
# Verify a release APK before it is published. Read-only: it never touches the build.
#
#   dev/android/check_apk.sh                  # the default debug APK
#   dev/android/check_apk.sh path/to.apk
#
# Every check below has caught a real problem on this branch, so none are ceremonial.
# Exits non-zero on failure, so it chains into a release: build_apk.sh && check_apk.sh.
set -uo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
apk="${1:-$repo/android/app/build/outputs/apk/debug/app-debug.apk}"
fail=0
note() { printf '%s\n' "$*"; }
bad()  { note "FAIL $*"; fail=1; }
good() { note " ok   $*"; }

[ -f "$apk" ] || { note "no APK at $apk — run dev/android/build_apk.sh first"; exit 1; }

SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-/usr/local/android-sdk}}"
TOOLCHAIN="$SDK_ROOT"/ndk/*/toolchains/llvm/prebuilt/linux-x86_64/bin
AAPT2=$(ls "$SDK_ROOT"/build-tools/*/aapt2 2>/dev/null | tail -1)
READELF=$(ls $TOOLCHAIN/llvm-readelf 2>/dev/null | tail -1)
NM=$(ls $TOOLCHAIN/llvm-nm 2>/dev/null | tail -1)

note "=== $apk"
note "size:   $(stat -c %s "$apk") bytes"
note "sha256: $(sha256sum "$apk" | cut -d' ' -f1)"

# 1. Zip structure. Gradle's incremental packaging has emitted an APK in which a copy of
#    libmain.so's compressed payload sat outside every local header: 20 valid entries,
#    `unzip -t` clean, installs and runs fine, but 3.5 MB of dead weight on every
#    download. Size is the only symptom, so walk the local headers and sum the gaps.
if python3 - "$apk" <<'PY'
import struct, sys
data = open(sys.argv[1], 'rb').read()
ents, i = [], 0
while (j := data.find(b'PK\x03\x04', i)) >= 0:
    csize = struct.unpack('<I', data[j+18:j+22])[0]
    fnlen, exlen = struct.unpack('<HH', data[j+26:j+30])
    name = data[j+30:j+30+fnlen]
    if fnlen <= 255 and all(c < 128 and (chr(c).isalnum() or chr(c) in '/-._') for c in name):
        ents.append((j, 30 + fnlen + exlen + csize, name.decode()))
    i = j + 1
ents.sort()
prev, free = 0, []
for off, ln, _ in ents:
    if off > prev:
        free.append((prev, off, off - prev))
    prev = max(prev, off + ln)
print(f"       entries: {len(ents)}   covered through byte {prev} of {len(data)}")
for _, _, n in ents:
    print(f"       {n}")
if free:
    print(f"       ORPHAN SPANS: {free}")
    sys.exit(1)
print("       uncovered spans: none")
PY
then good "zip has no orphan bytes"; else bad "orphan bytes in the zip — delete app/build and rebuild clean"; fi

# 2. Version fields. versionCode must rise or `adb install -r` refuses to upgrade over a
#    build with the same code; versionName should agree with the tag.
if [ -n "$AAPT2" ]; then
    note "       $("$AAPT2" dump badging "$apk" 2>/dev/null | grep -oE "package: name='[^']*' versionCode='[0-9]+' versionName='[^']*'")"
else
    bad "aapt2 not found under $SDK_ROOT/build-tools; version fields unchecked"
fi

# 3. Static-link invariants. SDL3, SDL3_ttf, freetype and harfbuzz are linked into
#    libmain.so; a shared libSDL3.so would fail to load on a device. Undefined gallery
#    symbols mean a new src/ file from l-space never made it into GLUQLO_SOURCES —
#    l-space has no CMakeLists.txt, so a merge cannot update that list for us.
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
if unzip -qo "$apk" 'lib/arm64-v8a/*' -d "$T" 2>/dev/null && [ -f "$T/lib/arm64-v8a/libmain.so" ]; then
    so="$T/lib/arm64-v8a/libmain.so"
    if [ -n "$READELF" ]; then
        needed=$("$READELF" -d "$so" | grep -oE 'lib[A-Za-z0-9_.+-]+\.so' | sort -u | tr '\n' ' ')
        note "       DT_NEEDED: $needed"
        case " $needed " in *" libSDL3.so "*) bad "libSDL3.so is a runtime dependency; SDL3 must be static" ;; *) good "no libSDL3.so" ;; esac
    else
        bad "llvm-readelf not found; DT_NEEDED unchecked"
    fi
    if [ -n "$NM" ]; then
        # src/ is compiled as C++, so names are mangled (_Z20render_retro_galleryP…).
        # Match anywhere in the symbol, never anchored: an anchored pattern matches
        # nothing and the check passes vacuously. That mistake was made here once.
        GPAT='render_[a-z_]*gallery|_kind_duration_ms|retro_event_|_accept'
        undef=$("$NM" -D "$so" | awk '$1=="U"{print $2}')
        defined=$("$NM" -D --defined-only "$so" | awk '$2=="T"{print $3}')
        u=$(printf '%s\n' "$undef" | grep -cE '^(SDL_|TTF_)')
        [ "$u" -eq 0 ] && good "0 undefined SDL_/TTF_ symbols (SDL3 and SDL3_ttf are static)" \
                       || bad "$u undefined SDL_/TTF_ symbols — something is not linked in"
        # A new src/ file from l-space that never made it into GLUQLO_SOURCES surfaces
        # here as an undefined gallery symbol.
        g=$(printf '%s\n' "$undef" | grep -cE "$GPAT")
        gd=$(printf '%s\n' "$defined" | grep -cE "$GPAT")
        if [ "$gd" -eq 0 ]; then
            bad "GPAT matched 0 DEFINED gallery symbols — this check is vacuous; fix the pattern before trusting it"
        elif [ "$g" -eq 0 ]; then
            good "0 undefined gallery symbols ($gd defined — every gallery is linked in)"
        else
            bad "$g undefined gallery symbols — a src/ file is missing from GLUQLO_SOURCES in CMakeLists.txt:
            $(printf '%s\n' "$undef" | grep -E "$GPAT" | tr '\n' ' ')"
        fi
        s=$(printf '%s\n' "$defined" | grep -c '^SDL_main$')
        [ "$s" -eq 1 ] && good "SDL_main exported (SDLActivity calls it)" || bad "SDL_main export count $s, expected 1"
        note "       JNI exports: $(printf '%s\n' "$defined" | grep -c '^Java_')"
    else
        bad "llvm-nm not found; linkage unchecked"
    fi
else
    bad "no lib/arm64-v8a/libmain.so inside the APK"
fi

# 4. Assets: the fonts must be in the APK; the desktop preview captures must not be.
assets=$(unzip -l "$apk" | awk '/assets\//{print $4}' | sort | tr '\n' ' ')
note "       assets: $assets"
for f in gluqlo.ttf Audiowide-Regular.ttf ChakraPetch-Bold.ttf; do
    case " $assets " in *" assets/$f "*) ;; *) bad "missing asset $f — the clock would have no font" ;; esac
done
case " $assets " in *preview_*) bad "a desktop preview capture leaked into the APK" ;; *) good "no desktop captures in the APK" ;; esac

# 5. Android wiring in src/gluqlo.c. l-space does not carry these blocks, and a
#    merge that took l-space's gluqlo.c wholesale shipped v1.3.0 with fullscreen,
#    back-button and the menu-lag fix silently stripped out (2027-01-01). Each
#    marker below is a fix that must survive every merge. Positive-control first:
#    the file must exist and be non-trivial, so a missing file cannot pass.
src="$repo/src/gluqlo.c"
if [ ! -s "$src" ]; then
    bad "src/gluqlo.c missing or empty — wiring check cannot run"
else
    for marker in SDL_HINT_ANDROID_TRAP_BACK_BUTTON SDLK_AC_BACK \
                  SDL_HINT_ORIENTATIONS SDL_DisableScreenSaver \
                  orientation_transition_suspend orientation_transition_resume \
                  orientation_transition_arm orientation_transition_begin \
                  SDL_WaitEventTimeout; do
        if grep -q "$marker" "$src"; then
            good "gluqlo.c keeps $marker"
        else
            bad "gluqlo.c lost $marker — android wiring stripped by a merge; restore before shipping"
        fi
    done
fi

note ""
if [ "$fail" -eq 0 ]; then
    note "PASS. Before uploading, compare the size against the previous release's asset:
         roughly double the norm is the orphan-bytes bug, not a real size increase."
else
    note "FAIL. Do not publish this APK."
fi
exit "$fail"
