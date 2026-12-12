#!/bin/sh
set -eu
if [ "$#" -ne 2 ] || [ ! -f "$1" ]; then
    printf 'Usage: %s <snap-file> <release-version>\n' "$0" >&2
    exit 2
fi
if snap list podlord >/dev/null 2>&1 || [ "$(snap debug confinement)" != strict ]; then
    printf 'Use an isolated Linux runner with strict snap confinement and no installed PodLord.\n' >&2
    exit 1
fi
sudo snap install --dangerous "$1"
evidence=$(mktemp -d)
compositor=
cleanup() {
    if [ -n "$compositor" ]; then kill "$compositor" 2>/dev/null || :; wait "$compositor" || :; fi
    rm -r -- "$evidence"
    sudo snap remove --purge podlord
}
trap cleanup EXIT
export EXPECTED_VERSION="$2"
# The display and app process are created in the child shell.
# shellcheck disable=SC2016
xvfb-run --auto-servernum --server-args='-screen 0 1280x900x24 -ac -nolisten tcp' sh -eu -c '
    export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software PODLORD_DISABLE_AUDIO=1
    snap run podlord --version | grep -Fx "Podlord Native $EXPECTED_VERSION"
    snap run podlord &
    pid=$!
    trap "kill $pid; wait $pid || :" EXIT
    for attempt in $(seq 1 50); do
        kill -0 "$pid"
        if xwininfo -root -tree | grep -qi "\"Podlord"; then exit 0; fi
        sleep 0.2
    done
    printf "The installed PodLord window did not appear.\n" >&2
    exit 1
'
XDG_RUNTIME_DIR="/run/user/$(id -u)"
export XDG_RUNTIME_DIR WAYLAND_DISPLAY=wayland-7 QT_QPA_PLATFORM=wayland
[ -d "$XDG_RUNTIME_DIR" ] || sudo install -d -m 700 -o "$(id -u)" -g "$(id -g)" "$XDG_RUNTIME_DIR"
test ! -e "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
weston --backend=headless-backend.so --renderer=pixman --socket="$WAYLAND_DISPLAY" --idle-time=0 >"$evidence/weston.log" 2>&1 &
compositor=$!
attempt=0
while [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]; do
    kill -0 "$compositor" || { cat "$evidence/weston.log" >&2; exit 1; }
    attempt=$((attempt + 1))
    [ "$attempt" -lt 50 ] || { cat "$evidence/weston.log" >&2; exit 1; }
    sleep 0.1
done
timeout 15s snap run podlord --version >"$evidence/version" 2>"$evidence/wayland.log" || { cat "$evidence/wayland.log" >&2; exit 1; }
grep -Fx "Podlord Native $EXPECTED_VERSION" "$evidence/version"
if grep -Ei 'failed to create xkb context|failed to create wl_display' "$evidence/wayland.log"; then exit 1; fi
