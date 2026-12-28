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

runtime=$(xcrun simctl list runtimes available -j | jq -er '[.runtimes[] | select(.identifier | startswith("com.apple.CoreSimulator.SimRuntime.iOS-"))] | max_by(.version | split(".") | map(tonumber)) | .identifier')
# Apple requires the large display. A Pro without Max only fills the optional medium slot.
iphone=$(xcrun simctl list devicetypes -j | jq -er '[.devicetypes[] | select(.name | test("^iPhone (17|16) Pro Max$"))] | last | .identifier')
ipad=$(xcrun simctl list devicetypes -j | jq -er '[.devicetypes[] | select(.name | test("^iPad Pro 13-inch"))] | last | .identifier')
capture() (
    set -eu
    family=$1
    device=$(xcrun simctl create "PodLord $family" "$2" "$runtime")
    trap 'xcrun simctl shutdown "$device" >/dev/null 2>&1 || true
          xcrun simctl delete "$device"' EXIT
    xcrun simctl boot "$device" --arch="$(uname -m)"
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
