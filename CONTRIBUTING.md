# CONTRIBUTING.md — noui 贡献指南

本文件面向参与 noui 开发的贡献者（人类与 AI agent）。noui 是一个 GPUI 风格 UI 框架的
可运行纵切面：内核用 Nolang 实现，C shim 摊平 SDL3（Metal / Vulkan），FFI 只传标量与 `str`。

> 权威性顺序：**实测 > `AGENTS.md` > `.agents/rules/` > 角色 skill > `nolang-core`**。
> AI agent 动手前先按 `AGENTS.md` 的路由读取 `.agents/skills/` 中对应 skill。

---

## 1. 环境准备

需要的工具：

| 工具 | 说明 |
| --- | --- |
| `no`（Nolang 编译器） | 版本由 `noui/package.noml` 的 `compiler.version` 锁定，当前 **v0.4.70** |
| SDL3 / SDL3_ttf | 图形与字体后端 |
| LLVM clang | 链接 shim |

```sh
# 安装编译器（若尚无）
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh

# macOS 依赖
brew install llvm sdl3 sdl3_ttf
```

**版本一致性警告**：PATH 里的 `no` 可能是更新的 dirty 版本（如 v0.4.78-dirty），与
`package.noml` 锁定的版本不同。不同版本的 `no fmt` 规则有差异（`()` 签名、import 提升、
hex 大小写等），在旧格式文件上跑新版 `fmt -w` 会造成大范围无关漂移。改动前先确认所用编译器
版本，格式化前后核对 diff 是否为本版本引入。

---

## 2. 目录结构速览

```
./
├── workspace.noml              # 工作区根定义，登记同名包 noui
├── noui/                       # 同名 Nolang 包
│   ├── main.no                 # 入口
│   ├── package.noml            # 包清单（link-libs / 编译器版本）
│   ├── ui.noml                 # 用 noml 描述的示例 UI tree
│   ├── ui.html                 # noml → HTML 产物
│   ├── ui-round.noml           # HTML → noml 往返产物
│   ├── src/                    # 内核 / 组件 / 声明式视图 / 生成产物 ui-gen.no
│   │   └── shim/               # C shim（SDL_Render+TTF / SDL_GPU）
│   ├── scripts/                # .no 工具（生成器 / 转换器 / 测试运行器）
│   ├── tests/                  # 151 个测试档
│   ├── build-shims.sh ccwrap.sh
│   └── README.md               # 完整阶段进度与验收记录（权威，体量大）
├── .agents/ scripts/            # AI agent 配置与软链同步
└── docs/                        # GitHub Pages 文档站
```

`.agents/` 是 agent 配置的唯一权威来源，其余工具目录通过软链接指向它，不要直接改软链里的内容。
改动 `.agents/` 后运行 `sh scripts/sync-agents.sh` 重新同步。

---

## 3. 构建与测试

在 `noui/` 包目录下：

```sh
./build-shims.sh                          # 构建 C shim 静态库（改过 shim/*.c 后必须重建）
./scripts/run-noui-tests.sh               # 全量无头测试（dummy 视频/音频 + 帧闸）
./scripts/run-noui-tests.sh tests/dv.no   # 只跑指定档
NO=/path/to/no ./scripts/run-noui-tests.sh  # 显式指定编译器，否则从 PATH 查找
```

窗口 demo：`./run.sh`（组件总览）、`./run-dashboard.sh`（组件 Dashboard）。

包目录内的 `no run` / `no build` 会因 `package.noml` 的 `link-libs` 去链接 shim，因此：
- 图形程序用 `no build -cc ./ccwrap.sh ...`；
- 纯文本工具（生成器、转换器）也需加 `-cc ./ccwrap.sh`，或改在包目录外运行。

---

## 4. noml UI tree 工作流

`.noml` 在本项目里是**配置格式**，没有运行时 parser。要用 noml 表达 UI tree，走 **codegen 路径**，
且生成器本身也必须用 Nolang 写（不引入 Python 等外部语言）。

### 4.1 写 `ui.noml`

单根 `root`，用 `children` 嵌套表达层级，parent 由生成器自动推导。节点字段：

| 字段 | 说明 |
| --- | --- |
| `kind` | 必填，见 `gen-ui.no` 的 kind-const 表（label / button / input / form / ...） |
| `key` | 必填，稳定整数；跨帧稳定，调和按 `(key, kind)` 复用组件对象 |
| `text` / `text2` / `color` / `value` / `value2` | 可选标量 |
| `flags` | on(默认) / sel / act / open / chk / disabled / off / overlay / tip |
| `lay` | `{ bits, gap, pad }`，bits = h / grow / end / center / h-grow / h-end / grow-end / 整数 |
| `size` | `{ w, h }` |
| `align` | left / center / right |
| `variant` | primary / secondary / ghost / danger |
| `act` | `{ id, payload }`，id = click / submit / set / toggle / ... 或整数 |
| `bind` | `{ slot, max }`，字符串状态槽下标 + 最大字符数 |
| `hover` | `{ slot }` 或直接整数 |
| `children` | 子节点数组（HTML 约定为节点最后一个字段） |

