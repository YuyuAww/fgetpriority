#!/system/bin/sh
MODDIR=${0%/*}
CALLER_PKG=com.eltavine.duckdetector
SYNC_INTERVAL=15
[ -f "$MODDIR/config.conf" ] && . "$MODDIR/config.conf"

PIDFILE=/dev/.kfgp_daemon.pid
if [ -f "$PIDFILE" ]; then
    OLD=$(cat "$PIDFILE" 2>/dev/null)
    if [ -n "$OLD" ] && kill -0 "$OLD" 2>/dev/null; then
        exit 0
    fi
fi

chmod 0755 "$MODDIR/bin/kfgpctl"
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
"$MODDIR/bin/kfgpctl" daemon "$CALLER_PKG" "$SYNC_INTERVAL" "$MODDIR/disable_filter" >/dev/null 2>&1 &
echo $! > "$PIDFILE"
