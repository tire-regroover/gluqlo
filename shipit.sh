#!/usr/bin/env bash
# One-command android release. From any branch, any state:
#
#   dev/android/shipit.sh                    # auto-version from l-space
#   dev/android/shipit.sh 1.2.9              # explicit version
#   dev/android/shipit.sh 1.2.9 "Title"      # explicit version + title
#
# Does everything: merge l-space → android, bump version, clean build, check,
# commit, tag, push, publish GitHub release, byte-compare.
set -euo pipefail

# Auth: try gh CLI first, then env var.
GITHUB_TOKEN="${GITHUB_TOKEN:-}"
if [ -z "$GITHUB_TOKEN" ] && command -v gh >/dev/null 2>&1; then
  GITHUB_TOKEN=$(gh auth token 2>/dev/null || true)
fi
if [ -z "$GITHUB_TOKEN" ]; then
  echo "Need GITHUB_TOKEN. Set it or install gh CLI:" >&2
  echo "  export GITHUB_TOKEN=\$(gh auth token)" >&2
  echo "  # or paste a token from github.com/settings/tokens" >&2
  exit 1
fi

R="$(cd "$(dirname "$0")" && pwd)"
cd "$R"

###############################################################################
# 1. VERSION — auto from l-space or explicit
###############################################################################
LATEST_LS_TAG=$(git describe --tags --abbrev=0 refs/heads/l-space 2>/dev/null || true)
LATEST_LS_VER="${LATEST_LS_TAG#v}"                       # strip "v"

# Previous android tag (for changelog & detecting already-shipped versions)
PREV_ANDROID_TAG=$(git tag --sort=-creatordate | grep -E 'v[0-9]+\.[0-9]+\.[0-9]+-android$' | head -1 || true)
PREV_ANDROID_VER="${PREV_ANDROID_TAG#v}"
PREV_ANDROID_VER="${PREV_ANDROID_VER%-android}"

