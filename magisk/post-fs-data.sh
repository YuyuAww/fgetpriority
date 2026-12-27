#!/system/bin/sh
MODDIR=${0%/*}
chmod 0755 "$MODDIR/bin/kfgpctl"
# Load KPM early; filter starts disabled until service.sh syncs rules
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm"
