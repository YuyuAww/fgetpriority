#!/system/bin/sh
MODDIR=${0%/*}
CALLER_PKGS=com.eltavine.duckdetector
if [ -f "$MODDIR/config.conf" ]; then
    . "$MODDIR/config.conf"
    [ -z "$CALLER_PKGS" ] && [ -n "$CALLER_PKG" ] && CALLER_PKGS="$CALLER_PKG"
fi
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
"$MODDIR/bin/kfgpctl" sync $CALLER_PKGS
"$MODDIR/bin/kfgpctl" status
