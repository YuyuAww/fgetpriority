#!/system/bin/sh
MODDIR=${0%/*}
chmod 0755 "$MODDIR/bin/kfgpctl"
# Early load with filter disabled (default enabled=0) until service stage syncs rules
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
