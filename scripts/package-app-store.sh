#!/bin/sh
set -eu
umask 077
[ "$#" -eq 2 ] || { printf 'Usage: %s MARKETING_VERSION BUILD_NUMBER\n' "$0" >&2; exit 2; }
version=$1
build_number=$2
printf '%s\n' "$version" | /usr/bin/grep -Eq '^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$' || { printf 'Invalid marketing version.\n' >&2; exit 2; }
printf '%s\n' "$build_number" | /usr/bin/awk 'NR > 1 || !/^[1-9][0-9]*(\.[0-9]+){0,2}$/ { exit 1 }' || { printf 'Build number must contain one to three integer components.\n' >&2; exit 2; }
: "${APP_STORE_BUNDLE_ID:?}"
: "${APP_STORE_TEAM_ID:?}"
: "${MACOS_APP_STORE_APPLICATION_IDENTITY:?}"
: "${MACOS_SIGNING_KEYCHAIN:?Missing Store signing keychain}"
: "${MACOS_APP_STORE_PROFILE_PATH:?}"
revision=$(git rev-parse HEAD)
inputs="$RUNNER_TEMP/store-inputs"
arm64="$inputs/native-package-store-macos-latest-$revision/native-store-package/podlord-native.zip"
x64="$inputs/native-package-store-macos-15-intel-$revision/native-store-package/podlord-native.zip"
test -s "$arm64" && test -s "$x64" || { echo 'Missing qualified Store archives' >&2; exit 1; }
[ "$APP_STORE_BUNDLE_ID" = berlin.yuna.podlord ] || { printf 'Unexpected Store bundle identity.\n' >&2; exit 2; }
printf '%s\n' "$APP_STORE_TEAM_ID" | /usr/bin/grep -Eq '^[A-Z0-9]{10}$' || { printf 'Invalid Apple team identifier.\n' >&2; exit 2; }
[ -f "$MACOS_APP_STORE_PROFILE_PATH" ] && [ -r "$MACOS_APP_STORE_PROFILE_PATH" ] && [ ! -L "$MACOS_APP_STORE_PROFILE_PATH" ] || { printf 'A readable regular provisioning profile is required.\n' >&2; exit 2; }
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
DIST="$ROOT/dist/app-store"
[ ! -e "$DIST" ] && [ ! -L "$DIST" ] || { printf 'Store output already exists; refusing to replace it.\n' >&2; exit 2; }
mkdir -p "$DIST"
APP="$DIST/Podlord.app"
/bin/sh "$ROOT/scripts/merge-native-macos-apps.sh" "$arm64" "$x64" "$APP"
[ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$APP/Contents/Info.plist")" = "$version" ] || { printf 'Candidate version differs from the requested source version.\n' >&2; exit 1; }
cp "$MACOS_APP_STORE_PROFILE_PATH" "$APP/Contents/embedded.provisionprofile"
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $build_number" "$APP/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Add :LSApplicationCategoryType string public.app-category.developer-tools' "$APP/Contents/Info.plist"
ENTITLEMENTS="$DIST/Podlord.entitlements"
cp "$ROOT/native/macos/AppStore.entitlements" "$ENTITLEMENTS"
/usr/libexec/PlistBuddy -c "Add :com.apple.application-identifier string $APP_STORE_TEAM_ID.$APP_STORE_BUNDLE_ID" "$ENTITLEMENTS"
/usr/libexec/PlistBuddy -c "Add :com.apple.developer.team-identifier string $APP_STORE_TEAM_ID" "$ENTITLEMENTS"
find "$APP" -type f > "$DIST/runtime-files.txt"
while IFS= read -r binary; do
    if [ "$binary" != "$APP/Contents/MacOS/podlord-native" ] && /usr/bin/lipo -archs "$binary" >/dev/null 2>&1; then
        /usr/bin/codesign --force --keychain "$MACOS_SIGNING_KEYCHAIN" --options runtime --timestamp --sign "$MACOS_APP_STORE_APPLICATION_IDENTITY" "$binary"
    fi
done < "$DIST/runtime-files.txt"
rm "$DIST/runtime-files.txt"
find "$APP/Contents/Frameworks" -type d -name '*.framework' -prune -print > "$DIST/frameworks.txt"
while IFS= read -r framework; do
    /usr/bin/codesign --force --keychain "$MACOS_SIGNING_KEYCHAIN" --options runtime --timestamp --sign "$MACOS_APP_STORE_APPLICATION_IDENTITY" "$framework"
done < "$DIST/frameworks.txt"
rm "$DIST/frameworks.txt"
/usr/bin/codesign --force --keychain "$MACOS_SIGNING_KEYCHAIN" --entitlements "$ENTITLEMENTS" --options runtime --timestamp --sign "$MACOS_APP_STORE_APPLICATION_IDENTITY" "$APP"
/usr/bin/codesign --verify --deep --strict --verbose=2 "$APP"
for forbidden_domain in github.com/sponsors buymeacoffee.com ko-fi.com liberapay.com; do
    if find "$APP/Contents" -type f ! -path '*/_CodeSignature/*' ! -name embedded.provisionprofile -exec strings {} + | grep -Fq "$forbidden_domain"; then
        printf 'Store app must not contain %s.\n' "$forbidden_domain" >&2
        exit 1
    fi
done
chmod -R a+rX "$APP"
unreadable=$(find "$APP" -type f ! -perm -004 -print -quit)
[ -z "$unreadable" ] || { echo 'Store bundle contains a non-world-readable file' >&2; exit 1; }
find "$APP" -type f -exec /usr/bin/stat -f '%z' '{}' + > "$DIST/installed-bytes.txt"
INSTALLED=$(awk '
    $0 !~ /^[0-9]+$/ || $0 + 0 > 9007199254740991 - total { invalid = 1; exit }
    { total += $0 }
    END { if (invalid || NR == 0 || total <= 0) exit 1; printf "%.0f\n", total }
' "$DIST/installed-bytes.txt") || { printf 'Invalid Universal2 Store installed measurement.\n' >&2; exit 1; }
case "$INSTALLED" in ''|*[!0-9]*) printf 'Invalid Universal2 Store installed measurement.\n' >&2; exit 1 ;; esac
[ "$INSTALLED" -gt 0 ] || { printf 'Invalid Universal2 Store installed measurement.\n' >&2; exit 1; }
printf 'Universal2 Store installed bytes: %s\nAdvisory installed target: 200000000\n' "$INSTALLED" > "$DIST/size-evidence.txt"
if [ "$INSTALLED" -gt 200000000 ]; then
    printf 'WARNING: package-size advisory: platform=macos architecture=universal2 metric=installed measured_bytes=%s target_bytes=200000000\n' "$INSTALLED" | tee -a "$DIST/size-evidence.txt" >&2
fi
printf 'implementation=cpp\nversion=%s\nbuild=%s\narchitectures=arm64 x86_64\n' "$version" "$build_number" > "$DIST/native-build.txt"
