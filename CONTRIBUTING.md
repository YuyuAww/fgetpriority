# 分支沿革与贡献指南 / Fork history & contributing

[English README](README.md) · [中文说明](README_zh-CN.md) · [更新日志 / Changelog](changelog.md) · [GPL-2.0](LICENSE)

## 源码来源 / Provenance

本项目源自 [Afefegeb/fgetpriority](https://github.com/Afefegeb/fgetpriority)。最初的分叉点为 [a93fdc1](https://github.com/Afefegeb/fgetpriority/commit/a93fdc187b6959ceae9881704471155b2a9810f9)。整理后的 KPM 主线从上游 [6ddad2e](https://github.com/Afefegeb/fgetpriority/commit/6ddad2e756c3318bc3c66c5a73fcdfce6df0c5fd) 接续。上游提交保留原有作者和历史；本分支的版本号独立计算。

This project is based on Afefegeb/fgetpriority. The original fork point was `a93fdc1`; the curated KPM history starts directly after upstream `6ddad2e`. Upstream authorship and history are preserved. This branch has its own version sequence.

## 构建与发布 / Builds and releases

合并到 `master` 和直接推送到 `master` 都触发一次构建，包括仅改文档的提交。构建通过不等于发布。只有在 `master` 手动触发时才进入正式发布步骤，已有版本不覆盖。版本信息见 `magisk/module.prop`，正式发布时同步内核模块的版本声明、两份 README 与更新日志。

Each push to `master`, including a merged pull request or a documentation-only change, triggers a build. A green build is not a release. Publishing is limited to a manual run on `master`; existing releases are not replaced. Keep the version in `magisk/module.prop` aligned with the module declaration, both READMEs and the changelog.

## 提交约定 / Commits

- 每个提交只解决一个问题。把上游合并、格式调整和行为修改分开。 / Keep upstream merges, formatting and behavior changes separate.
- 标题用 `type(scope): 摘要`，例如 `docs(readme): 同步中英文目录`。 / Use a short, scoped subject.
- 中英文说明同步更新，保留上游署名和许可证。 / Update both READMEs together and preserve attribution and licensing.
- 开发提交描述改动，不加版本尾缀。仅正式版本节点使用 `release`。 / Keep version numbers out of development subjects. Reserve `release` for version milestones.

## 本地文档检查 / Local documentation checks

在仓库根目录运行以下命令。脚本只读本地文件，不联网，不构建模块。 / Run from the repository root. The check only reads local files and does not build the project.

```sh
python3 scripts/check_docs.py
git diff --check
git diff --cached --check
```

脚本比对两份 README 的版本引用、更新日志首个版本标题和 `magisk/module.prop`，并检查本文和两份 README 的相对文件链接。 / Checks the README version references and top changelog release against the version metadata, plus relative file links in this guide and both READMEs.
