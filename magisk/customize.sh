#!/system/bin/sh
# Executed by standard Magisk-compatible installers when SKIPUNZIP is not 1.
# Core module files are extracted by the installer from the zip root.
SKIPUNZIP=0

ui_print "- kfgp: installing KPM getpriority UID filter (ARM64, KernelPatch / FolkPatch)"
if [ "$(uname -m)" != "aarch64" ]; then
    abort "! Unsupported architecture: $(uname -m) (arm64 required)"
fi

set_perm_recursive "$MODPATH/bin" 0 0 0755 0755
set_perm "$MODPATH/kfgp.kpm" 0 0 0644
set_perm "$MODPATH/module.prop" 0 0 0644
set_perm "$MODPATH/config.conf" 0 0 0644
