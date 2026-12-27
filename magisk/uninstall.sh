#!/system/bin/sh
PATH=/data/adb/ksu/bin:/data/adb/ap/bin:/data/adb/magisk:/system/bin:/vendor/bin:$PATH
MODDIR=${0%/*}

# Stop HMA-OSS auto-sync watcher and legacy daemon
for P in $(pidof fgp_sync); do kill "$P" 2>/dev/null; done
for P in $(pidof kfgpctl); do kill "$P" 2>/dev/null; done
sleep 1
for P in $(pidof fgp_sync); do kill -9 "$P" 2>/dev/null; done

if [ -x "$MODDIR/bin/kfgpctl" ]; then
	"$MODDIR/bin/kfgpctl" enable 0 >/dev/null 2>&1
	"$MODDIR/bin/kfgpctl" unload >/dev/null 2>&1
fi

rm -rf /data/adb/kfgp 2>/dev/null
rm -f /dev/.kfgp_daemon.pid 2>/dev/null
