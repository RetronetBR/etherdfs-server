#!/bin/sh
#
# Local stop helper for ethersrv-linux.
#

set -eu

PIDFILE=${ETHERSRV_PIDFILE:-/tmp/ethersrv-linux.pid}
PROCNAME=${ETHERSRV_PROCNAME:-ethersrv-linux}

if [ -f "$PIDFILE" ]; then
  pid=$(cat "$PIDFILE" 2>/dev/null || true)
  if [ -n "${pid:-}" ] && kill -0 "$pid" 2>/dev/null; then
    kill -TERM "$pid"
    i=0
    while kill -0 "$pid" 2>/dev/null && [ "$i" -lt 50 ]; do
      sleep 0.1
      i=$((i + 1))
    done
  fi
  rm -f "$PIDFILE"
  echo "ethersrv-linux stopped"
  exit 0
fi

if pkill -TERM -x "$PROCNAME" 2>/dev/null; then
  echo "ethersrv-linux stop signal sent"
  exit 0
fi

echo "No pidfile found and no running $PROCNAME process detected." >&2
exit 1
