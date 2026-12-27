#!/system/bin/sh
PATH=/data/adb/ksu/bin:/data/adb/ap/bin:/data/adb/magisk:/system/bin:/vendor/bin:$PATH
MODDIR=${0%/*}
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm" >/dev/null 2>&1
sh "$MODDIR/scripts/sync.sh" apply >/dev/null 2>&1
sh "$MODDIR/scripts/sync.sh" hma-sync manual >/dev/null 2>&1
sh "$MODDIR/scripts/sync.sh" status
