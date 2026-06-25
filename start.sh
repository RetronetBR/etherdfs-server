#!/bin/sh
#
# Local launcher for ethersrv-linux.
#
# Usage:
#   ETHERSRV_BIN=./ethersrv-linux ./start.sh eth0 /path/to/share [more...]
#   ETHERSRV_BIN=./ethersrv-linux ./start.sh --foreground eth0 /path/to/share [more...]
#

set -eu

BIN=${ETHERSRV_BIN:-./ethersrv-linux}
PIDFILE=${ETHERSRV_PIDFILE:-/tmp/ethersrv-linux.pid}
FOREGROUND=${ETHERSRV_FOREGROUND:-0}

if [ "${1:-}" = "--foreground" ]; then
  FOREGROUND=1
  shift
fi

if [ "$#" -lt 2 ]; then
  echo "Usage: $0 [--foreground] iface directory [directory2 ...]" >&2
  exit 1
fi

if [ "$FOREGROUND" -eq 1 ]; then
  exec "$BIN" -f "$@"
fi

if [ -f "$PIDFILE" ]; then
  oldpid=$(cat "$PIDFILE" 2>/dev/null || true)
  if [ -n "${oldpid:-}" ] && kill -0 "$oldpid" 2>/dev/null; then
    echo "ethersrv-linux already running with PID $oldpid" >&2
    exit 1
  fi
fi

"$BIN" -f "$@" &
pid=$!
printf '%s\n' "$pid" > "$PIDFILE"
echo "ethersrv-linux started with PID $pid"
