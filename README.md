# kfgp · getpriority UID Filter (4.19 KernelPatch / FolkPatch KPM Edition)

> A KPM (KernelPatch Module) edition derived from the UID-filtering concept of [fgetpriority](https://github.com/Afefegeb/fgetpriority), targeting **ARM64 Linux 4.19 kernels running KernelPatch / APatch / FolkPatch**. It ships as a **standard Magisk/APatch module zip** (including `update-binary` installer entry) with a **built-in WebUI**.

中文说明见 [README_zh-CN.md](README_zh-CN.md)。

## Overview

App-hiding tools such as HMA-OSS hide package names from PackageManager queries, but running processes of hidden apps still expose their UIDs through priority syscalls. Detectors like DuckDetector compare `getpriority` task UIDs against package visibility and flag mismatches (`getpriority UID visibility: Behavior mismatch observed`).

kfgp hooks `__arm64_sys_getpriority`, `__arm64_sys_setpriority`, and `__arm64_sys_ioprio_get` via KernelPatch's official `hook_wrap` API so that configured **caller** apps receive `-ESRCH` when probing hidden **target** UIDs — identical to those UIDs having no running processes.

### Why KPM instead of LKM (.ko)?

On the target 4.19 folkpatch kernel:
- `CONFIG_KPROBES` is disabled and official LKM releases only cover GKI 5.10–6.18.
- KernelPatch's loader for ordinary Linux LKMs skips `mod->init` (module appears Live in `/proc/modules`, `insmod` returns 0, init function never runs). Native KPM sections (`.kpm.init`, `.kpm.ctl0`, `.kpm.exit`) load, control, and unload properly via KernelPatch supercalls.

## Features

- Per-caller blacklist rules sourced directly from HMA-OSS `config.json` (`scope` + `templates`, blacklist mode).
- Multiple callers supported simultaneously (`CALLER_PKGS="com.eltavine.duckdetector com.maple.detect"`), each filtered against its own HMA-OSS hidden app list.
- Only UIDs with currently running processes are added to rules. A background daemon refreshes rules every `SYNC_INTERVAL` seconds (default 15s).
- Standard module zip layout with `META-INF/com/google/android/update-binary`, `updater-script`, `module.prop`, boot scripts, and clean KPM unload on uninstall.
- Built-in WebUI (`webroot/index.html`) using the standard single-string `ksu.exec(cmd)` bridge for status, caller list management, and toggles.

## Module Package Layout

```text
kfgp-module.zip
├── META-INF/com/google/android/{update-binary, updater-script}
├── customize.sh
├── module.prop                  # No upstream updateJson (prevents accidental GKI update)
├── config.conf
├── post-fs-data.sh              # Loads KPM early (filter initially disabled)
├── service.sh                   # Starts background sync daemon via setsid
├── action.sh                    # Immediate rule sync + status printout
├── uninstall.sh                 # Stops daemon, disables filter, unloads KPM
├── kfgp.kpm                     # KernelPatch module binary
├── bin/kfgpctl                  # Static ARM64 control & sync binary
├── icon.png
└── webroot/index.html           # WebUI page
```

## Installation

1. Download `kfgp-module.zip` from the `kfgp-latest` GitHub Release.
2. Install it from your KernelPatch/FolkPatch/APatch manager's module screen ("Install from local").
3. Reboot to run boot scripts cleanly (or run `/data/adb/modules/kfgp/service.sh` manually).
4. HMA-OSS is expected at `/data/misc/hide_my_applist_*/config.json` for automatic hidden-list sync.

## Configuration

Edit `/data/adb/modules/kfgp/config.conf` or use the WebUI:

```sh
CALLER_PKGS="com.eltavine.duckdetector com.maple.detect"
SYNC_INTERVAL=15
```

- Temporary disable flag: `touch /data/adb/modules/kfgp/disable_filter` (stops daemon from re-enabling filtering); `rm` it to resume.
- CLI tool: `/data/adb/modules/kfgp/bin/kfgpctl` (`load|unload|status|enable|rule|clear|sync|daemon`).

## Build

GitHub Actions (`.github/workflows/build-kpm.yaml`) compiles `kpm/kfgp.c` against KernelPatch headers (`-nostdinc -fno-pic -fno-pie`), builds `kpm/kfgpctl.c` as a static ARM64 Android binary via the runner's NDK, packages `magisk/` into `kfgp-module.zip`, and uploads it to the `kfgp-latest` release.

## Credits & License

- Original fgetpriority concept: backslashxx, Afefegeb
- KernelPatch & KPM infrastructure: bmax121, APatch / FolkPatch
- KPM port, sync daemon & WebUI: YuyuAww
- License: GPL-2.0
