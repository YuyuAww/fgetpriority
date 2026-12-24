#!/system/bin/sh
MODDIR=${0%/*}
[ -f /dev/.kfgp_daemon.pid ] && kill "$(cat /dev/.kfgp_daemon.pid)" 2>/dev/null
"$MODDIR/bin/kfgpctl" enable 0
"$MODDIR/bin/kfgpctl" unload
rm -f /dev/.kfgp_daemon.pid
