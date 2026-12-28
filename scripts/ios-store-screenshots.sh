#!/bin/sh
# The real UI driver uses its own loopback Kubernetes fixture and a new app container.
set -eu
test "${RUNNER_ENVIRONMENT:-}" = github-hosted
root=${RUNNER_TEMP:?}
sdk=$root/native-ios-toolchain
build=$root/ios-simulator-build
out=$root/podlord-store-screenshots
grep -q '^Target: iphonesimulator ' "$sdk/build-inputs.txt"

set -- -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
    -DQT_HOST_PATH="$root/native-toolchain/qt-sdk" -DOPENSSL_ROOT_DIR="$sdk/ssl" \
    -DFFMPEG_DIR="$sdk/media" -Dyaml-cpp_DIR="$sdk/yaml/lib/cmake/yaml-cpp" \
    -DBUILD_TESTING=OFF -DPODLORD_BUILD_MOBILE_UI_TEST=ON -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO
"$sdk/qt/bin/qt-cmake" -S native -B "$build" -G Xcode "$@"
cmake --build "$build" --config Release --target workspace_ui_test --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"

# Global device types can be incompatible with the installed runtime.
# The large Pro Max and 13-inch iPad fill the two mandatory listing slots.
targets=$(xcrun simctl list runtimes available -j | jq -er '
    def device(pattern): [.supportedDeviceTypes[]? | select(.name | test(pattern)) | .identifier] | last;
    [.runtimes[] | select(.isAvailable and (.identifier | startswith("com.apple.CoreSimulator.SimRuntime.iOS-")))
     | {runtime:.identifier, version:(.version | split(".") | map(tonumber)),
        iphone:device("^iPhone (17|16) Pro Max$"), ipad:device("^iPad Pro 13-inch")}
     | select(.iphone and .ipad)]
    | max_by(.version) // error("No available iOS runtime supports both required displays")')
runtime=$(printf '%s\n' "$targets" | jq -er '.runtime')
iphone=$(printf '%s\n' "$targets" | jq -er '.iphone')
ipad=$(printf '%s\n' "$targets" | jq -er '.ipad')
capture() (
    set -eu
    family=$1
    printf 'Creating %s using %s on %s\n' "$family" "$2" "$runtime"
    device=$(xcrun simctl create "PodLord $family" "$2" "$runtime")
    trap 'xcrun simctl shutdown "$device" >/dev/null 2>&1 || true
          xcrun simctl delete "$device"' EXIT
    xcrun simctl bootstatus "$device" -b
    xcrun simctl install "$device" "$build/Release-iphonesimulator/workspace_ui_test.app"
    data=$(xcrun simctl get_app_container "$device" berlin.yuna.podlord.tests data)
    SIMCTL_CHILD_QT_QUICK_CONTROLS_STYLE=Basic SIMCTL_CHILD_PODLORD_SHELL_EVIDENCE="$data/Documents" \
        xcrun simctl launch --console "$device" berlin.yuna.podlord.tests store_screenshot
    mkdir -p "$out/$family"
    cp "$data/Documents/store_screenshot-Basic.png" "$out/$family/resources.png"
    sips -g pixelWidth -g pixelHeight "$out/$family/resources.png"
)
capture iphone "$iphone"
capture ipad "$ipad"
