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
trap 'sudo snap remove --purge podlord' EXIT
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
