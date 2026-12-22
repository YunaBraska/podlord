#!/bin/sh
set -eu
umask 077
: "${MACOS_SIGNING_KEYCHAIN:?}" "${IOS_APP_STORE_PROFILE_PATH:?}" "${APP_STORE_TEAM_ID:?}"
[ "${APP_STORE_BUNDLE_ID:?}" = berlin.yuna.podlord ]
keychain=$MACOS_SIGNING_KEYCHAIN
signing_dir=${keychain%/*}
revision=$(git rev-parse HEAD)
archive="$RUNNER_TEMP/store-inputs/native-package-store-ios-arm64-$revision/Podlord.zip"
test -s "$archive" || { echo 'Missing qualified iPhone and iPad bundle' >&2; exit 1; }
stage=$(mktemp -d "$RUNNER_TEMP/podlord-ios-package.XXXXXX")
trap 'rm -rf "$stage"' EXIT HUP INT TERM
mkdir "$stage/Payload"
ditto -x -k "$archive" "$stage/Payload"
app="$stage/Payload/Podlord.app"
test -d "$app" && test ! -L "$app"
test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$app/Info.plist")" = "$APP_STORE_BUNDLE_ID"
test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$app/Info.plist")" = "$1"
test "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' "$app/Info.plist")" = "$2"
security cms -D -i "$IOS_APP_STORE_PROFILE_PATH" > "$signing_dir/profile.plist"
SIGNING_IDENTITY=$(security find-identity -v -p codesigning "$keychain" |
  python3 scripts/ios-signing-entitlements.py "$signing_dir/profile.plist" "$signing_dir/entitlements.plist")
test -n "$SIGNING_IDENTITY"
cp "$IOS_APP_STORE_PROFILE_PATH" "$app/embedded.mobileprovision"
find "$app/Frameworks" -type d -name '*.framework' -print > "$RUNNER_TEMP/podlord-ios-frameworks.txt"
test -s "$RUNNER_TEMP/podlord-ios-frameworks.txt"
while IFS= read -r framework; do
  codesign --force --keychain "$keychain" --sign "$SIGNING_IDENTITY" "$framework"
  codesign --verify --strict "$framework"
  codesign -dvv "$framework" 2>&1 | grep -F 'Authority=Apple Distribution:'
  codesign -dvv "$framework" 2>&1 | grep -Fx "TeamIdentifier=$APP_STORE_TEAM_ID"
done < "$RUNNER_TEMP/podlord-ios-frameworks.txt"
codesign --force --keychain "$keychain" --sign "$SIGNING_IDENTITY" \
  --entitlements "$signing_dir/entitlements.plist" "$app"
codesign --verify --deep --strict "$app"
codesign -d --entitlements :- "$app" 2>/dev/null | /usr/bin/plutil -extract application-identifier raw -o - - | grep -Fx "$APP_STORE_TEAM_ID.berlin.yuna.podlord"
test -f "$app/embedded.mobileprovision"
mkdir -p dist/app-store
package="$PWD/dist/app-store/Podlord.ipa"
(cd "$stage" && ditto -c -k --sequesterRsrc --keepParent Payload "$package")
unzip -Z1 "$package" | grep -Fx 'Payload/Podlord.app/Info.plist'
