# noui — 用 Nolang 重写 GPUI 精神内核

本仓库是 noui 的**独立工作区**，由 [nobootstrap](https://github.com/lizongying/nobootstrap)
生成的骨架迁入完整实现而来（原位于 `nolang` 仓库根 `noui/`，2026-11-29 迁出）。

noui 是一个 GPUI 风格 UI 框架的可运行纵切面，用 Nolang 实现内核，C shim 摊平 SDL3
（底层 Metal/Vulkan），FFI 只传标量 / str。共 90 个实现阶段，151 个测试档。

## 文档站点

完整文档（安装、用法、86 个组件目录、WASM 演示）托管在 GitHub Pages：

**https://lizongying.github.io/noui/**

- `/docs/intro` — 简介与快速开始
- `/docs/installation` — 编译器 / SDL3 / shim 安装
- `/docs/usage` — 组件树与声明式视图用法
- `/docs/components/catalog` — 86 个组件 API 目录
- `/demo` — 浏览器内 WASM 组件渲染演示（[原理](https://lizongying.github.io/noui/docs/wasm)）

本地构建：

```sh
cd docs
bun install
./wasm/build.sh       # 需要 Zig 0.14+（已提交的 wasm 可直接用）
bun run build        # 产物 docs/build/
```

`.github/workflows/static.yml` 在 push 到 main 时重建 wasm 与站点并部署到 GitHub Pages。

## 结构

```
noui/
├── workspace.noml          # 工作区根定义，登记同名包 noui
├── noui/                   # 同名 Nolang 包
│   ├── main.no             # 入口
│   ├── package.noml        # 包清单（link-libs: SDL3 / TTF / shim）
│   ├── src/                # 内核 / 组件 / 声明式视图
│   │   └── shim/           # C shim（SDL_Render+TTF / SDL_GPU）
│   ├── tests/              # 全量测试档（151）
│   ├── scripts/run-noui-tests.sh  # 无头全量测试运行器
│   ├── build-shims.sh ccwrap.sh   # shim 构建 / clang 包装器
│   ├── README.md           # 完整阶段进度与验收记录（482KiB）
│   ├── ARCHITECTURE.md ARCHITECTURE-NOTES.md HISTORY.md NEXT.md
│   └── dist/               # 本地 shim 构建产物（gitignore）
├── .github/                # CI：setup-nolang action + 无头测试工作流
└── .agents/ scripts/       # AI agent 配置与软链同步脚本
```

## 快速开始

需要 Nolang 编译器（`no`）、SDL3 / SDL3_ttf、LLVM clang：

```sh
# 安装编译器（若尚无）
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh

# macOS 依赖
brew install llvm sdl3 sdl3_ttf

# 构建 C shim 并跑全量无头测试
cd noui
./build-shims.sh
./scripts/run-noui-tests.sh
```

编译器也可用 `NO=/path/to/no` 显式指定，否则从 PATH 查找（兼容旧布局：工作区父目录 `bin/no`）。

一键构建并运行窗口 demo：

```sh
./run.sh
```

## Agent 配置

`.agents/` 是唯一权威来源；其余工具目录通过软链接指向它：

```sh
sh scripts/sync-agents.sh        # 创建/修复软链接
sh scripts/sync-agents.sh --check # 只检查
make sync-agents                 # 从 nolang 仓库同步 skills/rules（保留本地独有文件，plans/specs 不动）
make sync-agents NO_LANG_BRANCH=dev  # 指定分支（默认 main）
make sync-agents SYNC_ARGS=--dry-run # 预览变更，不写目标文件
```

`make sync-agents` 的实现是 `scripts/sync-agents-remote.sh`，也可单独执行
（支持 `--repo` / `--branch` / `--agents-dir` / `--force` / `--dry-run` / `--prune`）。
默认在 `.agents/{skills,rules}` 存在未提交改动时拒绝覆盖；确认需要覆盖时使用
`make sync-agents SYNC_ARGS=--force`。`--prune` 只会清理上次同步记录、但上游已删除的文件。
