#!/bin/sh
set -eu
umask 077
if [ "$#" -eq 2 ] && [ "$1" = --cache-key ]; then
    case "$2" in macosx) platform=macos ;; iphoneos) platform=ios ;; *) printf 'Expected macosx or iphoneos.\n' >&2; exit 2 ;; esac
    xcode=$(xcodebuild -version)
    sdk_path=$(xcrun --sdk "$2" --show-sdk-path)
    sdk_version=$(xcrun --sdk "$2" --show-sdk-version)
    compiler=$(xcrun --sdk "$2" clang --version)
    cmake_version=$(cmake --version)
    abi=$(printf '%s\n' "$xcode" "$sdk_path" "$sdk_version" "$compiler" "$cmake_version" | shasum -a 256)
    printf 'xcode=%s\n%s-sdk=%s (%s)\ncompiler=%s\ncmake=%s\nabi=%s\n' \
        "$xcode" "${2%x}" "$sdk_version" "$sdk_path" "$compiler" "$cmake_version" "${abi%% *}" > "$RUNNER_TEMP/native-$platform-cache-inputs.log"
    printf 'abi=%s\n' "${abi%% *}"
    exit 0
fi
MODE=install
if [ "$#" -eq 2 ]; then
    case "$1" in --check|--restore) MODE=${1#--}; shift ;; esac
fi
if [ "$#" -ne 1 ]; then
    printf 'Usage: %s [--check|--restore] /absolute/toolchain-directory | --cache-key macosx|iphoneos\n' "$0" >&2
    exit 2
fi
case "$1" in /*) TARGET=$1 ;; *) printf 'Toolchain directory must be absolute.\n' >&2; exit 2 ;; esac
YAML_VERSION=0.9.0
YAML_SHA=25cb043240f828a8c51beb830569634bc7ac603978e0f69d6b63558dadefd49a
SSL_VERSION=3.5.10
SSL_SHA=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
SCRIPT_DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
QT_VERSION=$(cat "$SCRIPT_DIR/qt-version")
PATCH_SHA=$(shasum -a 256 "$SCRIPT_DIR/patches/qtdeclarative-$QT_VERSION-shutdown.diff" | awk '{print $1}')
# OpenSSL embeds absolute library paths. Only rebuild a relocated installation.
build_openssl() (
    printf '%s  %s\n' "$SSL_SHA" "$TARGET/openssl-source.tar.gz" | shasum -a 256 -c -
    mkdir "$TARGET/openssl-source" "$TARGET/openssl-build"
    tar -xzf "$TARGET/openssl-source.tar.gz" --strip-components=1 -C "$TARGET/openssl-source"
    cd "$TARGET/openssl-build"
    CFLAGS=-mmacosx-version-min=13.0 perl "$TARGET/openssl-source/Configure" "darwin64-$(uname -m)-cc" \
        shared no-tests --prefix="$TARGET/openssl" --openssldir="$TARGET/openssl/ssl"
    make -j "${PODLORD_BUILD_JOBS:-4}"
    if [ -d "$TARGET/openssl" ]; then mv "$TARGET/openssl" previous-install; fi
    make install_sw
)
if [ "$MODE" = restore ]; then
    test "$(uname -s)" = Darwin
    if [ -x "$TARGET/openssl/bin/openssl" ] && grep -Fxq "OpenSSL prefix: $TARGET/openssl" "$TARGET/build-inputs.txt"; then
        exit 0
    fi
    build_openssl
    exit 0
fi
if [ "$MODE" = check ]; then
    [ "$(uname -s)" = Darwin ] && [ -d "$TARGET" ]
    test -L "$TARGET/qt-sdk"
    test -x "$TARGET/qt-sdk/bin/qmake"
    test -x "$TARGET/qt-sdk/bin/qsb"
    test "$("$TARGET/qt-sdk/bin/qmake" -query QT_VERSION)" = "$QT_VERSION"
    test -f "$TARGET/qt-sdk/plugins/platforms/libqcocoa.dylib"
    test -f "$TARGET/qt-sdk/plugins/tls/libqopensslbackend.dylib"
    test -f "$TARGET/qt-sdk/lib/cmake/Qt6/Qt6Config.cmake"
    for module in Multimedia WebSockets ShaderTools; do
        test -f "$TARGET/qt-sdk/lib/cmake/Qt6$module/Qt6${module}Config.cmake"
    done
    test -f "$TARGET/qt-sdk/qml/QtQuick/Controls/qmldir"
    test -f "$TARGET/yaml-cpp/lib/cmake/yaml-cpp/yaml-cpp-config.cmake"
    test -n "$(find "$TARGET/yaml-cpp/lib" -name 'libyaml-cpp*.dylib' -type f -print -quit)"
    test -x "$TARGET/openssl/bin/openssl"
    case "$("$TARGET/openssl/bin/openssl" version)" in
        "OpenSSL $SSL_VERSION "*) ;;
        *) printf 'Cached OpenSSL version differs from pinned inputs.\n' >&2; exit 1 ;;
    esac
    grep -F "Qt: $QT_VERSION " "$TARGET/build-inputs.txt"
    grep -Fx "yaml-cpp: $YAML_VERSION" "$TARGET/build-inputs.txt"
    grep -Fx "OpenSSL: $SSL_VERSION LTS" "$TARGET/build-inputs.txt"
    grep -Fx "Build architecture: $(uname -m)" "$TARGET/build-inputs.txt"
    grep -Fx 'Candidate deployment floor: macOS 13.0' "$TARGET/build-inputs.txt"
    test -f "$TARGET/qt-sdk/podlord-qtquick-patch.txt"
    grep -Fx "Qt Quick patch SHA256: $PATCH_SHA" "$TARGET/qt-sdk/podlord-qtquick-patch.txt"
    printf 'Pinned public macOS toolchain validated.\n'
    exit 0
fi
if [ "$(uname -s)" != Darwin ] || [ -e "$TARGET" ] || [ -L "$TARGET" ]; then
    printf 'Requires macOS and a new toolchain directory.\n' >&2
    exit 2
fi
for tool in python3 cmake ninja curl shasum tar perl make git; do
    command -v "$tool" >/dev/null 2>&1 || { printf 'Required tool is missing: %s\n' "$tool" >&2; exit 2; }
done
mkdir -p "$(dirname -- "$TARGET")"
mkdir "$TARGET"
complete=false
cleanup() {
    if [ "$complete" != true ]; then
        find "$TARGET" -type f -exec rm {} +
        find "$TARGET" -type l -exec rm {} +
        find "$TARGET" -depth -type d -exec rmdir {} +
    fi
}
trap cleanup 0
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
python3 -m venv "$TARGET/installer"
"$TARGET/installer/bin/pip" install --disable-pip-version-check aqtinstall==3.3.0
"$TARGET/installer/bin/aqt" install-qt mac desktop "$QT_VERSION" clang_64 -m qtmultimedia qtwebsockets qtshadertools -O "$TARGET/qt"
ln -s "qt/$QT_VERSION/macos" "$TARGET/qt-sdk"
cmake "-DQT_SDK_PREFIX=$TARGET/qt-sdk" "-DWORK_ROOT=$TARGET/quick-fix" \
    "-DQT_BUILD_JOBS=${PODLORD_BUILD_JOBS:-4}" -P "$SCRIPT_DIR/qt-quick-shutdown.cmake"
curl --fail --location --silent --show-error "https://github.com/jbeder/yaml-cpp/archive/refs/tags/yaml-cpp-$YAML_VERSION.tar.gz" -o "$TARGET/yaml-cpp-source.tar.gz"
printf '%s  %s\n' "$YAML_SHA" "$TARGET/yaml-cpp-source.tar.gz" | shasum -a 256 -c -
mkdir "$TARGET/yaml-cpp-source"
tar -xzf "$TARGET/yaml-cpp-source.tar.gz" --strip-components=1 -C "$TARGET/yaml-cpp-source"
cmake -S "$TARGET/yaml-cpp-source" -B "$TARGET/yaml-cpp-build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
    -DCMAKE_INSTALL_PREFIX="$TARGET/yaml-cpp" -DYAML_BUILD_SHARED_LIBS=ON \
    -DYAML_CPP_BUILD_TESTS=OFF -DYAML_CPP_BUILD_TOOLS=OFF
cmake --build "$TARGET/yaml-cpp-build" --parallel "${PODLORD_BUILD_JOBS:-4}"
cmake --install "$TARGET/yaml-cpp-build"
curl --fail --location --silent --show-error "https://github.com/openssl/openssl/releases/download/openssl-$SSL_VERSION/openssl-$SSL_VERSION.tar.gz" -o "$TARGET/openssl-source.tar.gz"
build_openssl
{
    printf 'Qt: %s (official macOS desktop archives, qtmultimedia, qtwebsockets and qtshadertools)\n' "$QT_VERSION"
    printf 'Installer: aqtinstall 3.3.0\nyaml-cpp: %s\nyaml-cpp source SHA256: %s\n' "$YAML_VERSION" "$YAML_SHA"
    printf 'OpenSSL: %s LTS\nOpenSSL source SHA256: %s\n' "$SSL_VERSION" "$SSL_SHA"
    printf 'OpenSSL prefix: %s/openssl\n' "$TARGET"
    printf 'Build architecture: %s\nCandidate deployment floor: macOS 13.0\n' "$(uname -m)"
    cat "$TARGET/quick-fix/qt-quick-fix.txt"
    cmake --version
    xcrun clang --version
} > "$TARGET/build-inputs.txt"
complete=true
printf 'Qt prefix: %s/qt/%s/macos\nyaml-cpp prefix: %s/yaml-cpp\nOpenSSL prefix: %s/openssl\n' "$TARGET" "$QT_VERSION" "$TARGET" "$TARGET"
