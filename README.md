# noui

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

组件 Dashboard —— 用 noui 自身的组件系统把全部 82 个可独立展示的组件
（86 个目录项减去 root / window-ext / sprite / dock-grab 四个特殊项）按 6 类分组
渲染到一个可滚动窗口，点击组件会触发对应交互（按钮、复选框、开关、标签页、
分页、滑块、对话框、评分、折叠面板、轮播等）：

```sh
./run-dashboard.sh
```

- 滚轮（或 ↑↓ / PageUp/PageDown）：上下浏览；鼠标移动：命中组件高亮，按钮类显示小手指针
- `L`：循环切换 zh → ja → ko → en，标题/提示/分类标题实时刷新
- 点击：分派到组件交互函数；ESC：退出
- 82 个组件直接挂在滚动容器下用自然高度排列，6 个分类用标题行分隔
- 末尾「布局专题」用真实嵌套容器演示布局行为：`C-GRID` 网格、`C-DOCK` 停靠、
  `C-RESIZABLE` 固定视口、`C-SIZING` 尺寸约束、`C-STYLED` 样式容器、
  `L-H` 横向流、`L-GROW` 剩余空间分配、`C-SCROLL` 嵌套滚动，共 8 组
- 源码 `noui/dashboard.no` 由 `noui/tmp/gen_dashboard.py` 从
  `docs/src/data/components.json` 生成，改组件清单后重跑生成脚本即可。
  生成脚本按「先构造全部节点 → scroll 直接子一次挂完 → 各容器子各自成块挂完」
  的顺序挂载：`CHILD-IDX` 是全局扁平数组，同一父的直接子必须连续，中间插别的父的子会让布局错位。

## 国际化（中 / 日 / 韩 / 英）

框架层 `noui/src/i18n.no` 提供轻量字符串表：按 `(语言, key)` 注册译文，运行时切 locale，
查询顺序为「当前语言 → 回退语言 → key 本身」；语言代码直接用字符串比较，不依赖平台 API。

```no
# noui/src/i18n
i18n-default('zh')                       ; 同时作为初始语言与回退语言
i18n-set('zh', 'title', '标题')
i18n-set('ja', 'title', 'タイトル')
i18n-set('ko', 'title', '제목')
i18n-locale('ja')                        ; 运行时切换
print(i18n-t('title'))                   ; タイトル
```

`i18n-current()` / `i18n-index(cands)` 供 UI 做语言循环切换。Dashboard 已接入：按 `L` 键切换。

CJK 字形回退在两个渲染后端都已启用：`shim.c` 与 `gpu_shim.c` 打开主字体后，
自动把内置的中/日/韩/繁体字体挂成 SDL_ttf fallback（按字形补缺）。
默认表覆盖 macOS 的 Hiragino Sans GB / ヒラギノ角ゴシック / Apple SDGothicNeo / Songti，
以及 Linux 的 Noto Sans CJK 和 Windows 的雅黑 / 游ゴシック / malgun；路径不存在时静默跳过。
通过 `app-font-cands-add(path)` 追加的候选也会加入回退链。
注意 fallback 字体对象必须由 shim 持有到主字体关闭，提前 `TTF_CloseFont` 会让回退失效。

文档站 `docs/` 支持 `zh-Hans` / `en` / `ja` / `ko` 四种语言：导航栏、页脚、首页、组件画廊、
WASM 演示页均有本地化文案，`intro` / `installation` 两篇入门文档提供日文与韩文版；
组件 API 表格页跟随默认语言。

## 高 DPI / Retina 渲染

窗口创建带 `SDL_WINDOW_HIGH_PIXEL_DENSITY`：Retina 屏上逻辑尺寸 480×320 对应物理 960×640
后备缓冲，不再由系统放大 1x 画面。布局仍用逻辑坐标，`renderer` 每帧把 display scale
同步到 `SDL_SetRenderScale`；文字纹理按「字号 × DPI」渲染成物理像素，绘制时临时切回 1:1
原样贴纹理，避免二次放大发虚。窗口拖到不同缩放的显示器时自动重开字体，且用未乘 DPI
的基准字号计算，不会逐次累积放大。两个渲染后端（SDL_Render / SDL_GPU）一致。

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
