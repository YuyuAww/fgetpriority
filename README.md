# kfgp · getpriority UID Filter (KPM Edition)

> kfgp is a native **KPM (KernelPatch Module)** implementation of the `getpriority` UID visibility filter concept from [Afefegeb/fgetpriority](https://github.com/Afefegeb/fgetpriority), targeting **ARM64 Linux 4.19 kernels running KernelPatch / APatch / FolkPatch**. It ships as a standard Magisk/APatch module ZIP with a full WebUI and native HMA-OSS auto-sync.

[简体中文](README_zh-CN.md) · [Changelog](changelog.md) · [Fork history & contributing](CONTRIBUTING.md) · [License](LICENSE)

> **This repository is KPM-only.** Upstream LKM (`.ko`) sources and workflows are not part of this branch; the active implementation is `kpm/` + `magisk/`, built by `.github/workflows/build-kpm.yaml`.

## Features

- **Full WebUI** ported from upstream fgetpriority: Overview & policy, Apps & UIDs (search / filter / batch), Diagnostics (rule simulator, live probe, config preview/reset), zh/en switch. It polls status every 5 seconds so watcher/sync changes appear without manual refresh.
- **Native HMA-OSS policy compiler + inotify watcher (`bin/fgp_sync`)**: compiles HMA-OSS scopes, templates, preset cache and built-in presets into per-caller rules, watches `config.json` / `preset_cache_v2.json` / `packages.list` in real time (2s debounce), and applies without polling.
- **KPM rule engine**: hooks `__arm64_sys_getpriority`, `__arm64_sys_setpriority` and `__arm64_sys_ioprio_get` via `hook_wrap`; returns `-ESRCH` to configured caller apps probing hidden target UIDs. Supports per-caller blacklist / allowlist / all modes, global mode, SDK sandbox callers (`20000..29999` → host), sandbox target UIDs (`+10000`) and caller exemptions.
- **Multi-caller / HMA profiles**: each HMA-OSS scope app uses its own policy slot compiled to KPM rules; manual WebUI hide/allow lists overlay onto all profiles.
- **Standard module ZIP**: `META-INF/com/google/android/update-binary`, `updater-script`, `customize.sh`, boot scripts, WebUI, `kfgp.kpm`, `kfgpctl`, `fgp_sync`.
- **Crash-safe status replies**: kernel replies use kernel stack buffers + `compat_copy_to_user`.

## Why KPM instead of LKM (.ko)?

On the target 4.19 folkpatch kernel:
- `CONFIG_KPROBES` is disabled and official LKM releases only cover GKI 5.10–6.18.
- KernelPatch's loader for ordinary Linux LKMs skips `mod->init` (module appears Live in `/proc/modules`, `insmod` returns 0, init never runs). Native KPM sections (`.kpm.init`, `.kpm.ctl0`, `.kpm.exit`) load, control and unload properly.

## Module Package Layout

```text
kfgp-module.zip
├── META-INF/com/google/android/{update-binary, updater-script}
├── customize.sh
├── module.prop
├── post-fs-data.sh              # Loads KPM early
├── service.sh                   # Apply config, HMA boot sync, start inotify watcher
├── action.sh                    # Manual sync + status
├── uninstall.sh                 # Stop watcher, unload KPM, clean /data/adb/kfgp
├── kfgp.kpm                     # KernelPatch module
├── bin/kfgpctl                  # Static ARM64 KPM control / batch tool
├── bin/fgp_sync                 # Native HMA-OSS compiler + inotify watcher
├── scripts/sync.sh              # Config resolver / runtime compiler
├── scripts/kfgp_apply.awk       # runtime.conf → KPM rule batch compiler
├── webroot/{index.html,app.js,style.css,hma_presets.js}
└── icon.png
```

## Installation

> Version numbering starts at 1. A manager may consider this a downgrade if a development build with a higher version code is already installed. Back up your configuration first.

1. The first stable version is `v1.0.0` (versionCode 1). Once published, its archive is `kfgp-module-v1.0.0.zip` on [Releases](https://github.com/YuyuAww/fgetpriority/releases).
2. Install it in KernelPatch / FolkPatch / APatch / Magisk manager ("Install from local").
3. Reboot (or run `/data/adb/modules/kfgp/service.sh` manually after loading KPM).
4. Open the module WebUI. If you use **HMA-OSS**, tap **一键读取本机 HMA-OSS** (or import JSON) — the watcher keeps rules in sync afterwards.

## Configuration

Persistent config lives in `/data/adb/kfgp/config.conf` (created automatically, survives module upgrades) in the upstream-compatible format: `enabled`, `mode`, `caller_mode`, `filter_sandbox`, `hide_pkg`/`allow_pkg`/`scope_pkg`/`exempt_pkg`, `prof_mode*`, `bind_pkg`, etc. The WebUI writes this file atomically and applies immediately.

- Config/runtime dir: `/data/adb/kfgp/` (`config.conf`, `runtime.conf`, sync state, watch pid)
- CLI: `/data/adb/modules/kfgp/bin/kfgpctl` (`load|unload|status|enable|rule|exempt|clear|batch|probe`); `scripts/sync.sh` (`apply|status|hma-sync|watch-restart|...`)
- Legacy `CALLER_PKGS` / `SYNC_INTERVAL` config is no longer used; the new HMA compiler reads all configured HMA-OSS scopes automatically.

## Repository Layout

- `kpm/kfgp.c` — KPM kernel module source
- `kpm/kfgpctl.c` — static ARM64 control tool source
- `kpm/fgp_sync.cpp` — HMA-OSS policy compiler & inotify watcher
- `kpm/kpm.lds` — KPM linker script
- `magisk/` — module template (scripts, WebUI, installer)
- `.github/workflows/build-kpm.yaml` — build & release pipeline
- `build-local-zip.sh` — local packaging script with self-check
- `changelog.md` — release notes

## Known Limitations (KPM 4.19)

- **Isolated process caller attribution (`90000..99999`)** needs the upstream `system_server` Zygisk bridge; KPM currently has no bridge, so the WebUI option is kept for config compatibility but not enforced.
- `require_seccomp` / `hide_cross_user` are parsed for compatibility and passed through status, but KPM rule matching is based on caller/target UID pairs (cross-user UID offsets are not inferred).
- `filter_sandbox` is enforced: sandbox callers are mapped to their host app, and sandbox target UIDs (`host + 10000`) are added to rule batches.
- Rule capacity is 8192 caller-target pairs; very large allowlist setups can hit the limit (sync reports failure in WebUI).

## Credits & License

- Original fgetpriority concept & WebUI: backslashxx, Afefegeb
- KernelPatch & KPM infrastructure: bmax121, APatch / FolkPatch
- KPM port, sync script & packaging: YuyuAww
- License: GPL-2.0
