#!/system/bin/sh
MODDIR=${0%/*}
for P in $(pidof kfgpctl); do kill "$P" 2>/dev/null; done
"$MODDIR/bin/kfgpctl" enable 0
"$MODDIR/bin/kfgpctl" unload
rm -f /dev/.kfgp_daemon.pid
