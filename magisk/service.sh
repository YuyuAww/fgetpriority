#!/system/bin/sh
MODDIR=${0%/*}
CALLER_PKGS=com.eltavine.duckdetector
SYNC_INTERVAL=15
if [ -f "$MODDIR/config.conf" ]; then
    . "$MODDIR/config.conf"
    # Backward compatibility with single-package key
    [ -z "$CALLER_PKGS" ] && [ -n "$CALLER_PKG" ] && CALLER_PKGS="$CALLER_PKG"
fi

PIDFILE=/dev/.kfgp_daemon.pid
if [ -f "$PIDFILE" ]; then
    OLD=$(cat "$PIDFILE" 2>/dev/null)
    if [ -n "$OLD" ] && kill -0 "$OLD" 2>/dev/null; then
        exit 0
    fi
fi

chmod 0755 "$MODDIR/bin/kfgpctl"
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
setsid "$MODDIR/bin/kfgpctl" daemon "$CALLER_PKGS" "$SYNC_INTERVAL" "$MODDIR/disable_filter" </dev/null >/dev/null 2>&1 &
sleep 1
PID=$(pidof kfgpctl | head -n1)
[ -z "$PID" ] && PID=$!
echo "$PID" > "$PIDFILE"