### 4.2 属性独立行约定（强制）

对象字段的**每个属性必须独立成行，即使只有一个属性也不写紧凑单行**：

```noml
act: {
  id: click
  payload: 100
}
lay: {
  bits: grow
}
```

不要写成 `act: { id: click payload: 100 }` 或 `lay: { bits: grow }`。

### 4.3 生成与验证

```sh
cd noui
no run -cc ./ccwrap.sh scripts/gen-ui.no          # ui.noml → src/ui-gen.no（ui-build()）
./scripts/run-noui-tests.sh tests/ui-gen.no       # 产物纯逻辑断言
```

每帧 `v = ui-gen.ui-build()`（内部 `dv-clear()`），再交给 `dv.dv-render`。
生成产物 `src/ui-gen.no` 应由生成器产出，不要手改。

---

## 5. noml ↔ HTML 双向转换

两个独立的 Nolang 文本工具：

```sh
cd noui
no run -cc ./ccwrap.sh scripts/noml2html.no ui.noml ui.html
no run -cc ./ccwrap.sh scripts/html2noml.no ui.html ui-round.noml
```

设计边界：
- 视觉内联 CSS 模拟 noui 深色主题，配色/尺寸取自 `no-scene.no` 的 `cs-theme-init` 与
  `CS-*` 常量（BG `#1E1E28`、ACCENT `#5AA0F2`、DANGER `#E05560`，`CS-PAD=12`、
  `CS-GAP=8`、`CS-LINE-H=24`、`CS-BTN-H=40`）。
- 每个节点输出一个带 `data-*` 的 `<div>`，字段真值存进 data 属性供无损还原；
  `html2noml` **只处理本工具生成的 HTML**，按缩进还原层级与字段。
- 验收：`ui.noml → ui.html → ui-round.noml → ui.html` 字节级稳定，还原产物经 `gen-ui.no`
  编译后与正式 `ui-gen.no` 等价。

注意：HTML 用 flex 模拟布局，noui 原生用定点 `dv-lay` 流式布局，两者只能做到配色与控件语义一致，
**不能像素级对齐排版**。

---

## 6. native 视觉对照 demo

`tests/main-ui-gen.no`：在 `dv-app` 框架下让 `dv-app-view()` 返回 `ui-gen.ui-build()`，
用于把同一棵 noml 树在 native 窗口里渲染，与 `ui.html` 对照。

```sh
cd noui
no build -cc ./ccwrap.sh -o /tmp/main-ui-gen tests/main-ui-gen.no
SDL_LIB=/opt/homebrew/opt/sdl3/lib TTF_LIB=/opt/homebrew/opt/sdl3_ttf/lib \
  DYLD_LIBRARY_PATH="$SDL_LIB:$TTF_LIB:$DYLD_LIBRARY_PATH" \
  SDL_VIDEO_WINDOW_POS="120,120" /tmp/main-ui-gen   # ESC / q 退出
```

macOS 抓 SDL/Metal 窗口：`screencapture -l<windowID>` 对 GPU 层常失败，
改用 `screencapture -x` 全屏 + `SDL_VIDEO_WINDOW_POS` 把窗口定位到空白区再裁剪。

---

## 7. 呈现层约定

改动绘制呈现时，**不要改 scene 坐标**——测试里大量断言钉死 `cs-scene-x/y`，改呈现坐标会大面积破坏断言。

### 文字垂直补偿

字体 em box 在 `CS-LINE-H`(24px) 行框内几何居中：

```
DY = (CS-LINE-H − line_h100) / 2
line_h100 = TTF_GetFontHeight / DPI-scale × 100
```

- `shim.c` / `gpu_shim.c` 各提供 `noui_font_line_h100()` / `noui_gpu_font_line_h100()`，无字体返回 0；
- `app.no` 的 `app-text-vdy()` 按后端分派算 `vdy`，`line_h100=0` 时回退 `400`（即 4.0px，DebugText 路径）；
- `app-draw-scene` 循环外算一次 `vdy`，CS-TEXT 分支 `tyf = yf + vdy`，GPU / TTF / DebugText 三条路径共用。

不要按字号硬编码补偿量：`fs = 16 × scale` 与纹理高度同比缩放，墨迹中心换算回逻辑像素后基本是常数，
真正变量是字体而非字号。

### 圆角

scene 层持久全局 `CS-RADIUS`（默认 `0`）控制：

