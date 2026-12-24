#!/system/bin/sh
MODDIR=${0%/*}
CALLER_PKGS=com.eltavine.duckdetector
[ -f "$MODDIR/config.conf" ] && . "$MODDIR/config.conf"
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
"$MODDIR/bin/kfgpctl" sync $CALLER_PKGS
"$MODDIR/bin/kfgpctl" status
