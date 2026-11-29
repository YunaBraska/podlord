#!/bin/sh
set -eu

# The caller serializes Store deliveries so a completed upload precedes the next
# allocation. Five-second slots leave room for both platforms in Apple's 4.2.2 format.
clock=$(date -u '+%s %Y %m %d')
IFS=' ' read -r seconds year month day <<EOF
$clock
EOF
case "$seconds" in ''|*[!0-9]*) printf 'Invalid UTC timestamp.\n' >&2; exit 1 ;; esac
epoch=1767225600 # 2026-01-01 UTC
[ "$seconds" -ge "$epoch" ] || { printf 'UTC timestamp precedes the Apple build epoch.\n' >&2; exit 1; }
# Start above the old run-number scheme and the previous version-as-build scheme.
slot=$(((seconds - epoch) / 5))
macos=$((30000000 + 2 * slot))
ios=$((macos + 1))
[ "$ios" -lt 100000000 ] || { printf 'Apple build number range exhausted.\n' >&2; exit 1; }
printf 'version=%s.%s.%s\n' "$year" "${month#0}" "${day#0}"
printf 'macos_build_number=%d.%d.%d\n' "$((macos / 10000))" "$((macos / 100 % 100))" "$((macos % 100))"
printf 'ios_build_number=%d.%d.%d\n' "$((ios / 10000))" "$((ios / 100 % 100))" "$((ios % 100))"
