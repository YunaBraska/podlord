#!/bin/sh
set -eu
[ "$#" -eq 1 ] && [ -x "$1" ] || { printf 'Usage: %s LINUX_NOTIFICATIONS_TEST\n' "$0" >&2; exit 2; }
run=$(mktemp -d)
trap 'rm -rf "$run"' EXIT
xvfb-run -a -s '-screen 0 1280x720x24' dbus-run-session -- sh -eu -c '
    test_binary=$1
    run=$2
    mkdir "$run/home" "$run/runtime"
    chmod 700 "$run/runtime"
    export HOME="$run/home" XDG_RUNTIME_DIR="$run/runtime"
    cat > "$run/dunstrc" <<EOF
[global]
    origin = top-right
    mouse_left_click = do_action, close_current
EOF
    dunst -conf "$run/dunstrc" > "$run/dunst.log" 2>&1 &
    daemon=$!
    testpid=
    trap "kill $daemon \${testpid:-} 2>/dev/null || true" EXIT
    i=0
    until dbus-send --session --print-reply --dest=org.freedesktop.DBus /org/freedesktop/DBus \
        org.freedesktop.DBus.NameHasOwner string:org.freedesktop.Notifications 2>/dev/null | grep -q "boolean true"; do
        i=$((i + 1))
        [ "$i" -lt 50 ] || { cat "$run/dunst.log"; exit 1; }
        sleep 0.1
    done
    PODLORD_REAL_NOTIFICATION_SMOKE=1 "$test_binary" realDaemonDeliveryAndActivation > "$run/test.log" 2>&1 &
    testpid=$!
    i=0
    window=
    until [ -n "$window" ]; do
        window=$(xdotool search --onlyvisible --class Dunst 2>/dev/null | head -1 || true)
        i=$((i + 1))
        if [ "$i" -ge 100 ]; then cat "$run/dunst.log" "$run/test.log"; exit 1; fi
        sleep 0.1
    done
    xwininfo -id "$window" | grep -q "Map State: IsViewable"
    xdotool mousemove --window "$window" 20 20 click --clearmodifiers 1
    if ! wait "$testpid"; then cat "$run/dunst.log" "$run/test.log"; exit 1; fi
    cat "$run/test.log"
' sh "$1" "$run"
