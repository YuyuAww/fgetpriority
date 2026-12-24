#!/system/bin/sh
MODDIR=${0%/*}
. "$MODDIR/config.conf"
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
"$MODDIR/bin/kfgpctl" sync "$CALLER_PKG"
"$MODDIR/bin/kfgpctl" status
