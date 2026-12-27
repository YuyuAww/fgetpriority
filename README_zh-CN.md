# kfgp · getpriority UID 过滤模块（KPM 版）

[English](README.md) · [更新日志](changelog.md) · [分支沿革与贡献指南](CONTRIBUTING.md) · [许可证](LICENSE)

> 本仓库基于上游 [Afefegeb/fgetpriority](https://github.com/Afefegeb/fgetpriority)（作者 Afefegeb / backslashxx）的 UID 过滤思路与 WebUI 设计，针对 **ARM64 Linux 4.19 + KernelPatch / APatch / FolkPatch** 以 **原生 KPM 内核模块** 实现，提供标准 Magisk/APatch 模块包、完整 WebUI 与原生 HMA-OSS 自动同步。

> **本仓库已完全切换为 KPM 实现**：上游 LKM（`.ko`）源码与构建流程均已移除，当前有效实现为 `kpm/` + `magisk/`，由 `.github/workflows/build-kpm.yaml` 构建发布。

## 主要特性

- **完整 WebUI**：参考上游 fgetpriority 的 WebUI，包含「概览与策略 / 应用与 UID / 诊断测试」三页、中英文切换、应用搜索/过滤/批量勾选、UID 规则模拟器、内核实时探针、配置预览/恢复默认；每 5 秒自动刷新状态，Watcher/同步结果无需手动刷新即可看到。
- **原生 HMA-OSS 策略编译器 + inotify 监听（`bin/fgp_sync`）**：解析 HMA-OSS scope、模板、preset_cache 与内置预设，合并为按调用者分组的动态策略槽；实时监听 `config.json` / `preset_cache_v2.json` / `packages.list`（2 秒防抖），无需轮询即可自动同步并应用。
- **KPM 规则引擎**：通过 KernelPatch `hook_wrap` 挂钩 `__arm64_sys_getpriority`、`__arm64_sys_setpriority`、`__arm64_sys_ioprio_get`，对配置调用者探测被隐藏目标 UID 时返回 `-ESRCH`；支持按调用者黑/白名单/全部隐藏模式、全局模式、SDK 沙盒调用者归属（`20000..29999` → 宿主）、沙盒目标 UID（`+10000`）与豁免调用者。
- **多调用者 / HMA 策略槽**：HMA-OSS 中每个作用域应用按其自身窗口规则生成独立内核规则；WebUI 手动勾选的全局隐藏/放行项自动叠加到全部策略槽。
- **标准模块包**：包含 `META-INF/com/google/android/update-binary`、`updater-script`、`customize.sh`、开机脚本、WebUI、`kfgp.kpm`、`kfgpctl`、`fgp_sync`。
- **安全回传**：内核模块所有回传文本使用内核栈缓冲区 + `compat_copy_to_user`，避免 PAN panic。

## 为什么使用 KPM 而不是 LKM（.ko）

- 内核版本为 4.19，官方 LKM 包仅提供 GKI（5.10～6.18）预编译模块。
- 本机内核 `CONFIG_KPROBES` 未开启；实测 KernelPatch / FolkPatch 对普通 LKM 装载路径会跳过 `mod->init`（`insmod` 返回 0、模块显示 Live 但初始化不运行），原生 KPM（`.kpm.init` / `.kpm.ctl0` / `.kpm.exit`）才能正常加载、控制与卸载。

## 模块包目录结构

```text
kfgp-module.zip
├── META-INF/com/google/android/{update-binary, updater-script}
├── customize.sh
├── module.prop
├── post-fs-data.sh              # 开机早期加载 KPM
├── service.sh                   # 应用配置、HMA 开机同步、启动 inotify 监听
├── action.sh                    # 手动同步并输出状态
├── uninstall.sh                 # 停止监听、卸载 KPM、清理 /data/adb/kfgp
├── kfgp.kpm                     # KernelPatch 内核模块
├── bin/kfgpctl                  # 静态 ARM64 KPM 控制/批处理工具
├── bin/fgp_sync                 # 原生 HMA-OSS 编译器 + inotify 监听
├── scripts/sync.sh              # 配置解析 / runtime.conf 生成
├── scripts/kfgp_apply.awk       # runtime.conf → KPM 规则批处理
├── webroot/{index.html,app.js,style.css,hma_presets.js}
└── icon.png
```

## 安装方法

> 版本代码从 1 起算。若已安装版本代码更高的开发包，管理器可能判定为降级。请先备份配置。

1. 首个正式版本为 `v1.0.0`（versionCode 1）。发布后，[GitHub Releases](https://github.com/YuyuAww/fgetpriority/releases) 中对应的文件名为 `kfgp-module-v1.0.0.zip`。
2. 在 KernelPatch / FolkPatch / APatch / Magisk 管理器里选择“从本地安装模块”。
3. 重启手机（或加载 KPM 后手动执行 `/data/adb/modules/kfgp/service.sh`）。
4. 打开模块 WebUI；若使用 **HMA-OSS**，点击 **「一键读取本机 HMA-OSS」**（或导入 JSON），之后 Watcher 会实时保持规则同步。

## 配置文件说明

持久配置位于 `/data/adb/kfgp/config.conf`（自动创建，升级模块不会被覆盖），采用与上游兼容的格式：`enabled`、`mode`、`caller_mode`、`filter_sandbox`、`hide_pkg`/`allow_pkg`/`scope_pkg`/`exempt_pkg`、`prof_mode*`、`bind_pkg` 等。WebUI 会原子写入并立即应用。

- 配置/运行目录：`/data/adb/kfgp/`（`config.conf`、`runtime.conf`、同步状态、watch pid）
- 命令行：`/data/adb/modules/kfgp/bin/kfgpctl`（`load|unload|status|enable|rule|exempt|clear|batch|probe`）；`scripts/sync.sh`（`apply|status|hma-sync|watch-restart|...`）
- 旧的 `CALLER_PKGS` / `SYNC_INTERVAL` 配置已不再使用；新版编译器会自动读取 HMA-OSS 中全部作用域配置。

## 仓库目录结构

- `kpm/kfgp.c`：KPM 内核模块源码
- `kpm/kfgpctl.c`：静态 ARM64 控制工具源码
- `kpm/fgp_sync.cpp`：HMA-OSS 策略编译器与 inotify 监听
- `kpm/kpm.lds`：KPM 链接脚本
- `magisk/`：模块模板（脚本、WebUI、安装入口）
- `.github/workflows/build-kpm.yaml`：构建与发布工作流
- `build-local-zip.sh`：带完整性自检的本地打包脚本
- `changelog.md`：更新日志

## 已知限制（KPM 4.19）

- **隔离进程调用者归属（`90000..99999`）**：需要上游的 `system_server` Zygisk 桥接，KPM 当前没有该桥接，WebUI 中该选项仅保留配置兼容，不会生效。
- `require_seccomp` 与 `hide_cross_user` 仅保留配置兼容与状态展示；KPM 规则匹配基于调用者/目标 UID 对，不推断多用户 UID 偏移。
- `filter_sandbox` 已实现：沙盒调用者映射到宿主 AppID，隐藏目标同时叠加其沙盒目标 UID（`+10000`）。
- 规则容量上限为 8192 条调用者-目标对；超大放行名单可能触顶，WebUI 会显示同步失败。

## 致谢与许可

- 上游思路与 WebUI 设计：[Afefegeb/fgetpriority](https://github.com/Afefegeb/fgetpriority)、backslashxx
- KPM 加载与 Hook 框架：[bmax121/KernelPatch](https://github.com/bmax121/KernelPatch)、APatch / FolkPatch
- 本分支 KPM 适配、同步脚本与打包：YuyuAww
- 许可证：GPL-2.0