if [ $# -ge 1 ]; then
  VERSION="$1"
else
  # Match l-space exactly (user rule 2027-01-01: the android version tracks
  # l-space, no independent patch counter). If that version already shipped
  # as android, append a letter suffix (b, c, ...) like the desktop hotfix
  # line (1.2.2b/c/d). The l-space base version never moves on its own.
  VERSION="$LATEST_LS_VER"
  if git tag -l "v${VERSION}-android" | grep -q .; then
    for SUFFIX in {b..z}; do
      if ! git tag -l "v${VERSION}${SUFFIX}-android" | grep -q .; then
        VERSION="${VERSION}${SUFFIX}"
        break
      fi
    done
  fi
fi

if [ $# -ge 2 ]; then
  TITLE="$2"
else
  TITLE="v${VERSION}-android"
fi

ANDROID_TAG="v${VERSION}-android"

echo "=== Shipit: $ANDROID_TAG \"$TITLE\""
echo "    l-space tag: $LATEST_LS_TAG"
echo "    prev android: ${PREV_ANDROID_TAG:-none}"
echo

###############################################################################
# 2. SWITCH TO ANDROID, FETCH, MERGE
###############################################################################
git checkout android
git fetch origin

# Merge l-space
if git merge origin/l-space --no-edit 2>/dev/null; then
  : # clean merge
else
  echo "[merge] resolving conflicts..."
  # Content conflicts: README + GLUQLO keep android, everything else takes l-space
  git checkout --ours README.md GLUQLO.md 2>/dev/null || true
  git checkout --theirs src/ dev/ android/ assets/*.ttf assets/*.mo assets/*.txt assets/*.png 2>/dev/null || true
  # gluqlo.c: l-space does NOT carry the android-only wiring (fullscreen force,
  # back-button trap, orientation suspend/resume, 60fps fling loop). A blind
  # overwrite here shipped v1.3.0 with those fixes stripped out (regression
  # found 2027-01-01). Take l-space's file, then verify the wiring survived;
  # if not, STOP — the blocks must be re-applied by hand before shipping.
  git show origin/l-space:src/gluqlo.c > src/gluqlo.c
  for marker in SDL_HINT_ANDROID_TRAP_BACK_BUTTON SDLK_AC_BACK \
                orientation_transition_suspend orientation_transition_resume \
                SDL_DisableScreenSaver SDL_WaitEventTimeout; do
    if ! grep -q "$marker" src/gluqlo.c; then
      echo "[merge] FATAL: src/gluqlo.c lost android wiring ($marker)." >&2
      echo "        Re-apply the __ANDROID__ blocks / orientation calls from the" >&2
      echo "        last good android tag, then re-run shipit. NOT shipping." >&2
      exit 1
    fi
  done
  git add -A

  # Purge desktop-only files the merge re-added
  for f in Makefile assets/_gluqlo assets/gluqlo.1 assets/gluqlo.bash \
           dev/tools/draw_retro.cpp dev/tools/draw_retro.sh; do
    [ -f "$f" ] && git rm -f "$f" 2>/dev/null || true
  done
  [ -d downloads ] && git rm -rf downloads/ 2>/dev/null || true
  [ -d tandem ] && git rm -rf tandem/ 2>/dev/null || true

  git commit --no-edit --no-verify 2>/dev/null || git commit --no-edit
fi

echo "[merge] done"

###############################################################################
# 3. VERSION BUMP
###############################################################################
GRADLE="$R/android/app/build.gradle"
PREV_CODE=$(grep 'versionCode' "$GRADLE" | head -1 | grep -o '[0-9]\+')
NEW_CODE=$((PREV_CODE + 1))

sed -i "s/versionCode $PREV_CODE/versionCode $NEW_CODE/" "$GRADLE"
sed -i "s/versionName '[^']*'/versionName '${VERSION}-android'/" "$GRADLE"

echo "[version] versionCode $PREV_CODE → $NEW_CODE, versionName ${VERSION}-android"

###############################################################################
# 4. CLEAN BUILD + CHECK
###############################################################################
rm -rf android/app/build
bash dev/android/build_apk.sh
bash dev/android/check_apk.sh

APK="$R/android/app/build/outputs/apk/debug/app-debug.apk"
APK_SHA=$(sha256sum "$APK" | cut -d' ' -f1)
APK_SIZE=$(stat -c %s "$APK")

echo "[build] APK: ${APK_SIZE} bytes, sha256: ${APK_SHA}"

###############################################################################
# 5. COMMIT, TAG, PUSH
###############################################################################
git add android/app/build.gradle
git commit -m "Android: v${VERSION} release - versionCode ${NEW_CODE} [skip ci]"

git tag -a "$ANDROID_TAG" -m "$ANDROID_TAG $TITLE"
git push origin android "$ANDROID_TAG"

echo "[push] $ANDROID_TAG pushed"

###############################################################################
# 6. BUILD CHANGELOG
###############################################################################
CHANGELOG="## What changed since ${PREV_ANDROID_TAG:-initial}

Merged l-space changes (auto-release).

**Release**: versionCode ${NEW_CODE}, arm64-v8a debug APK $((APK_SIZE / 1024))KB."

###############################################################################
# 7. PUBLISH GITHUB RELEASE
###############################################################################
RELEASE_NAME="$ANDROID_TAG"
if [ "$TITLE" != "$ANDROID_TAG" ]; then
  RELEASE_NAME="$ANDROID_TAG \"$TITLE\""
fi
RELEASE_PAYLOAD=$(python3 - "$ANDROID_TAG" "$RELEASE_NAME" "$CHANGELOG" <<'PY'
import json
import sys

tag, name, body = sys.argv[1:]
print(json.dumps({
    "tag_name": tag,
    "target_commitish": "android",
    "name": name,
    "body": body,
    "draft": False,
    "prerelease": False,
}))
PY
)
RELEASE_JSON=$(curl -s -X POST "https://api.github.com/repos/tire-regroover/gluqlo/releases" \
  -H "Authorization: token $GITHUB_TOKEN" \
  -H "Accept: application/vnd.github+json" \
  -d "$RELEASE_PAYLOAD")

RELEASE_ID=$(echo "$RELEASE_JSON" | python3 -c 'import sys,json; print(json.load(sys.stdin)["id"])')
UPLOAD_URL=$(echo "$RELEASE_JSON" | python3 -c 'import sys,json; print(json.load(sys.stdin)["upload_url"].split("{", 1)[0])')
RELEASE_URL=$(echo "$RELEASE_JSON" | python3 -c 'import sys,json; print(json.load(sys.stdin)["html_url"])')

echo "[release] id=$RELEASE_ID, url=$RELEASE_URL"

# Upload APK
curl -s -X POST "${UPLOAD_URL}?name=gluqlo-${VERSION}-android.apk" \
  -H "Authorization: token $GITHUB_TOKEN" \
  -H "Content-Type: application/vnd.android.package-archive" \
  --data-binary @"$APK" > /dev/null

echo "[upload] APK uploaded"

###############################################################################
# 8. BYTE-COMPARE (retry — GitHub needs a moment to propagate)
###############################################################################
DOWNLOAD_URL="https://github.com/tire-regroover/gluqlo/releases/download/$ANDROID_TAG/gluqlo-${VERSION}-android.apk"
echo "[cmp] DOWNLOAD_URL=$DOWNLOAD_URL"

# Retry with exponential backoff (capped at 10s) for GitHub asset propagation
for attempt in {1..12}; do
  wait_time=$((2 ** (attempt - 1)))
  if [ $wait_time -gt 10 ]; then wait_time=10; fi
  
  if [ $attempt -gt 1 ]; then
    sleep $wait_time
  fi
  
  # Download with explicit HTTP status check and content validation.
  # -L follows the redirect to objects.githubusercontent.com (without it curl
  # saves the 302 body and the check never sees the APK). If the public URL is
  # still propagating, fall back to the authenticated API asset endpoint,
  # which serves the bytes immediately after upload.
  HTTP_CODE=$(curl -sL -o /tmp/shipit_published.apk -w "%{http_code}" "$DOWNLOAD_URL")
  if [ "$HTTP_CODE" != "200" ] || ! head -c 4 /tmp/shipit_published.apk 2>/dev/null | grep -q PK; then
    ASSET_ID=$(curl -s -H "Authorization: token $GITHUB_TOKEN" \
      "https://api.github.com/repos/tire-regroover/gluqlo/releases/$RELEASE_ID/assets" \
      | python3 -c "import sys,json; a=[x for x in json.load(sys.stdin) if x['name']=='gluqlo-${VERSION}-android.apk']; print(a[0]['id'] if a else '')")
    if [ -n "$ASSET_ID" ]; then
      HTTP_CODE=$(curl -sL -o /tmp/shipit_published.apk -w "%{http_code}" \
        -H "Authorization: token $GITHUB_TOKEN" -H "Accept: application/octet-stream" \
        "https://api.github.com/repos/tire-regroover/gluqlo/releases/assets/$ASSET_ID")
    fi
  fi
  if [ "$HTTP_CODE" = "200" ] && [ -s "/tmp/shipit_published.apk" ]; then
    # Check if it's actually the APK (PK header) or just an HTML error page
    if head -c 4 /tmp/shipit_published.apk | grep -q PK; then
      break  # got a real APK (PK header)
    fi
    rm -f /tmp/shipit_published.apk
  fi
done

if [ ! -s "/tmp/shipit_published.apk" ]; then
  echo "[cmp] FAILED — could not download APK after 12 attempts!" >&2
  exit 1
fi

if cmp "$APK" /tmp/shipit_published.apk; then
  echo "[cmp] IDENTICAL"
else
  echo "[cmp] DIFFER — something went wrong!" >&2
  exit 1
fi

###############################################################################
# 9. WRITE BACK TO MEMORY
###############################################################################
MEM_LINE="- ${ANDROID_TAG} released $(date +%Y-%m-%d): tag on $(git rev-parse --short HEAD), versionCode ${NEW_CODE}, APK $((APK_SIZE / 1024))KB sha ${APK_SHA:0:12}…, release id ${RELEASE_ID}, cmp IDENTICAL. Title: \"$TITLE\"."

# Repo memory (committed, portable)
echo "$MEM_LINE" >> "$R/dev/memories/repo/gluqlo-build.md"
git add "$R/dev/memories/repo/gluqlo-build.md"
git commit -m "Memory: ${ANDROID_TAG} release facts [skip ci]" 2>/dev/null || true
git push origin android 2>/dev/null || true

###############################################################################
echo
echo "=== SHIPPED ==="
echo "    Tag:       $ANDROID_TAG"
echo "    Release:   $RELEASE_URL"
echo "    versionCode: $NEW_CODE"
echo "    APK:       ${APK_SIZE} bytes"
echo "    SHA-256:   $APK_SHA"
echo "    cmp:       IDENTICAL"
echo
