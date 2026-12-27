#!/system/bin/sh
PATH=/data/adb/ksu/bin:/data/adb/ap/bin:/data/adb/magisk:/system/bin:/vendor/bin:$PATH
MODDIR=${0%/*}

chmod 0755 "$MODDIR/bin/kfgpctl" "$MODDIR/bin/fgp_sync" 2>/dev/null
[ -f "$MODDIR/scripts/sync.sh" ] && chmod 0755 "$MODDIR/scripts/sync.sh" 2>/dev/null

# Stop legacy polling daemon if present (avoid it overwriting KPM rules)
for P in $(pidof kfgpctl); do kill "$P" 2>/dev/null; done
rm -f /dev/.kfgp_daemon.pid

# Ensure KPM is loaded early (post-fs-data normally already did this)
"$MODDIR/bin/kfgpctl" load "$MODDIR/kfgp.kpm" >/dev/null 2>&1

SYNC="$MODDIR/scripts/sync.sh"
if [ -x "$SYNC" ]; then
	if [ "$1" = "--no-bg" ] || [ "$(getprop sys.boot_completed 2>/dev/null)" = "1" ]; then
		sh "$SYNC" apply >/dev/null 2>&1
		sh "$SYNC" hma-sync boot >/dev/null 2>&1
		sh "$SYNC" watch-restart >/dev/null 2>&1
	else
		sh "$SYNC" --early >/dev/null 2>&1
		(
			_wait=0
			while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ "$_wait" -lt 120 ]; do
				sleep 2
				_wait=$((_wait + 2))
			done
			sleep 3
			sh "$SYNC" apply >/dev/null 2>&1
			sh "$SYNC" hma-sync boot >/dev/null 2>&1
			sh "$SYNC" watch-restart >/dev/null 2>&1
		) &
	fi
fi
