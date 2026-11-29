# Agent 指南 — noui

本文件面向 AI 编码代理：说明本工作区的结构与约定。动手前先按下面的路由读取
`.agents/skills/` 中对应 skill，再开始写代码。

> 本工作区由 [nobootstrap](https://github.com/lizongying/nobootstrap) 生成骨架，
> 2026-11-29 从 `nolang` 仓库根 `noui/` 迁入完整实现（88 阶段 GPUI 风格 UI 框架）。
> `.agents/` 是唯一权威来源；其余工具目录通过软链接指向它，不要直接修改链接里的内容。

## 1. 目录结构

| 路径 | 职责 |
| --- | --- |
| `workspace.noml` | 工作区根定义，登记同名包 `noui` |
| `noui/` | 同名 Nolang 包：`main.no` 入口、`src/`（内核/组件/声明式视图 + `shim/` C 层）、`tests/`（~150 档） |
| `noui/README.md` | **完整阶段进度与验收记录**（权威）；`ARCHITECTURE*.md` / `HISTORY.md` / `NEXT.md` 为架构与流水 |
| `.github/` | CI：`setup-nolang` action + 无头测试工作流 |
| `.agents/rules/` | 项目红线与通用规则 |
| `.agents/skills/` | 语言 / 编译器深度知识（按需加载） |
| `.agents/plans/` `.agents/specs/` | AI 实施计划与需求 / 技术规格落盘 |
| `scripts/sync-agents.sh` | 把 `.agents/` 同步到各工具目录（幂等） |

## 2. 常用命令

```sh
# 编译器：优先从 PATH 查找，可用 NO=<路径> 显式指定（兼容旧布局的父目录 bin/no）
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh

cd noui
./build-shims.sh                       # 构建 C shim（SDL_Render+TTF / SDL_GPU）
./scripts/run-noui-tests.sh            # 全量无头测试（dummy 视频/音频驱动 + 帧闸）
./scripts/run-noui-tests.sh tests/dv.no  # 只跑指定档
NO=... ./scripts/run-noui-tests.sh     # 显式指定编译器
./run.sh                               # 构建并运行窗口 demo
no fmt -w .                            # 格式化 .no / .noml（在 noui/ 内）

sh scripts/sync-agents.sh              # 重新同步 .agents 软链接（在仓库根）
```

macOS 依赖：`brew install llvm sdl3 sdl3_ttf`。CI 用 `setup-nolang` 下载编译器（自带 LLVM 后端）。

## 3. Agent Skills 路由

| skill | 何时用 |
| --- | --- |
| `nolang-app` | 写 / 改 `noui/**/*.no` 业务代码、std API、包 / workspace、FFI、并发 |
| `nolang-core` | 语言语义 / 语法 / std 签名查询，以及代码评审；由角色 skill 依赖 |
| `nolang-compiler` | 仅当本工作区同时维护 `no` 编译器源码（`src/**/*.go`）时加载 |

优先级：实测 > `AGENTS.md` > `.agents/rules/` > 角色 skill > `nolang-core`。
单次加载正文上限 1200 行：先看 `SKILL.md` 路由，再按需读取子模块，不要整目录硬读。

## 4. 约定

- `;` 是**行注释**，不是语句分隔符；每条语句独占一行。
- Nolang 切片写作 `[]T`，数组写作 `[N]T`。
- `no fmt` 是 `.no` 与 `.noml` 风格的唯一权威；4 空格缩进。
- 新增 `.no` 文件放在 `noui/src/`；入口保持在 `noui/main.no`。
