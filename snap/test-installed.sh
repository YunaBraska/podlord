#!/bin/sh
set -eu

export PODLORD_DISABLE_AUDIO=1
snap run podlord --version | grep -Fx "Podlord Native $1"
[ "$QT_QPA_PLATFORM" = xcb ] || exit 0
snap run podlord &
pid=$!
trap 'kill "$pid" 2>/dev/null || :; wait "$pid" || :' EXIT
for _ in $(seq 1 50); do
    kill -0 "$pid"
    if xwininfo -root -tree | grep -qi '"Podlord'; then exit 0; fi
    sleep 0.2
done
printf 'The installed PodLord window did not appear.\n' >&2
exit 1