- `cs-set-radius` / `cs-get-radius` 读写；
- `cs-emit-rect` 在 `radius > 0` 且 `min(w, ht) ≥ 2×radius` 时自动升级为 `CS-ROUND`；
- 尺寸门槛保护 1px 分隔线 / 聚焦描边不被画没；`cs-clear()` 不清该全局；
- `gen-ui.no` 产物在 `ui-build()` 开头设 `6px`（`cs-set-radius(600)`），与 HTML 的
  `border-radius:6px` 对称。

默认 `0` 时行为与旧版完全一致，既有测试零影响。

---

## 8. Nolang 编码约定

- `;` 是**行注释**，不是语句分隔符；每条语句独占一行。
- 切片写 `[]T`，数组写 `[N]T`。
- `no fmt` 是 `.no` / `.noml` 风格的唯一权威；4 空格缩进。
- 改完 `.no` / `.noml` 后：`no fmt -d <file>` 看 diff → 确认 diff 是预期、非版本漂移 →
  `no fmt -w <file>` 写入。**不要跳过 `-d` 直接 `-w`**。
- 对有历史格式漂移的文件（如 `src/app.no`），新版 `fmt -d` 会显示整文件漂移，此时**不要跑 `fmt -w`**，
  新代码按周围风格手写。
- 语言没有可用的 fn 值；回调走按名约定（见 `dv-app.no` 的 `dv-app-view` / `dv-app-reduce`
  / `dv-app-click`）。
- 新 `.no` 源码放 `noui/src/`，入口保持 `noui/main.no`。

### 常见踩坑速查

| 现象 | 原因 / 处理 |
| --- | --- |
| `s.len()` / `[]str.len()` 解包出 0 | 它们返回裸 `i64`，不是 option，别当 option 解 |
| `s.slice()` 解包异常 | 返回裸 `str` |
| `[]str[i]` / `[]str.pop()` 类型不符 | 返回 `?str`，必须解包（`pop()` 并非裸 str） |
| `with-len(1)` vec 索引赋给 `i64` 报错 | 读索引返回 `?i64`，要两步解包：`v = arr[0]: { ok -> it -> 0 }` |
| option payload 在数组/嵌套循环里反复持有 → malloc double-free | 改用 `[]str` 栈 + `pop()` 驱动 token 流，别在结构体字段/循环中持有 payload |
| 递归解析子节点覆盖父字段 | 进入 `children` 前先 emit 当前节点 |
| `expected []str, got module` | 变量名撞 std 模块名（如 `raw`），改名 |
| `split('"')` 属性错乱 | 按偶数位取属性名、奇数位取值；首属性名带 `<div` 前缀需清理 |
| 包目录内 `no run` 报 `noui-gpu-shim not found` | 加 `-cc ./ccwrap.sh` 或在包目录外运行 |

---

## 9. Git 纪律

工作区常被**多个并发 session** 同时编辑，以下规则无例外：

- **严禁**会丢弃或覆盖工作区/历史的 git 操作：`checkout`（含 `--` 还原文件与切分支）、
  `reset`（任意形式）、`restore`、`stash`（push/pop/drop/clear）、`clean`、`git add -A`，
  以及 `push --force`、强删远端 tag/branch。
- 需要比对/实验：用隔离 worktree（`git worktree add`）或临时目录复制，**不要在共享主树上 checkout/reset**。
- 看旧版内容用只读方式：`git show <rev>:<path>` 或 `git diff <rev> -- <path>`。
- 需要还原某个文件：先询问，确认无其他 session 在改，再由用户决定。
- **发版/提交必须在项目主工作目录 + 主分支 `main`**，且工作树干净、已 fetch 并与 `origin/main` 同步。
  严禁在临时 clone 或非主分支上 commit / tag / push / 触发 release。
- 不可逆步骤（`add` / `commit` / `tag` / `push`）**逐步确认后才执行**；只 stage 明确确认的路径。
- 发版后确认主目录 `main` 与 `origin/main` 一致（behind=0），并向协作者明确报告版本与状态。

---

## 10. 提交前检查清单

- [ ] 改动文件只含明确目标路径；未使用 `git add -A`
- [ ] 相关 package 测试通过；必要时 `go test -race -count=3` 零竞态
- [ ] 改过 shim 则已重建（`./build-shims.sh`），demo 可编译运行
- [ ] `.no` / `.noml` 已按当前锁定版本走 `fmt -d` → `fmt -w`；漂移文件未误格式化
- [ ] noml 对象属性全部独立成行（含单属性）
- [ ] 生成产物由生成器重新生成，未手改 `src/ui-gen.no`
- [ ] 视觉改动有截图/测试佐证，scene 坐标断言未被破坏
- [ ] 未执行任何被禁止的 git 操作
