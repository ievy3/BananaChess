#!/bin/bash
# Runs the app by a script of steps, at both handhelds' sizes at once, against the stand-in server, and keeps pictures of its
# panels: tests/shots.sh <script in tests/scripts> <out folder> [language]. REAL=1: with the real Lichess.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; NAME="$1" OUT="$2" L="${3:-ko}"
. "$HERE/packaging/names.sh"
T="$(mktemp -d)"; MOCK=
trap '[ -z "$MOCK" ] || kill "$MOCK"; rm -rf "$T"' EXIT
if [ -z "${REAL:-}" ]; then
	python3 -I "$HERE/tests/mock_lichess.py" > "$T/port" & MOCK=$!
	for _ in $(seq 50); do [ -s "$T/port" ] && break; sleep .1; done
	export APP_TEST_API="http://127.0.0.1:$(cat "$T/port")"
fi
pids=()
for size in 640x480 1024x768; do
	mkdir -p "$OUT/$size" "$T/$size/$APP_ID"
	printf 'text=%s\nconfirm=%s\n' "$L" "$([ "$NAME" = ends ] && echo off || echo on)" > "$T/$size/$APP_ID/settings.conf"
	[ ! -f "$HERE/tests/seeds/$NAME.game" ] || cp "$HERE/tests/seeds/$NAME.game" "$T/$size/$APP_ID/local.game"
	SDL_VIDEODRIVER="${DRIVER:-offscreen}" SDL_AUDIODRIVER=dummy XDG_CONFIG_HOME="$T/$size" APP_PANEL=$size APP_SCRIPT="$HERE/tests/scripts/$NAME.txt" APP_SHOTS="$OUT/$size" \
		timeout 120 bash "$HERE/tools/wsl-run.sh" app > "$OUT/$size/out.txt" 2>&1 & pids+=($!)
done
bad=0
for p in "${pids[@]}"; do wait "$p" || { echo "ended with $?"; bad=1; }; done
for size in 640x480 1024x768; do cp "$T/$size/$APP_ID/log.txt" "$OUT/$size/" 2>/dev/null || true; done
exit $bad
