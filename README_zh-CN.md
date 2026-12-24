# kfgp · getpriority UID 过滤模块（4.19 KernelPatch / FolkPatch · KPM 版）

> 本仓库基于上游 [fgetpriority](https://github.com/Afefegeb/fgetpriority)（作者 Afefegeb / backslashxx）的 UID 过滤思路，针对 **ARM64 Linux 4.19 + KernelPatch / APatch / FolkPatch（KPM 内核模块体系）** 重新实现为 **原生 KPM 内核模块 + Magisk/APatch 模块包（含标准安装脚本与 WebUI 管理界面）**。

## 为什么做这个模块

使用 HMA / HMA-OSS 隐藏应用时，HMA 只能对目标应用隐藏包名（PackageManager 查询不可见），但**被隐藏应用的后台进程仍在运行，其 UID 仍能通过 `getpriority` 系列优先级系统调用被探测到**。DuckDetector 等环境检测器通过比对“`getpriority` 能查到的任务 UID”与“包管理器可见的关联应用”，发现存在“有活跃进程 UID 却查不到对应包”的行为不一致，从而触发 `Dangerous Apps: Behavior mismatch observed` WARNING。

kfgp 在内核层补齐这一缺口：**只对配置的调用者应用（如 DuckDetector）隐藏目标隐藏包的 UID 查询**，当指定调用者通过 `getpriority(PRIO_USER, uid)`、`setpriority`、`ioprio_get` 探测被隐藏的活跃目标 UID 时返回 `-ESRCH`，与“该 UID 当前没有任何运行进程”的原生行为完全一致。

### 为什么本机使用 KPM 而不是 LKM（.ko）

- 内核版本为 4.19，官方 LKM 包仅提供 GKI（5.10～6.18）预编译模块。
- 本机内核 `CONFIG_KPROBES` 未开启（kprobe 兜底后端不可用），但存在 `CONFIG_MODVERSIONS` 与自定义 vendor 符号。
- 实测 KernelPatch / FolkPatch（folkpatch）内核对**普通 LKM（`.ko`）的装载路径会跳过 `mod->init` 执行**（表现为 `insmod` 返回 0、模块显示 Live 但初始化函数不运行），原生走 **KPM（`.kpm.init` / `.kpm.ctl0` / `.kpm.exit`）** 才能正常加载、控制与卸载。

## 主要特性

- **内核层精确过滤**：通过 KernelPatch 官方 `hook_wrap` 挂钩 `__arm64_sys_getpriority`、`__arm64_sys_setpriority`、`__arm64_sys_ioprio_get`。
- **多调用者独立规则**：支持同时给多个应用（如 DuckDetector、`com.maple.detect`）做过滤，**每个调用者只按它在 HMA-OSS 中各自的隐藏名单生成规则**，互不污染，也不影响其他正常应用。
- **自动同步后台进程**：只向规则表中添加“当前确有存活进程”的隐藏目标 UID（多出的规则无额外副作用）。后台守护进程按设定间隔（默认 15 秒）读取 HMA-OSS `config.json` 自动同步，隐藏应用重启换 UID 也能跟上。
- **开机自启模块包**：标准 Magisk / APatch 模块格式，自带 `META-INF/com/google/android/update-binary`、`updater-script`、`module.prop`、`post-fs-data.sh`、`service.sh`、`action.sh`、`uninstall.sh`。
- **内置 WebUI 管理界面**：无需敲命令，直接在管理器的模块 WebUI 里管理。
- **非持久 hook 安全设计**：KPM 本身不刷 boot、不改内核镜像文件；模块可随时通过管理器禁用/卸载，卸载脚本自动摘除全部 hook 并卸载 KPM。

## 模块包目录结构

```text
kfgp-module.zip
├── META-INF/
│   └── com/google/android/
│       ├── update-binary          # 标准安装入口脚本（自包含解压、权限、SELinux 处理）
│       └── updater-script         # #MAGISK 标识
├── customize.sh                   # 兼容支持 customize.sh 的标准安装器
├── module.prop                    # 模块描述文件（不含上游 updateJson，避免误更新到 GKI 版）
├── config.conf                    # 用户配置（调用者列表、同步间隔）
├── post-fs-data.sh                # 开机早期加载 kfgp.kpm（默认不开过滤）
├── service.sh                     # 启动后台守护进程（自动同步规则）
├── action.sh                      # 模块列表 Action 按钮：立即同步并打印状态
├── uninstall.sh                   # 卸载模块时清理守护进程并卸载 KPM
├── kfgp.kpm                       # 内核模块（由 CI 编译生成）
├── bin/
│   └── kfgpctl                    # 用户态控制与守护程序（静态链接 ARM64）
├── icon.png                       # WebUI 图标
└── webroot/
    └── index.html                 # WebUI 页面
```

## 安装方法

1. 到本仓库 GitHub Releases 下载 `kfgp-latest` 中的 **`kfgp-module.zip`**（或自行用 Actions 构建）。
2. 在支持 KernelPatch / KPM 的模块管理器（FolkPatch、APatch）模块界面选择“从本地安装模块”，选中该 zip。
3. 重启手机使开机自启链路完整生效（非重启场景也可手动执行模块的 `service.sh` 临时拉起）。
4. **前提条件**：已安装并启用 HMA-OSS（模块读取 `/data/misc/hide_my_applist_*/config.json` 中的隐藏配置；若未找到该文件则默认无隐藏目标，规则为空）。

## WebUI 使用方法

在模块管理器的模块列表找到 **kfgp getpriority UID Filter**，点卡片上的 WebUI / 网页图标打开管理页：

- **运行状态**：查看 KPM 加载状态、过滤总开关、当前规则数与命中次数、后台守护进程 PID。
- **过滤的调用者应用**：下拉框列出了已安装应用（也可手动输入包名），添加后点 **保存并重启守护**。每个应用按自己在 HMA 里的黑名单分别过滤。
- **同步与开关设置**：
  - 修改自动同步间隔（秒，最小 5 秒）。
  - **立即同步规则**：扫描前点一下立即刷新规则。
  - **开启/关闭过滤** / **临时停用过滤**：关闭时会生成模块目录下的 `disable_filter` 标记，防止后台守护自动把过滤重新打开；删除标记即恢复。

## 配置文件说明

路径：`/data/adb/modules/kfgp/config.conf`

```sh
# 空格分隔多个包名（或 UID），每个调用者对应自己在 HMA 中的隐藏规则
CALLER_PKGS="com.eltavine.duckdetector com.maple.detect"

# 自动同步周期（秒，最小 5）
SYNC_INTERVAL=15
```

改完后在管理器里点击模块的 **Action** 按钮，或在 WebUI 里点“保存并重启守护”即可生效。

## 命令行控制（root shell）

控制程序位于 `/data/adb/modules/kfgp/bin/kfgpctl`：

```sh
MOD=/data/adb/modules/kfgp

sh $MOD/service.sh                 # 按配置启动守护进程（加载 KPM + 周期同步）
sh $MOD/action.sh                  # 立即同步一次规则并显示状态

$MOD/bin/kfgpctl status            # 查看状态 JSON
$MOD/bin/kfgpctl sync 包名1 包名2   # 手动同步指定调用者的规则
$MOD/bin/kfgpctl enable 0          # 立即关闭过滤（若守护在跑，会被下轮同步重开；临时关闭请用 disable_filter 文件）
touch $MOD/disable_filter          # 临时停用过滤标记（守护保留运行但不改规则）
rm -f $MOD/disable_filter          # 解除临时停用标记
$MOD/bin/kfgpctl unload            # 卸载 KPM（卸载模块时会自动调用）
```

## 构建说明（GitHub Actions）

本仓库无需本地交叉编译环境，通过 `.github/workflows/build-kpm.yaml` 在 GitHub Actions 自动完成：

1. 安装 `aarch64-linux-gnu-gcc` 工具链并浅克隆 [KernelPatch](https://github.com/bmax121/KernelPatch) 头文件。
2. 使用 `-nostdinc -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables` 及链接脚本 `kpm/kpm.lds` 编译 KPM 为 `kfgp.kpm`（外部未定义符号仅允许 KernelPatch 官方导出的 `hook_wrap`、`hook_unwrap_remove`、`kallsyms_lookup_name`、`current_uid`、`printk`、`compat_copy_to_user`）。
3. 使用 Android NDK `aarch64-linux-android29-clang -static` 编译控制工具 `kfgpctl`。
4. 将 `magisk/` 目录模板（含安装入口脚本）与二进制打包成 `kfgp-module.zip`，发布到 Release tag `kfgp-latest`。

本地目录源码组织：

- `kpm/kfgp.c`：KPM 内核模块源码
- `kpm/kpm.lds`：KPM 链接脚本
- `kpm/kfgpctl.c`：用户态控制与守护程序源码（C 实现 JSON 解析读取 HMA 配置，无 Python 依赖）
- `magisk/`：模块打包模板（脚本、WebUI、安装入口）
- `.github/workflows/build-kpm.yaml`：构建与打包发布工作流

## 已知限制与注意事项

1. **仅针对黑名单模式的 HMA-OSS 配置**：自动同步逻辑解析 HMA-OSS `scope` 与 `templates` 中的黑名单列表（`useWhitelist=false`）。若某个应用在 HMA 中配置的是白名单模式，自动同步不会为其生成隐藏规则。
2. **调用者身份标识**：过滤基于调用者 UID（`current_uid()`）判断，root（UID 0）与目标自身查询不受影响。
3. **控制回传安全**：内核模块所有向用户态回传文本的接口均通过内核栈缓冲区配合 KernelPatch 官方 `compat_copy_to_user` 完成，切勿在回调中直接用 `snprintf` 写用户态指针（ARM64 PAN 保护会导致内核 panic 重启）。
4. **不支持普通 LKM 安装**：不要对模块目录下的文件执行普通 `insmod`。

## 致谢与许可

- 上游思路与策略设计：[Afefegeb/fgetpriority](https://github.com/Afefegeb/fgetpriority)、backslashxx
- KPM 加载与 Hook 框架：[bmax121/KernelPatch](https://github.com/bmax121/KernelPatch)、APatch / FolkPatch
- 本分支 KPM 适配、守护同步与 WebUI：YuyuAww
- 许可证：GPL-2.0（与上游及 KernelPatch 一致）
