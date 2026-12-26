#!/bin/sh
# Local packer for kfgp module zip. Fails hard if installer scripts (META-INF) are missing.
# Usage: place compiled kfgp.kpm into magisk/kfgp.kpm and kfgpctl into magisk/bin/kfgpctl, then run:
#   sh build-local-zip.sh [output.zip]
set -eu

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$DIR/magisk"
OUT="${1:-$DIR/kfgp-module.zip}"

for req in \
    module.prop \
    config.conf \
    post-fs-data.sh \
    service.sh \
    action.sh \
    uninstall.sh \
    kfgp.kpm \
    bin/kfgpctl \
    webroot/index.html \
    META-INF/com/google/android/update-binary \
    META-INF/com/google/android/updater-script
do
    if [ ! -f "$SRC/$req" ]; then
        echo "FATAL: missing required module file: $SRC/$req" >&2
        exit 1
    fi
done

STAGE=$(mktemp -d /tmp/kfgp_stage.XXXXXX)
trap 'rm -rf "$STAGE"' EXIT INT TERM
cp -r "$SRC/." "$STAGE/"
rm -f "$STAGE/disable_filter" "$STAGE/update" "$STAGE/kfgp.kpm.tmp" "$STAGE/config.conf.tmp"

if [ ! -f "$STAGE/icon.png" ]; then
    python3 -c "import base64;open('$STAGE/icon.png','wb').write(base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAQAAAC1+jfqAAAAF0lEQVR42mNkYPj/n4GBgYGJAQoAHgQCAKf/BwHY/5mYAAAAAElFTkSuQmCC'))"
fi

chmod 0644 "$STAGE/module.prop" "$STAGE/config.conf" "$STAGE/kfgp.kpm" \
           "$STAGE/icon.png" "$STAGE/webroot/index.html" \
           "$STAGE/META-INF/com/google/android/updater-script"
chmod 0755 "$STAGE"/*.sh "$STAGE/bin/kfgpctl" "$STAGE/META-INF/com/google/android/update-binary"

for s in "$STAGE"/*.sh "$STAGE/META-INF/com/google/android/update-binary"; do
    sh -n "$s" || { echo "FATAL: shell syntax error in $s" >&2; exit 1; }
done

rm -f "$OUT"
(cd "$STAGE" && zip -qr "$OUT" .)

python3 - "$OUT" <<'PY'
import sys, zipfile
p = sys.argv[1]
with zipfile.ZipFile(p) as z:
    names = set(z.namelist())
    must = {
        'META-INF/com/google/android/update-binary',
        'META-INF/com/google/android/updater-script',
        'module.prop', 'webroot/index.html', 'bin/kfgpctl', 'kfgp.kpm',
    }
    missing = must - names
    if missing:
        raise SystemExit(f'FATAL: packed zip missing entries: {sorted(missing)}')
    mode = z.getinfo('META-INF/com/google/android/update-binary').external_attr >> 16
    if not (mode & 0o111):
        raise SystemExit(f'FATAL: update-binary inside zip is not executable (mode={oct(mode)})')
    print(f'OK: {p} verified (META-INF update-binary mode {oct(mode)})')
PY
