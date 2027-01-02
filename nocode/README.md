# nocode —— 基于 noui 的 Zed 复刻（Nolang 原生）

`nocode` 是用 Nolang 在 `noui` UI 框架上从零实现的生产级代码编辑器，目标是对标
[Zed](https://github.com/zed-industries/zed) 的核心编辑体验。仓库根 `workspace.noml`
已登记本包；底层直接复用 `noui/` 的窗口、事件、场景与字体管线。

> 背景：`zed`（`/Users/lizongying/IdeaProjects/zed`）共 241 个 crate、1701 个 `.rs`、
> 约 169 万行，且 `gpui` 来自外部 git 依赖，本地无源码。初版验证 `norust` 直接转译
> `zed/crates/rope/src/point.rs` 仅产出骨架（大量 `R2NO-TODO`、coverage 不足），说明
> 「一键转译整个 zed」当前不现实。因此采用两手策略：
> 1. 以 `nocode` 手工重建 Zed 架构与交互（本包），作为生产实现主线；
> 2. 把转换过程中暴露的 Rust 形态 / 缺陷回补到 `norust`，作为转换能力验证场。

## 当前状态（第三十七阶段：nocode 二进制 6 平台交叉打包与 Release 集成，含 Windows ConPTY）

| 模块 | 职责 | 状态 |
| --- | --- | --- |
| `src/util.no` | 安全算术（溢出解包，`idiv` 避免与 std/math 重名）、UTF-8 码点/字节切片、路径、空白/制表符、split/concat 包装 | ✅ |
| `src/theme.no` | 调色板索引 `CT-*`/`CX-*` + 双主题色表（One Dark / One Light）与定点几何 `GE-*`（px×100）；`theme.th(idx)` 取当前主题颜色，`set-mode/toggle/set-by-name/name` 切换，`sem-color(type)` 映射 LSP 语义令牌类型到调色板索引，`term-color(v, def)` 把终端颜色编码（ANSI 16 色 / xterm-256 / 真彩）转成 `0xRRGGBBAA`（随主题取 ANSI 调色板）；`CT-SB-TRACK` / `CT-SB-THUMB` 滚动条轨道与滑块配色，`CT-SB-TRACK-HOVER` / `CT-SB-THUMB-HOVER` 悬停与拖拽高亮配色，`CT-GIT-ADD` / `CT-GIT-MOD` / `CT-GIT-DEL` 供 Git gutter 行级变更标记配色 | ✅ |
| `src/config.no` | 全局设置持久化：`$HOME/.config/nocode/config.json`（`std/json` + `std/fs`），保存主题名、最近文件列表（去重、最多 12 条）、彩虹括号开关（`rainbow` = `'1'`/`'0'`，默认开）与自动保存开关（`autosave` = `'1'`/`'0'`，默认关）；`load/save/toggle-theme/toggle-rainbow/toggle-autosave/add-recent/clear-recent/rainbow-enabled/autosave-enabled` | ✅ |
| `src/lspc.no` | LSP 客户端（复用 no 仓库的 `nolang-lsp` 常驻子进程）：`std/process` fork/pipe/dup2 启动 + `std/json` 构造/解析 JSON-RPC，后台线程读管道拆帧经 `chan[str]` 回主线程；300ms 防抖 `didChange`（请求前 `flush()` 立即同步）；诊断（行内下划线 + gutter 行号着色 + 状态栏计数，保留 `code` 供代码操作使用）、悬浮提示（F1）、跳转定义（F12 / Ctrl+Click）、语义补全（`textDocument/completion`）、重命名（`textDocument/rename`，去重 + 跳过越界范围）、格式化（`textDocument/formatting`）、文档符号（`textDocument/documentSymbol`）、占用高亮（`textDocument/documentHighlight`，光标停下 220ms 防抖自动请求）、引用（`textDocument/references`）、签名帮助（`textDocument/signatureHelp`，调用括号内 220ms 防抖自动请求 + 活动参数）、代码操作（`textDocument/codeAction`，携带当前行诊断的 `context.diagnostics`，应用 quickfix 编辑）、工作区符号（`workspace/symbol`）、折叠范围（`textDocument/foldingRange`）、语义令牌（`textDocument/semanticTokens/full`，delta 解码并按文档修订号校验）；对 `.no`/`.noml` 启用，找不到二进制自动降级；退出时兜底结束子进程；POSIX 走 fork/pipe/dup2，Windows 下 `start`/`shutdown` 用平台注解降级为不启动 LSP（编辑功能正常，LSP 诊断/补全等不可用） | ✅ |
| `src/buf.no` | 单文档缓冲区：**块级 rope 行存储**（第二十九阶段；块目标 `BUF-CH=128` 行、窗口容量 `BUF-BMAX=256` 行：行文本与块内相对偏移平铺在 `BUF-POOL` / `BUF-OFFP`，块元数据 `BUF-BS`（窗口起点）/`BUF-BN`（行数）/`BUF-BLEN`（总长），`BUF-FREE` 复用释放的窗口，`BUF-FWN` / `BUF-FWO` 为块行数 / 块总长的 Fenwick 前缀和，`BUF-NROWS` 总行数；同块编辑走 `blk-edit` 在窗口内就地替换行并重算尾部相对偏移 + Fenwick 点更新 O(log 块数)，跨块或结果超窗口走 `ch-replace`（块数不变时逐块就地 `blk-store`+点更新，块数变化才增删块、复用/释放窗口并 `fw-rebuild`），`ch-tidy` 合并小相邻块，`blk-free` 清残留行文本；`line-start` / `line-of` / `line-text` 由 Fenwick 定位块；只读结构访问 `block-count/block-rows/block-pool-start/block-len/pool-size` 供测试与诊断）、光标/选区、插入/删除、**选中下一个相同 / 全部相同**（`select-next-occurrence` / `select-all-occurrences`：无选区先以 `word-range-at` 选中当前词；有选区时按字面量向后找下一个匹配，选区为整词（`sel-whole`）时按 `find-lit` 卡词边界、非整词按字面量匹配；新出现成为主光标、其余按起点升序入光标集；全部相同收集全文不重叠出现（最多 200 个）并保持当前选区为主光标）、Undo/Redo（按键合并）、按词/行移动、查找、CRLF 保留；多行缩进/反缩进、行注释切换、自动缩进、跳转行、括号匹配、撤销历史快照打包/恢复；`revision()` 单调修订号（编辑与 reset 均递增，供 LSP / 高亮缓存判断真实变化）；**多光标**：额外光标/锚点数组（`cursor-count/cursor-pos/anchor-pos/extra-add/extra-clear`）、`add-cursor-above/below`（同列上下行，去重）、`set-column-sel(l0,c0,l1,c1)` 列（框）选择（按码点列，程序化调用用：每行同列选区/光标，短行夹取行尾，主光标在起点行）、全光标移动（左右上下）、多光标插入/退格/删除（从后往前应用、去重与重叠跳过、累积位移换算光标）、组撤销/重做（kind 带 64 位组标记，原始起点 + 位移复原）；**增量编辑描述**（`edit-line/edit-last/edit-delta`：`apply-range` 记录本次替换的新文档首行 / 末行 / 行数增量，`edit-group()` 在组编辑前把描述置为 -2、`reset` 置为 -1，供 hl / syntax 等缓存按脏行增量更新）；**行操作（第三十六阶段）**：`move-lines-op(delta)`（`Alt+↑/↓` 上/下移动选区覆盖的整行，光标与选区随行、边界 no-op、单次撤销）、`duplicate-lines-op(to-up)`（`Alt+Shift+↑/↓` 复制行到上/下方，选区多行整体复制，上方复制光标随原行下移、下方复制光标留在原行且在行尾后插入时随行首选区平移）、`delete-lines-op()`（`Ctrl+Shift+K` 删除选区覆盖的整行含换行，光标落到下一行行首 / 删至文末落上一行行尾 / 全删则空文档光标 0）、`toggle-block-comment(open, close)`（包住选区，无选区包当前行内容且保留缩进；已包裹则剥离，选区覆盖整段）；行操作只作用于主光标并清空额外光标 | ✅ |
| `src/hl.no` | 行级语法高亮：Nolang / Rust / JSON / Markdown / TOML，相邻同色合并；跨行状态（Rust 块注释 `/* */`、Markdown 围栏代码块、**Nolang `;;` 块注释与反引号原始字符串**，状态编码 0/1 Rust 块注释/2 Markdown 围栏/3 Nolang 块注释/4 Nolang 原始字符串，`hline-state` 纯状态转移 + `nolang-state`/`lex-nolang(line, st)` 保持状态与着色一致）按文档修订号缓存每行起始状态；**增量**：同一标签 / 语言、revision 恰 +1 且 `buf.edit-line()` 报告受影响首行 d 时，保留 0..d 行起始状态（`NC-HL-CST.truncate(d+1)`）只从 d 起按需重算，切标签 / 重载 / 组编辑 / reset 时整表作废；`comment-prefix(code)` 行注释前缀（Nolang `'; '` / Rust `'// '` / TOML `'# '`）、`block-comment(code)` 块注释定界符（Rust `/* */`、Markdown `<!-- -->`，其余返回空串） | ✅ |
| `src/brackets.no` | 语言感知的括号树（第三十四阶段）：按 `hl.lang-of` 语言跳过字符串与注释扫描全文括号——Nolang `;` 行注释 / `;;` 块注释（行尾仅空白的 `;;` 开启、行首仅空白的 `;;` 结束）/ `'`、`"` 字符串 / 反引号原始多行串，Rust `//`、`/* */`、双引号字符串、`'x'` 字符字面量（生命周期 `'a` 不当作字符串），JSON 与 TOML 字符串 / TOML `#` 注释；块注释与原始串跨行，普通字符串与行注释不跨行（与 `hl` 词法一致）；结果按 `(active, buf.revision, lang)` 缓存到平铺数组（码点偏移，与 `buf` 一致）：每括号一项 `BR-POS/BR-KIND/BR-PAIR/BR-DEPTH`（配对项索引 / 嵌套深度，未配对 -1），每行括号区间 `BR-LFIRST`、行起始有效深度 `BR-LDEPTH`；查询接口 `pair-at(off)`（光标处/前一处括号的配对，未配对或禁用返回 (-1,-1)）、`unmatched-at(off)`、`jump-target(off)`（配对目标位置，开↔闭）、`expand-select()`（无选区选中最内层包含光标的括号对，有选区扩展到严格包含选区的最小外层括号对，含括号，光标置末端）、`line-first/line-last/line-depth/item-*`（轻量读，调用前需 `ensure()`）；文档超过 `BR-MAXB`（2MB）禁用并回退 `buf.bracket-pair`；编辑后 revision 变化 / 切标签自动重建（逐行 `buf.line-text(i).to-bytes()` 字节扫描 + 状态机） | ✅ |
| `src/rx.no` | 纯 Nolang 轻量正则引擎：字面量/`.`/`* + ?`（含惰性）/`^ $`/字符类/转义/分组/`\|` 分支；每次调用独立编译（线程安全）、码点偏移、`rx-find`/`rx-find-back` | ✅ |
| `src/ws.no` | 工作区：根目录、懒展开文件树（目录优先排序）、多标签页快照切换、`move-tab(from, to)` 重排标签（并行数组同步搬移、活动标签随内容移动、不切换缓冲区）、打开/保存（未命名唯一命名）、文件树新建/重命名/删除并同步标签与展开状态；`reload-external(i, text)` 外部变更重载（夹取光标、清撤销与折叠）、`tree-sig` 根目录 + 已展开目录条目签名与 `check-tree-watch` 自动刷新、打开/保存/关闭/另存时同步 `watch` 基线；`sync-marks` 在 open / switch-to / new / close / reload-external / refresh-tree 后刷新当前文档的 git gutter 标记 | ✅ |
| `src/session.no` | 会话持久化：`$HOME/.config/nocode/sessions/<hash-root>` 保存打开标签、光标/锚点、活动标签；启动自动恢复（跳过已删除文件） | ✅ |
| `src/git.no` | git 状态与操作：按需 `git status --porcelain=v1 -uall` 解析，文件树显示 `U/M/D/R` 等状态标记（含 realpath 前缀映射）；另存结构化条目（相对路径 + index / worktree 两列状态：`entry-count/entry-path/entry-rel/index-code/worktree-code`）与当前分支名 `branch()`（`git branch --show-current`，detached 退回短哈希）；操作 `stage(rel)` / `unstage(rel)`（`git restore --staged`，未提交仓库无 HEAD 时退回 `git rm --cached`）/ `stage-all()` / `commit(msg)`，均返回 `(ok, 首行提示)` 供面板显示；**Git gutter 行级变更标记**（`refresh-marks(path)` 解析 `git diff -U0 --no-color HEAD -- <rel>` 的 hunk：纯新增 / 修改 / 删除点转为 0-based 标记 kind 1/2/3，`mark-count/mark-kind/mark-start/mark-end/mark-at(line)` 查询，`marks-path`/`marks-clear`；非仓库 / 无 HEAD / 未跟踪 / 空路径自动清空，`GIT-PROBED` 避免非仓库环境重复探测）；**diff 解析与 hunk 级补丁**（`diff-load(path, cached)` 运行 `git diff -U3 --no-color [--cached] -- <rel>`，解析为显示行 `GIT-D-KIND/TEXT/HUNK`（0 上下文 / 1 新增 / 2 删除 / 3 hunk 头 / 4 其它）与 hunk 元数据 `GIT-D-HH/HSTART`，保留文件头 `GIT-D-HEAD`；`diff-line-count/kind/text/hunk`、`diff-hunk-count/start/len`、`diff-file/rel/cached` 查询；`diff-apply(h, which)` 取单个 hunk 与文件头重组补丁经 stdin 交 `git apply --recount`：1 `--cached` 暂存 / 2 `--cached -R` 取消暂存 / 3 `-R` 丢弃工作区） | ✅ |
| `src/gitp.no` | Git 面板：居中浮层（`Ctrl+Shift+G` 或命令面板「Git 面板」切换），列出工作区未提交变更（绿色 index 状态列 / 橙色 worktree 状态列，未跟踪显示 `??`，选中行高亮）；`↑/↓` 或滚轮移动、`Enter`/点击打开文件（保留面板）、`s`/空格暂存或取消暂存当前文件（有工作区改动则 `git add`，否则取消暂存）、`a` 全部暂存、`c` 进入提交信息输入（`Enter` 提交 / `Esc` 取消，提交框带占位文字）、`r` 刷新、`Esc` 或点击面板外关闭；底部显示最近操作结果或快捷键提示；空列表区分「当前工作区不是 git 仓库」与「工作区干净，没有更改」；每次操作后 `ws.refresh-tree()` 同步文件树标记与 git 状态；**diff 预览（GP-MODE 2）**：`d` 打开选中条目的 diff（有工作区改动显示工作区 diff，仅已暂存改动显示已暂存 diff；未跟踪 / 无差异给状态提示），上下或滚轮切换 hunk、点击行选 hunk、`s` 暂存当前 hunk、`u` 取消暂存当前 hunk、`r` 丢弃当前 hunk 的工作区改动（连按两次确认，并重载已打开的编辑器标签）、`Esc` 返回列表；`diff-sel/diff-top/diff-open/diff-close/diff-move/diff-click-row/diff-stage/diff-unstage/diff-discard/diff-reload`，选中 hunk 的头行始终保持在可视区（`diff-keep-visible`） | ✅ |
| `src/watch.no` | 外部文件变更监听（轮询 + 内容比较，约 700ms 节流）：按路径记录基线（内容 / mtime / size / 缺失计数），`note` 由打开 / 保存更新、`forget` 关闭时移除；`check-tab(path, dirty)` 返回 0 无变化 / 1 干净可重载（`pending-text` 给新内容）/ 2 冲突（脏缓冲区不覆盖本地内容）/ 3 删除（连续两次缺失才报，容忍原子替换）；小文件即使元数据未变也做内容兜底比较（捕捉同秒同尺寸修改） | ✅ |
| `src/syntax.no` | 增量结构缓存（替代逐行扫描）：按 `buf.revision` 维护每行缩进宽度（tab=4）、是否空行、缩进块折叠终点（`indent-of` / `blank` / `fold-end-of`，`ensure` 惰性同步；不可折叠 / 越界返回 -1）；单遍用局部缩进栈正向回填终点（空行跳过不入栈）；增量更新利用 `buf.edit-line/edit-last/edit-delta`：行内编辑只重算受影响行，行数变化先把尾部按 delta 原地平移（插入倒序复制 / 删除正序复制）再重算受影响行，折叠终点从「d 之前尚未闭合的最外祖先块」h0 起重算；组编辑 / reset 全量重建（14 万行：全量 185ms，尾部行内编辑 0.15ms，顶部行内编辑 0.67ms） | ✅ |
| `src/fold.no` | 代码折叠：缩进块的折叠终点 / 缩进 / 空行来自 `syntax` 增量结构缓存（`fold-end` / `line-indent` / `is-blank` 均为 O(1) 查表，不再每次向下扫描），并合并 LSP `foldingRange`（花括号块，未缩进代码也可折叠）；`toggle`/`unfold-all`/`hidden`/`row-of-line`/`line-at-row` 视图映射，`ext-begin`/`ext-add`/`ext-clear` 外部范围接口 | ✅ |
| `src/term.no` | 底部终端面板：复用 `noterm-core` 的 `libnoterm_pty.a` / `libnoterm_vt.a`（静态库位于 `nocode/lib`）；首开懒启动用户 `$SHELL`（Windows 回退 `COMSPEC`）的 PTY + VT 屏幕（Windows 使用 noterm 的 ConPTY 实现），每帧非阻塞读取输出喂给 VT（最多 8 块）；`nt_screen_render` 的 ANSI 输出由本模块解析为「按行分段」的文本与样式（fg/bg/attr，含 SGR 16/256/真彩与粗体/斜体/下划线/反显等），供 `paint.no` 用 noui 文本管线绘制；支持 resize 同步、回滚滚动（默认 2000 行）、焦点/关闭/重启、进程退出提示；`feed` 可直接注入输出用于测试；`scroll-max`（tm-refresh 时探针式滚到顶再恢复，缓存回滚总行数）/`scroll-to(off)`（滚动条定位）；**多会话标签页**（最多 4 个）：活动会话仍用标量状态，非活动会话存槽位数组（`TM-T-*`）切换时保存/换入，`new-tab`/`switch-tab`/`next-tab`/`close-tab`/`tab-hit`/`tab-rect`/`plus-rect`/`tab-label`，关闭最后一个标签关闭面板，`shutdown` 释放全部会话；**标签拖拽重排**：`move-tab(from, to)`（先保存活动会话，再逐槽交换 `TM-T-*` 槽位数组并修正 `TM-ACTIVE`，活动会话标量不变）、`tab-drop-index(px, ex)`（过半个标签宽切槽位并夹取）、`tab-close-hit`（标签右端 `TM-TAB-CLOSE` 命中区）；**分屏**（最多 2 个 pane，每个 pane 绑定一个会话槽位）：`split(dir)`（1 左右 / 2 上下；分配新会话槽位并启动 shell，活动会话标量不变）、`unsplit`、`focus-pane(i)`、`pane-count/split-mode/pane-active/pane-slot/pane-pid/pane-of-slot`、`pane-rect(i, ex, ey, ew, eh)` / `split-rect`（文本区与分隔条几何，paint 与尺寸同步共用）、`pane-at`（命中 pane）、`sync-size(ew, eh, cw, lh)`（单 pane 沿用原公式；分屏时逐个 pane 换入槽位 `resize` 后存回再恢复活动）、`pane-begin(i)` / `pane-end()`（绘制前后临时换入 / 恢复槽位会话）；分屏时 `pump` 对每个 pane 的槽位读 PTY、喂 VT、重建缓存；**各 pane 滚动查询**：每槽位缓存回滚总行数 `TM-T-SMAX`（`tm-refresh` / `tm-save-active` 更新），`pane-sid(i)` / `pane-scroll-max(i)` / `pane-scroll-offset(i)` / `pane-rows(i)` 直接读取该 pane 槽位的 VT 屏幕，`pane-scroll-to(i, off)` 对非活动 pane 直接改其 VT 回滚偏移（不切换活动会话）；分屏下 `new-tab` 替换焦点 pane 槽位、`switch-tab` 命中另一 pane 的标签即切焦点、`close-tab` 先退出分屏、`move-tab` 暂禁用；标签栏占用 `TM-TAB-H`，文本区随之下移、网格行数公式 `(面板高 - 2700) / 行高` | ✅ |
| `src/view.no` | 视口：纵向/横向滚动、光标可见性、布局几何、折叠感知的行/坐标映射、标签/文件树命中（`tab-drop-index(px)` 拖拽落点：过半个标签宽切槽位并夹取）；**平滑滚动**（滚轮缓动）：`VW-ANIM-TARGET` 目标行、`scroll-smooth(delta)` 沿目标累加并夹取、`anim-step()` 每帧按差值 1/3（至少 1 行）收敛到目标并清空、`anim-cancel()` 在 `set-top/reset/scroll/center-line/ensure-visible/sb-drag` 等直接跳转时取消动画；**垂直滚动条**三套统一几何（`sb-*` 编辑器 / `tsb-*` 文件树 / `gsb-*` 终端，其中终端按 pane 参数化：`gsb-pane-visible/track/thumb/hit/grab/drag(i, ...)`，分屏时轨道贴合各 pane 文本区，旧 `gsb-*` 保留为焦点 pane 包装）：`sb-geom` 按「视口 / 总数」比例算滑块高度与位置（最小 `VW-SB-MIN`），`sb-rel-of` 由鼠标位置反算滚动位置，`hit`（0 无 / 1 轨道 / 2 滑块）、`grab`（点滑块取实际偏移，点轨道取滑块半高居中）、`drag`，`visible()` 仅在内容（或回滚历史）溢出时显示；**横向滚动条**：`hmax()`（全文档最长行像素宽，按 `buf.revision()` 缓存）、`text-avail()`（文本视口宽）、`hrange()`（可滚动范围）、`clamp-x()`、`hsb-visible/track/thumb/hit/grab/drag`（复用 `sb-geom/sb-rel-of`，轨道贴编辑器底缘） | ✅ |
| `src/find.no` | 查找 / 替换面板：大小写 / 正则 / 整词开关、匹配跳转、替换当前 / 全部 | ✅ |
| `src/complete.no` | 补全浮层：输入单词字符（前缀 ≥2）时立即用本地单词候选（光标附近 ±300 行前缀匹配，去重、最多 12 条），同时请求 LSP 语义补全；响应按前缀过滤后覆盖本地候选（带 detail，服务端返回全量候选由客户端过滤），↑↓ 选择、Tab/Enter 接受（统一替换前缀）、Esc 关闭、点击选中；文档修订号/标签变化自动收起 | ✅ |
| `src/menu.no` | 右键菜单：文件树（新建文件/新建文件夹/重命名/删除/刷新）与编辑器（复制/剪切/粘贴/全选） | ✅ |
| `src/palette.no` | 通用浮层：快速打开（Ctrl+P，含最近文件；空输入保持原顺序）、命令面板（Ctrl+Shift+P，54 条命令，含「工作区搜索」「工作区替换」「Git 面板」「Git 暂存全部」「Git 提交…」「选择下一个相同」「选择全部相同」「跳转到匹配括号」「扩展选择到外层括号」「切换彩虹括号」「切换块注释」「向上移动行」「向下移动行」「复制行到上方」「复制行到下方」「删除当前行」「切换自动保存」）、跳转行（Ctrl+G）、文档符号列表（本地顶格定义大纲，LSP 符号到达时覆盖）、引用列表（`相对路径:行:列`，回车/点击跨文件跳转）、代码操作列表（mode 6，选中即应用 quickfix）、工作区符号（mode 7，随输入重新请求 `workspace/symbol`）、未保存关闭确认框、文本输入提示框（新建/重命名/重命名符号；另存为已改走原生保存对话框，kind 4 保留为回退）；命令面板含「切换终端面板」「新建/关闭/下一个终端标签」「终端分屏：右 / 下」「关闭终端分屏」「下一个终端分屏」「添加光标到上方/下方」 | ✅ |
| `src/search.no` | 工作区文本搜索与替换：后台线程（`awy { th { ... } }` + `chan[str]`，代数 tag 丢弃过期结果），主线程每帧非阻塞 `pump()`，支持大小写/正则/整词选项，结果可点击/回车跳转；**替换**（第三十三阶段）：第二个输入框 `SR-REPL` 与焦点 `SR-FOCUS`（0 查询 / 1 替换），`replace-all()` 发送后台 `R` 请求，后台线程按同一过滤规则（隐藏目录 / `node_modules` / `target` / `dist` 跳过，单文件 <2MB）逐文件逐行匹配并写回（`line-replace`：字面量大小写/整词走 `rx-find`，正则走 `rx-find` 循环且替换文本按字面量处理、零宽匹配前进一步避免死循环，保留检测到的 LF/CRLF 行尾），完成后经 `X` 消息返回替换总数与改动文件列表；UI `pump()` 重载被改动且已打开的标签（`ws.reload-external` + `watch.note`，保持光标夹取、清脏）、设置 `take-info()` 提示文案并自动以当前查询重跑搜索刷新列表；替换进行中忽略新的搜索代数并禁止重入，`close()` 不中断后台替换 | ✅ |
| `src/inp.no` | 事件层：键鼠/文本/滚轮/双击/右键、快捷键、括号/引号自动配对与跳过、括号树导航（`Ctrl+M` 跳转到匹配括号 / `Ctrl+Shift+M` 扩展选择到外层括号，命令面板「跳转到匹配括号」「扩展选择到外层括号」「切换彩虹括号」，`goto-matching-bracket` / `expand-bracket-selection`；无可跳转/可扩展时 toast 提示）、行操作（第三十六阶段：`Alt+↑/↓` 移动行、`Alt+Shift+↑/↓` 复制行、`Ctrl+Shift+K` 删除行、`Ctrl+Shift+/` 按语言切换块注释——Rust `/* */` / Markdown `<!-- -->`、其余语言 toast「当前语言不支持块注释」；`block-comment-now`）、自动保存节流（`auto-save-tick` 每帧 tick 调用，开关开启且存在脏标签且距上次保存 ≥ `AUTOSAVE-INTERVAL` 1000ms 时 `autosave-save-all` 逐个 `ws.switch-to` + `save-active` 保存所有有路径的脏标签并切回原活动标签，未命名标签跳过；`autosave-last-set` 供测试）、查找预填（`open-find` 有单行 ≤200 字符选区时把选区文本写入查找框，多行/过长保持原查询）、关闭脏标签确认、浮层/搜索/查找/菜单/提示框路由、gutter 折叠点击、toast、IME 区域、窗口标题同步；LSP 操作入口（F1 悬停 / F2 重命名 / F12 定义 / Shift+F12 引用 / Ctrl+. 代码操作 / Shift+Alt+F 格式化 / 下一条诊断）、`goto-loc` 跨文件定位、每帧同步 LSP 折叠范围到 `fold`；原生对话框（`open-file-dialog` / `open-folder-dialog` / `save-as-dialog`，`INP-DLG[0]`：1 打开文件 / 2 打开文件夹 / 3 另存为，`dialog-pump` 异步取结果；另存结果交 `save-to-path(path)` 写盘、清脏、切标签路径并刷新树，空路径 / 目录路径忽略）；终端面板入口（`` Ctrl+` `` 切换/聚焦、`Ctrl+Shift+` 新建标签、标签栏点击切换/「+」新建、命令面板新建/关闭/下一个标签、`key-term` 把按键映射为转义序列并转发 PTY、面板内滚轮与 Shift+PgUp/PgDn 回滚、点击面板聚焦/点击编辑器失焦、按布局同步网格尺寸、文本输入转发）；滚动条拖拽（`INP-SB[0]`：1 编辑器纵向 / 2 文件树 / 3 终端 / 4 编辑器横向，`INP-SB-GRAB[0]` 抓取偏移，`INP-SB-PANE[0]` 终端滚动条所属 pane（`mouse-down` 逐 pane 命中、切焦点后拖拽），`mouse-down` 先于光标/树命中判定（横向滚动条横跨 gutter，先于 gutter 命中判定），`mouse-move` 分派到 `view.sb-drag/tsb-drag/gsb-drag/hsb-drag`，抬起清零）；多光标入口（`Ctrl+Alt+↑/↓` 添加光标、`Alt+左键拖拽` 列（框）选择并实时更新矩形选区、Esc 先清额外光标再收选区、命令面板命令；拖拽状态 `INP-DRAG[0]`：1 普通 / 2 列选，`INP-CS-L[0]` 为锚点行、`INP-CS-X[0]` 为锚点相对文本起点的显示像素 x（`INP-CS-C[0]` 保留锚点码点列），`apply-col-sel(l0,x0,l1,x1)` 对每行独立用 `view.col-at` 按像素求列并 `buf.set-all-cursors`，带制表符 / 宽字符 / 比例字体的各行在同一像素列上保持矩形对齐）；标签拖拽重排（`mouse-down` 点标签即切换并记 `INP-TAB-DRAG[0]`，`mouse-move` 按 `view.tab-drop-index(px)` 实时 `ws.move-tab` 并更新拖拽下标，抬起清零）；`sync-term-size` 改为调用 `term.sync-size(view.ge-editor-w(), th, cw, theme.GE-LINE-H)`（分屏自动逐个 pane 同步）；终端标签交互（标签右端「×」命中 `term.tab-close-hit` 关闭该标签、点标签切换并记 `INP-TT-DRAG[0]`，`mouse-move` 按 `term.tab-drop-index(px, ex)` 实时 `term.move-tab`，抬起清零；点击 pane 文本区按 `term.pane-at` 切 `term.focus-pane`）；分屏命令 `split-term(dir)` / `close-term-split()` / `next-term-pane()`（面板未开先打开、之后同步尺寸并 pump）；搜索面板入口（`Ctrl+Shift+F` / `Ctrl+Shift+H` / 命令面板「工作区搜索」「工作区替换」；`key-search`：Esc 关闭、Tab 切换查询/替换焦点、退格按焦点路由、上下移动、回车在查询框打开结果或在替换框触发全部替换；鼠标点击输入框切换焦点、点选项 chip、点结果跳转；`tick` 取 `search.take-info()` 弹替换完成 toast）；`tick` 驱动 `watch-pump`（外部变更自动重载 / 冲突 toast / 文件树刷新）、`lspc` 折叠 / 语义令牌同步、`term.pump()`、`view.anim-step()` 平滑滚动推进与各面板刷新；滚动条悬停状态 `INP-SB-HOT / INP-SB-HOT-PANE / INP-SB-HOT-PART`（`mouse-down` / `mouse-move` 调 `update-sb-hover` 逐终端 pane → 文件树 → 横向 → 编辑器纵向命中），`sb-hot-state(kind, pane)` 返回（轨道高亮, 滑块高亮），拖拽中的滚动条始终保持高亮；滚轮事件改为 `view.scroll-smooth(d)`（终端聚焦时仍即时滚回滚）；Git 面板路由（`key-down`/`mouse-down`/文本/滚轮在搜索面板之后处理）：`Ctrl+Shift+G` 切换面板（`Ctrl+G` 仍为跳转行），命令面板 `git-panel` / `git-stage-all` / `git-commit`；`key-gitp` 列表模式支持上下/Enter/`s`/空格/`a`/`c`/`r`/`d`/Esc，提交输入模式支持字符输入、退格、Enter 提交、Esc 取消，diff 模式支持上下/`s`/`u`/`r`/Esc；列表模式点击行选中并打开文件、diff 模式点击行选中其所属 hunk、点击面板外关闭；滚轮在列表模式移动选中、在 diff 模式切换 hunk | ✅ |
| `src/paint.no` | 场景绘制：标题栏、标签栏、文件树（含 git 标记与展开箭头）、行号 gutter（折叠 `-/ +`、诊断着色）、当前行、占用高亮背景、选区（主选区 + 额外光标选区）、高亮文字、语义令牌叠加着色（LSP `semanticTokens`）、光标（主光标 + 额外光标竖条）、语言感知括号匹配下划线（`brackets.pair-at`）、未配对括号红色下划线（`brackets.unmatched-at`）、彩虹括号（按嵌套深度三色循环重绘括号字符：黄 / 紫 / 青，未配对红；可经 `config.rainbow-enabled()` 关闭）、诊断下划线、查找/搜索面板（查询 + 替换双输入框、选项 chip、焦点底色）、补全浮层（含候选 detail）、LSP 悬浮浮层、LSP 签名帮助浮层、终端面板（顶部标签栏：活动/非活动底色 + 强调下划线 + 每标签右端「×」关闭按钮 + 拖拽中标签顶部强调条 + 「+」按钮；按 `term.pane-count()` 逐 pane 绘制文本（`pane-begin/pane-rect`，活动 pane 才显示光标块）与分屏分隔条（`split-rect`，`CT-BORDER`）；按分段样式绘制文本、背景色/反显、裁剪；每个 pane 各自的滚动条；`sb-draw` / `sb-draw-h` 接收轨道/滑块高亮标志，命中或拖拽时用悬停配色绘制）、编辑器 / 文件树滚动条（`sb-draw` 轨道 + 滑块）、编辑器横向滚动条（`sb-draw-h` 轨道 + 滑块）、拖拽中的标签顶部强调条、浮层、确认框、提示框、右键菜单、Git 面板（标题行 `Git` + 右侧分支与「N 处更改」+ 分隔线、变更列表状态列与选中高亮、diff 预览按显示行绘制（新增绿 / 删除红 / hunk 头青 / 上下文暗色，选中 hunk 整段圆角高亮，头部显示相对路径与暂存状态，底部提交输入框 / 状态提示 / 快捷键提示随视图切换））、状态栏（含 LSP 状态、多光标计数、git 分支名与「N 处更改」）、toast、git gutter 标记（gutter 最左端 3px 竖条：新增绿 / 修改黄 / 删除红短条，随主题取色） | ✅ |
| `src/frame.no` | 按帧脏标记与场景指纹：`mark()`（子系统状态变化标脏）/ `mark-input()`（输入事件：脏 + 强制上屏）；`gate(wf, hf)` 主循环门控 —— 脏、窗口尺寸变化，或到达保活周期（`FR-KEEPALIVE = 60` 轮）才返回需要重绘，否则跳过 `paint` 与 `app-frame`（空闲不空转）；`scene-hash()` 用 32 位 FNV-1a 混合每条场景指令的 kind / 位置 / 尺寸 / 颜色 / 文本字节 / 圆角 / 投影 / 纹理 id / 旋转翻转 / 裁剪矩形（顺序与条数也入指纹），`should-present(force)` 与上次上屏指纹相同且非强制时跳过上屏，`mark-presented(h)` 记录已上屏指纹；`reset-state()` 供测试重置门控状态 | ✅ |
| `main.no` | 入口：参数解析（文件或目录）、字体候选（等宽优先）、SDL dummy 无头限帧、会话加载/保存、事件循环（每轮 `app-sync-window-size` → `frame.gate` → 需要才 `paint` + `should-present` 决定 `app-frame`，`NC-DRAWN` 统计实际上屏次数，退出打印 `bye NC-FRAMES=… DRAWN=…`）、IME 输入区 | ✅ |

已实现的编辑能力：
- 打开单个文件 / 以目录为工作区启动；点击文件树打开（目录展开/收起）、标签切换/关闭（`x`）、**标签按住左右拖动实时重排**（活动标签随内容移动，单击不换位，关闭按钮仍优先）、脏标记 `●` 与标题 `*` 同步、`Ctrl+S` 保存、`Ctrl+Shift+S` 另存为（弹出原生保存对话框 `SDL_ShowSaveFileDialog`，默认位置为当前标签路径、未命名时用工作区根目录；结果经 `save-to-path` 写盘、清脏、切换标签路径并刷新树；未命名 `Ctrl+S` 仍自动命名为 `untitled*.txt`）、启动时恢复上次会话。
- 编辑：输入、回车换行、退格/删除（含选区删除）、Tab 插入 4 空格、方向键/Home/End/PageUp/PageDown（Shift 扩选）、`Ctrl+←/→` 按词移动、双击选词、鼠标拖拽选区、点击空白定位文末、滚轮纵向滚动、长行横向自动滚动。
- 剪贴板：`Ctrl+C/X/V`，全选 `Ctrl+A`，撤销 `Ctrl+Z` / 重做 `Ctrl+Shift+Z` / `Ctrl+Y`。
- 查找：`Ctrl+F` 打开（有单行选区时自动预填为查找词）、`Ctrl+H` 聚焦替换、Enter/Shift+Enter 下一个/上一个、Tab 切换输入框、`Aa` 大小写、`.*` 正则、`ab` 整词、替换当前/全部；正则与整词由内置 `rx.no` 执行（支持分组、惰性量词、`^ $`）。
- 编辑增强：回车自动缩进；`(`/`[`/`{`/`"`/`'`/`` ` `` 自动配对与闭括号跳过；选区 Tab/Shift+Tab 多行缩进/反缩进；`Ctrl+/` 按语言切换行注释；`Ctrl+Shift+/` 按语言切换块注释（Rust `/* */`、Markdown `<!-- -->`，选区/当前行，已包裹则剥离）；行操作：`Alt+↑/↓` 以选区行为单位上下移动、`Alt+Shift+↑/↓` 复制行到上/下方、`Ctrl+Shift+K` 删除当前行（均单次撤销，命令面板「向上移动行」「向下移动行」「复制行到上方」「复制行到下方」「删除当前行」「切换块注释」）；语言感知括号树：括号匹配下划线（跨行、跳过字符串与注释中的括号，未配对括号红色下划线）、彩虹括号（按嵌套深度黄 / 紫 / 青三色循环重绘括号字符，命令面板「切换彩虹括号」开关并持久化到设置）、`Ctrl+M` 跳转到匹配括号、`Ctrl+Shift+M` 扩展选择到外层括号（连续按逐级扩展，无可扩展时保留选区并 toast）；缩进块代码折叠（gutter `-`/`+` 点击切换，命令面板 `fold` / `unfold-all`）；缩进参考线（每 4 列一条，仅缩进内部）；单词补全浮层（见 `complete.no`）。
- 浮层：`Ctrl+P` 快速打开（模糊子序列评分，最近打开的文件优先列出并与工作区扫描去重；空输入保持原顺序）；`Ctrl+Shift+P` 命令面板（共 54 条：保存/新建/关闭/刷新树/查找/替换/工作区搜索/工作区替换/注释/块注释/向上移动行/向下移动行/复制行到上方/复制行到下方/删除当前行/切换自动保存/跳转到匹配括号/扩展选择到外层括号/切换彩虹括号/全选/添加光标到上/下方/选择下一个相同/选择全部相同/撤销/重做/折叠/展开全部/另存为/切换主题/打开文件/打开文件夹/LSP 各项/下一条诊断/切换终端面板/新建/关闭/下一个终端标签/终端分屏：右/下/关闭终端分屏/下一个终端分屏/Git 面板/Git 暂存全部/Git 提交…等）；`Ctrl+G` 跳转行；文档符号面板（先显示本地大纲，LSP `documentSymbol` 响应到达后覆盖，回车/点击跳转，可输入筛选）；引用面板（`Shift+F12` 或命令面板「LSP 查找引用」，列出定义与引用，回车/点击跨文件跳转）；代码操作面板（`Ctrl+.` 或命令面板「LSP 代码操作」，列出光标所在行的 quickfix，例如溢出诊断给出的 `#{overflow=wrap|clamp0|min|max|saturate}`，回车/点击应用）；工作区符号面板（命令面板「工作区符号」，输入即请求 `workspace/symbol`，列出 `名称 相对路径:行:列` 并可跳转）。
- 主题与设置：命令面板「切换主题」在 One Dark / One Light 间切换并立即落盘；命令面板「切换自动保存」开关自动保存（默认关，落盘 `autosave` 字段）：开启后每帧 tick 检查，存在脏标签且距上次保存 ≥1s 时保存所有有磁盘路径的脏标签并切回原活动标签（未命名标签跳过），保存后清脏；设置存于 `$HOME/.config/nocode/config.json`（主题 + 最近文件 + 彩虹括号开关 + 自动保存开关），启动时自动加载、退出时保存。
- 原生文件对话框：`Ctrl+O` 打开文件（系统对话框，异步结果下一帧取）、`Ctrl+Shift+O` 打开文件夹并切换工作区根目录（命令面板「打开文件…」「打开文件夹…」同效）。
- LSP（复用 `nolang-lsp`）：对 `.no`/`.noml` 打开文档实时同步（防抖 300ms `didChange`，悬停/定义/补全/重命名/格式化请求前 `flush()` 立即同步），错误/警告以行内下划线、gutter 行号着色（红=error、橙=warning/hint）与状态栏 `LSP nE mW` / `LSP ✓` / `LSP …` 展示；`F1` 请求悬浮信息（浮层跟随光标、`Esc`/点击/编辑自动收起）；`F12` 或 `Ctrl+Click` 跳转定义（可跨文件）；语义补全（输入时随本地候选一起请求，服务端全量候选按前缀过滤、展示 detail，Tab/Enter 接受）；`F2` 重命名符号（预填光标处单词，回车应用服务端返回的多处编辑，重复/越界范围自动跳过）；`Shift+Alt+F` 或命令面板「LSP 格式化文档」调用服务端格式化（复用 `no fmt` 语义，整文档替换可撤销）；命令面板「下一条诊断」按当前行跳到下一条诊断并 toast 消息；占用高亮（光标停在符号上自动请求 `documentHighlight`，以背景色标出同符号在本文档中的其它出现位置）；`Shift+F12` 或命令面板「LSP 查找引用」列出引用并跳转；调用括号内自动弹出签名帮助（标出当前活动参数，离开或 `Esc` 收起）；`Ctrl+.` 或命令面板「LSP 代码操作」拉取 `textDocument/codeAction` 并应用 quickfix（同一文档内可撤销）；命令面板「工作区符号」按输入实时搜索 `workspace/symbol` 并跳转；文档同步后自动请求 `semanticTokens/full` 并在词法高亮之上叠加语义着色（函数 / 方法 / 类型 / 结构体 / 参数 / 变量 / 属性 / 常量等类别映射到主题色，按文档修订号失效重取）；同步 `foldingRange` 并把手括号折叠范围合并进本地缩进折叠（未缩进代码也可折叠）。二进制查找：`$NOLANG_LSP` → PATH `nolang-lsp` → `no` 邻接的 `lsp` / `vscode-nolang/server/lsp` → `../no/vscode-nolang/server/lsp`；找不到时静默降级。
- 关闭脏标签弹出确认框：保存 / 不保存 / 取消。
- 文件树右键菜单：新建文件、新建文件夹、重命名、删除、刷新文件树（删除走确认框）；编辑器右键菜单：复制/剪切/粘贴/全选。
- git 状态：文件树每行右侧显示 git 状态标记（未跟踪 `U`、修改 `M`、删除 `D`、重命名/新增等）；状态栏显示当前分支名与未提交更改数；`Ctrl+Shift+G` 或命令面板「Git 面板」打开 Git 面板（`↑/↓`/滚轮选择、`Enter`/点击打开文件、`s`/空格暂存或取消暂存当前文件、`a` 全部暂存、`c` 输入提交信息后 `Enter` 提交、`r` 刷新、`Esc` 或点击面板外关闭）；在列表中按 `d` 打开所选文件的 diff 预览（新增行绿 / 删除行红 / hunk 头青，头部显示相对路径与暂存状态），上下键或滚轮切换 hunk、点击行选中 hunk，`s` 只暂存当前 hunk、`u` 取消暂存当前 hunk、`r` 丢弃当前 hunk 的工作区改动（按两次确认，同时重载已打开的编辑器标签），`Esc` 返回列表；命令面板另有「Git 暂存全部」「Git 提交…」。编辑器 gutter 最左端显示行级变更标记（相对 HEAD：新增绿竖条 / 修改黄竖条 / 删除红短条），打开 / 切换标签 / 保存 / 刷新文件树 / 外部重载后自动刷新。
- 后台搜索与替换：`Ctrl+Shift+F` 打开工作区搜索面板，后台线程遍历工作区（跳过隐藏目录、`node_modules`/`target`/`dist`，单文件 <2MB，最多 500 条），支持大小写 / 正则 / 整词选项；结果面板支持上下选择、回车/点击跳转。面板分查询 / 替换两个输入框（`Tab` 在两框间切换焦点，点击输入框或替换框切换，`Ctrl+Shift+H` 或命令面板「工作区替换」直接聚焦替换框），在替换框按 `Enter` 或命令面板触发替换全部：后台线程按当前查询与选项逐文件替换并写回磁盘（字面量 / 正则 / 整词 / 大小写敏感，正则替换文本按字面量不展开反向引用，保留 LF/CRLF 行尾，空替换文本即删除匹配，不区分大小写时按小写副本匹配），完成后自动重载已打开的受影响标签（更新基线并清脏）、toast「已替换 N 处（M 个文件）」或「没有可替换的匹配」，并用当前查询重新刷新结果列表；替换进行中状态区显示「替换中…」。
- 撤销栈随标签切换保存与恢复；会话恢复保留各标签光标/锚点与活动标签。
- 语法高亮按扩展名选择（`.no/.noml`、`.rs`、`.json`、`.md`、`.toml`），支持非等宽回退；Rust 块注释、Markdown 围栏代码块、Nolang `;;` 块注释（`;;` 后仅空白开启、行内 `;;` 后仅空白结束）与反引号原始字符串（`` ` `` 后仅空白开启、行首仅空白后单个 `` ` `` 结束）跨行正确着色，原始字符串结束反引号后同一行的代码继续按 Nolang 高亮。
- 终端面板（复用 `noterm-core`）：`` Ctrl+` `` 打开/关闭底部面板（约占编辑器 1/3，最小 6 行），首次打开启动 `$SHELL`；每帧非阻塞读 PTY 并喂 VT，ANSI/SGR（16 色、xterm-256、真彩、粗体/斜体/下划线/反显）解析为分段后绘制；键盘输入转向 PTY（方向键/Home/End/PgUp/PgDn/Del/Tab/Esc/Ctrl+字母 映射为转义序列或控制字节，普通文本直通）；鼠标点击面板聚焦、点击编辑器失焦；面板内滚轮与 `Shift+PgUp/PgDn` 回滚历史，输入自动回底；关闭面板保留会话，进程退出时显示提示；终端标签页：顶部标签栏点击切换、点「+」或 `Ctrl+Shift+` 或命令面板新建（最多 4 个，每个标签独立 PTY + VT 屏幕与回滚历史），命令面板关闭当前标签（最后一个则关闭面板）、切换下一个标签，标签切换保持各会话独立内容与状态；标签栏支持按住左右拖拽实时重排（活动标签随内容移动）与点右端「×」关闭指定标签；支持终端分屏（命令面板「终端分屏：右 / 下」把面板切成左右或上下两个 pane，各 pane 独立 PTY + VT 会话与回滚，点击 pane 文本区切焦点、点另一 pane 的标签也切焦点，分屏下每个 pane 有独立滚动条（仅自身有回滚历史时显示，点击/拖拽只滚该 pane），`关闭终端分屏` 恢复单 pane 且另一会话保留为标签，分屏下新建标签替换焦点 pane 的槽位、关闭当前标签退出分屏）。
- 滚动条：编辑器右侧、文件树右侧、终端面板右侧各有一条垂直滚动条（仅内容 / 回滚历史溢出时显示）；点击轨道跳转到对应位置（以滑块半高居中），按住滑块拖拽实时滚动；编辑器与文件树随光标 / 滚轮 / 折叠同步，终端随回滚偏移同步；编辑器底部另有一条横向滚动条（仅最长行超出文本视口时显示），点击轨道 / 拖拽滑块修改水平偏移，与 `ensure-visible()` 自动横向滚动双向同步；所有滚动条悬停时轨道与滑块高亮（拖拽中保持高亮）；编辑器滚轮滚动带缓动动画（目标累积、逐帧收敛，直接跳转自动取消）。
- 多光标：`Ctrl+Alt+↑/↓` 在当前光标所在列的上/下一行添加光标（去重、可重复叠加）；所有光标同时键入、退格、删除、换行、选区替换，方向键同时移动所有光标；一次撤销/重做回退整组多光标编辑；`Esc` 先清除额外光标（再按收起选区）；点击编辑器或切换文档自动清空额外光标；状态栏显示「光标 N」；`Alt+左键拖拽` 框选矩形列区域（每行同列放置光标与选区，短行夹到行尾），松开后可继续输入/删除/撤销整组。
- 选中相同文本：`Ctrl+D` 选中光标处单词并再次按下逐个追加下一个整词出现（新出现成为主光标，其余保留为额外光标；选区为整词时卡词边界，非整词按字面量匹配；到文末停止不回绕）；`Ctrl+Shift+D` 一次选中全部整词出现（最多 200 个，当前选区保持为主光标）；两者均支持多光标同时替换与整组撤销，命令面板另有「选择下一个相同」「选择全部相同」。
- 外部文件变更监听：每 ~700ms 轮询已打开标签的磁盘文件（内容 + mtime + size，小文件做全文比较）；缓冲区干净时自动重载（保持光标位置夹取、清空该标签撤销历史与折叠，toast 提示）；本地有未保存改动时只提示冲突、不覆盖；文件被删除提示一次并保留缓冲区，重新出现按外部修改重载；文件树根目录 / 已展开目录的条目变化自动刷新（含 git 状态）；打开 / 保存 / 另存为同步基线，自身写入不会触发外部变更。
- 按帧脏标记重绘（`frame.no`）：主循环不再每轮无条件 `paint` + `app-frame` —— 只有输入事件（`inp.handle` 调 `frame.mark-input()`）、子系统轮询有变化（终端输出刷新、LSP 响应处理、后台搜索结果到达、外部文件监听重载、对话框结果、平滑滚动动画推进、toast 出现与到期消失、窗口尺寸变化）才标脏重绘；空闲时跳过整帧绘制与上屏（每 60 轮 ≈ 0.48s 保活强制重绘一次兜底）。重绘后按场景指纹比对：与上次上屏场景完全相同且非强制时跳过 `app-frame`（无视觉变化的重复提交不上屏）。
- 行存储（内部）：块级 rope + Fenwick 前缀和（`buf.no`）—— 块内编辑不再移动整张行数组，也不平移后续块的起始偏移；只在块数变化时才增删块与重建前缀和。10 万行 / 459 万码点基准（改造前 → 改造后，同机同脚本）：拆行/合并 228→17µs（~13×）、整行删+恢复 242→16µs（~15×）、文档头插+删 214→40µs（~5.4×）、跨块粘贴 8 行并撤销 570→18µs（~32×）、行内单字符编辑 11→10µs（持平）、`reset` 61→53ms；查询 0.08µs（`line-start`）/0.14µs（`line-of`）/0.3µs（`line-text`）；`text()` 9.2→26.5ms（整篇拼接多了一次分块收集）。
- 增量结构缓存（内部，`syntax.no` + `hl.no`）：编辑后不再整篇重建 —— 缩进 / 空行 / 折叠终点按 `buf` 报告的受影响行范围增量更新（`fold.fold-end` 查表 100k 次聚合 0.25ms，旧式逐行取文本扫描 10k 次 96ms ≈ 9.6µs/次；14 万行文档尾部行内编辑后 `syntax.ensure()` 0.15ms、顶部 0.67ms，对全量 185ms），跨行高亮状态保留编辑行之前的起始状态、只从编辑行起重算（14 万行编辑尾部后 `hl.state-at` <1µs，旧式从第 0 行逐行推到目标行 21.6ms）。
- 无头运行：`NOUI_MAX_FRAMES=N` 限帧自退出；字体优先 macOS Menlo（等宽）；退出输出 `bye NC-FRAMES=N DRAWN=M`（M 为实际上屏帧数，空闲时远小于 N）。

## 运行与测试

```sh
cd /Users/lizongying/IdeaProjects/noui

# 全量无头回归（scripts/run-nocode-tests.sh：26 个测试并行，判定退出码 + 日志必须
# 有独立一行 FAILS=0；JOBS=4 指定并行度、RUN_TIMEOUT=300 单测墙钟、NO=/path/to/no
# 指定编译器，脚本自带 dummy 视频/音频驱动并支持只跑指定文件）
JOBS=4 ./nocode/scripts/run-nocode-tests.sh
./nocode/scripts/run-nocode-tests.sh nocode/tests/test-buf.no
# 等价的顶层 Makefile 目标（根目录）：make nocode-test / nocode-build / nocode-run /
# nocode-headless（NO=/path/to/no 可覆盖编译器）

# 6 平台二进制交叉打包（darwin-arm64 原生、darwin-amd64 Apple clang + 源码静态库、
# linux-amd64 / linux-arm64 / windows-amd64 / windows-arm64 用 zig 交叉；产物
# nocode/dist/nocode-<target>-<ver>[.exe]）。
# 需要 clang/cmake/zig 与 noterm 源码（NOTERM_DIR，默认 ../noterm；CI 临时 clone）；
# SDL3/SDL_ttf/zlib 源码优先复用 noui/dist/.cross 缓存，否则下载到 nocode/dist/.cross。
# Windows 目标：noterm 以 zig 编 ConPTY/Win32 静态库，SDL3/SDL_ttf 用官方 mingw/VC
# 预编译包，产物附带 SDL3-windows-<arch>.dll 与 SDL3_ttf-windows-<arch>.dll（运行时与
# exe 放同目录）；Windows 上 LSP 暂降级不启动，编辑与终端（ConPTY）可用。
./nocode/scripts/build-cross.sh 0.1.26 all
./nocode/scripts/build-cross.sh 0.1.26 linux-amd64        # 单平台
./nocode/scripts/build-cross.sh 0.1.26 windows-amd64      # windows-amd64 / windows-arm64
# 顶层 Makefile 目标：make nocode-package VER=0.1.26

# 图形窗口运行（可传文件或目录）
no run -cc ./noui/ccwrap.sh nocode
no run -cc ./noui/ccwrap.sh nocode nocode/main.no

# 无头 60 帧冒烟
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy NOUI_MAX_FRAMES=60 \
  no run -cc ./noui/ccwrap.sh nocode nocode/main.no

# 单元与集成测试（均输出 FAILS=0）
no run -cc ./noui/ccwrap.sh nocode/tests/test-util.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-frame.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-buf.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-hl.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-config.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-lsp.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-complete.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-rx.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-edit.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-search.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-ops.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-session.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-git.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-gitp.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-fold.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-ui.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-term.no
no run -cc ./noui/ccwrap.sh nocode/tests/test-watch.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-multi.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-scroll.no
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  no run -cc ./noui/ccwrap.sh nocode/tests/test-tabs.no
```

测试 `test-lines.no` 覆盖行操作、块注释、自动保存与查找预填（84 条断言：上/下移动行与光标跟随、首行/末行边界 no-op、多行选区整体移动与选区跟随、单次撤销/重做；复制行到下方/上方、光标去向、多行选区复制、跨行首选区平移；删除中间/末行/首行、多行选区、唯一行清空；块注释包裹与剥离、缩进保留、多行选区、片段原位剥离；`Alt+↑/↓` `Alt+Shift+↑/↓` `Ctrl+Shift+K` 快捷键、`Ctrl+Shift+/` 在 Rust/Markdown/Nolang 的行为与 toast；`run-command` 行命令与面板注册、自动保存默认关/开关/保存当前与后台脏标签/恢复活动标签/节流/未命名跳过、查找框预填单行选区与多行忽略、替换模式聚焦）。`test-edit.no` 命令面板断言更新为 54 条 / wrap 索引 53；`test-config.no` 追加自动保存默认关 / 切换 / 落盘 / 恢复断言）。测试 `test-brackets.no` 覆盖语言感知括号树与结构导航（88 条断言：Nolang 基本配对 / 跨行 / 嵌套深度 / 每行项区间、字符串与行注释中的括号忽略、`;;` 块注释与反引号原始多行串忽略、Rust 生命周期 `'a` 不吞括号 / `'x'` 字符字面量 / `//` 与 `/* */` 注释忽略、JSON 与 TOML 字符串 / 注释忽略、未配对开括号与闭括号报告、编辑后按 revision 自动重建、切标签相同文本按不同语言解析（Rust 注释隐藏括号 vs TOML 括号有效）、超限文档（>2MB）禁用并回退 `buf.bracket-pair`、paint 彩虹括号三色及关闭 / 恢复、匹配对下划线与未配对红色下划线、`Ctrl+M` 跳转（开↔闭 / 无括号 toast）、`Ctrl+Shift+M` 扩展选区与停止提示、命令面板 3 条新命令与 `run-command` 执行、`toggle-rainbow` 落盘。`test-edit.no` 命令面板断言随新命令更新为 47 条 / wrap 索引 46；`test-config.no` 追加彩虹括号默认开 / 切换 / 落盘 / 恢复断言）。测试 `test-frame.no` 覆盖按帧脏标记与场景指纹（66 条断言：`reset-state`/`take`/`mark`/`mark-input` 的脏与强制语义、`gate` 首帧 / 空闲跳过 / 尺寸变化 / 保活周期 / 保活间隔无多余重绘、场景指纹确定性及对 rect 的 x/y/w/h/颜色、text 内容/颜色/位置、顺序、条数、圆角半径、投影 dy、图片 id、旋转角度/翻转、裁剪矩形有无与变化、空场景的敏感性、真实 `paint.paint()` 后 `should-present` 首绘 / 同场景跳过 / 强制上屏 / 编辑后指纹变化、输入事件标脏 + 强制上屏、`tick` 平滑滚动推进标脏且收敛后安静、toast 出现与到期消失标脏、主循环门控集成（首轮渲染 / 空闲轮跳过 / 按键后本轮渲染并上屏）；`test-term.no` 追加终端刷新标脏断言（158 条），`test-search.no` 追加后台结果到达标脏断言（现共 62 条断言：后台搜索 / 选项 / 打开结果 / 面板绘制与点击命中，第三十三阶段追加替换输入框与焦点切换（点击 / Tab / 输入路由 / 退格）、字面量不区分大小写替换与已打开标签重载、计数与提示、结果刷新、空查询拒绝、整词替换（Enter 触发）、正则替换、大小写敏感、空替换删除、替换文本包含匹配本身不死循环、无匹配提示）。`test-multi.no` 覆盖多光标与列（框）选择（61 条断言：Ctrl+D 选中词 / 逐个追加整词出现并跳过 `foobar` 内的 `foo` / 文末停止、Ctrl+Shift+D 全部相同（保持主光标与额外光标升序）、非整词选区按字面量匹配、跨行匹配、空行行首不产生选区、多光标替换与撤销、命令面板入口；含显示列对齐：宽字符行与 ASCII 行同像素 x 落到各自字符边界、末端夹取行尾与对齐替换 / 撤销、制表符行与普通行不同列选取）；`test-term.no` 覆盖终端 PTY/VT、ANSI 解析、布局焦点输入、多会话标签页、标签拖拽重排（正向/反向/活动下标跟踪/内容保留/非法移动）与关闭按钮、分屏（左右/上下几何、独立会话与内容隔离、点击切焦点、分隔条绘制、焦点循环、新建/关闭标签与拖拽重排在分屏下的行为）、分屏下每个 pane 独立滚动条（互不影响的历史长度、左右/上下轨道几何、可见性与命中、点击与拖拽只滚所属 pane、非活动 pane 直接滚动、绘制条数、按 pane 的悬停高亮）（158 条断言）；`test-scroll.no` 覆盖编辑器纵向 / 编辑器横向 / 文件树 / 终端四处滚动条的几何、命中、点击、拖拽、夹取与绘制，以及悬停高亮（滑块/轨道/移开/拖拽中、横向滚动条悬停状态、绘制配色）与平滑滚动（目标累加与夹取、逐帧收敛、直接跳转取消、滚轮事件 + `tick` 推进）（104 条断言）；`test-tabs.no` 覆盖 `ws.move-tab` 重排 / 活动索引跟踪 / 内容保留 / 落点几何 / 鼠标拖拽 / 强调条绘制 / 单击与关闭按钮（39 条断言）；`test-ui.no` 覆盖工作区/树/标签/浮层/确认框与另存写盘（`save-to-path` 建文件、写入缓冲区内容、清脏、切换标签路径、空路径与目录路径忽略、无待处理对话框）（58 条断言）。`test-gitp.no` 覆盖 Git 面板（71 条断言：结构化条目与两列状态、分支名、暂存 / 取消暂存 / 未跟踪转 `A` 再回退 / 全部暂存、空提交信息拒绝、提交信息输入与退格、提交后清空变更并写入 git log、空工作区绘制、键鼠交互（上下移动、`s` 暂存、`c`/Esc 提交输入、点击行打开文件、点击面板外关闭、`Ctrl+Shift+G` 与 `Ctrl+G` 互不干扰）、命令面板三条 Git 命令与执行、状态栏分支/更改数绘制）。`test-gitgutter.no` 覆盖 Git gutter 行级变更标记（31 条断言：干净文件无标记、marks-path 跟随活动文件、单行修改、插入 2 行 + 删除 1 行的标记范围与 mark-at、2 行合并为 1 行时补删除点、未跟踪文件无标记、暂存新文件全体新增、切标签恢复标记、paint 绘制修改/删除/新增竖条（深色与浅色主题取色不同）、非仓库 / 无 HEAD / 空路径清空）。`test-gitdiff.no` 覆盖 Git diff 预览与 hunk 级操作（71 条断言：两 hunk 未暂存 diff 解析（hunk 数、首行 hunk 头、上下文 / 删除 / 新增 kind、行所属 hunk、hunk 起止与长度覆盖全部显示行）、`d` 键进入 diff 视图与首 hunk 选中、绘制（`+` 行绿 / `-` 行红 / 头部「a.txt · 未暂存」）、上下键切换 hunk、点击 hunk 行选中、`s` 仅暂存当前 hunk（cached diff 只含该 hunk、工作区保留全部编辑）、连续暂存后 diff 清空退回列表、已暂存视图 `u` 取消暂存当前 hunk、首次 `r` 仅提示确认再次 `r` 才丢弃工作区 hunk 且保留已暂存 hunk、丢弃后已打开标签同步重载、未跟踪文件与干净工作区不进入 diff、空路径 / 非仓库 / 无 hunk 拒绝、`Esc` 返回列表）。`test-buf.no` 覆盖缓冲区基础编辑、撤销/重做、多光标与**块级 rope 行存储**（100 条断言：1000 行初始互逆校验、块边界 127/128 行插换行与块首插入、跨块删除、单行快速路径连续输入、400 行粘贴跨块重切、逐行 `line-start`/`line-of` 互逆与字符数一致、撤销到底还原全文；第二十九阶段追加 17 条：1000 行切 8 块、`chk-blocks` 结构不变量（块行数在 (0,256]、窗口在池内、块总长 > 0、块行数和 == 行数、块总长和 == 码点数+1）、块边界删换行合并、跨多块大删除、120 步随机混合编辑对照参考串（覆盖就地编辑、跨块、超窗口分裂、块合并、窗口复用）、清空为单个空行与从空行恢复）。`test-hl.no` 覆盖各语言词法高亮与跨行状态（61 条断言：Nolang `;;` 块注释开闭/续行/行内 `;;` 不误判、反引号原始字符串开闭/空行保状态/结束行后续代码继续高亮/单行反引号保留、`state-at` 缓存逐行状态验证，另含 Rust 块注释、Markdown 围栏与既有词法断言）。`test-syntax.no` 覆盖增量结构缓存与增量高亮状态（71 条断言：缩进 / 空行 / 折叠终点基本与嵌套空行夹层、`fold.fold-end` 与缓存一致、行内编辑 / 祖先缩进变化 / 插入行 / 删除行 / 尾部删除后与独立参考实现逐行比对一致、undo/redo 组编辑走全量仍一致、120 步随机混合编辑（行首缩进 / 拆行 / 删行 / 行内插入 / 整行替换）全程与参考实现一致、空文档与单行边界、`hl.state-at` 在尾行 / 块注释结束行 / 首行 / 反引号原始字符串结束行编辑后的增量状态正确性）。

终端面板依赖 `nocode/lib/libnoterm_pty.a` / `libnoterm_vt.a`（由 `noterm-core/src/pty.c`、`vt.c` 编译）与
`ccwrap.sh` 注入的 `-L nocode/lib`。重新生成：

```sh
clang -O2 -std=c11 -c ../noterm/noterm-core/src/vt.c -o /tmp/vt.o && ar rcs nocode/lib/libnoterm_vt.a /tmp/vt.o
clang -O2 -std=c11 -c ../noterm/noterm-core/src/pty.c -o /tmp/pty.o && ar rcs nocode/lib/libnoterm_pty.a /tmp/pty.o
```

## noui 平台层增强（已落地）

- `noui/src/plat/sdl.no`：`noui-text-width` 通过 `#{c}` FFI 调 `TTF_GetStringSize` 不渲染测宽；
- `noui/src/plat/sdl.no`：`noui-text-width`（物理像素测宽 → 定点 ×100，处理 DPI scale；第二十七阶段加**直接映射宽度缓存**：1024 桶、键 = text + 字体指针 + 缩放×1000、`TW-GEN` 换代在图体重开/关闭时整表失效）；
- `noui/src/plat/sdl.no`：**文字纹理缓存升级**（第二十七阶段）：容量 256→1024 条，新增开放寻址哈希索引（2048 槽、FNV-1a、`TC-HOME` 记录起始桶，删除用线性探测后移，无墓碑），命中 O(1)；窗口关闭按槽位清除、字体重开清整表；`noui-text-cache-count()` 语义不变；
- `noui/src/app.no`：`app-text-width(text)`（软件后端直接测宽；GPU 后端复用文字纹理尺寸）；
- 平台层已完成向 Nolang 原生 SDL/TTF FFI 迁移（另一并行开发线），其中等价的
  `ttf-text-width` 保留在同一语义位置，`app-text-width` 调用链不变。

## 已知限制 / 编译器问题记录（v0.4.97）

> 可独立运行的最小复现集中在仓库根 `compiler-issues/`（含 `README.md` 索引与验证版本）。

1. **跨模块全局名共享命名空间**：模块级大写全局若与其他模块同名会串类型。
   约定：全局统一带模块前缀（`BUF-*` / `WS-*` / `VW-*` / `FN-*` / `INP-*` / `NC-*` 等）。
2. **字符串 `?str` 解包**：对函数内参数拼接 `a - b` 做 `{ ok -> ... }` 解包可能取到
   非 ok 分支；直接 `out = a - b` 赋值声明稳定。
3. **局部拼接串 split**：直接对局部拼接结果 `split('\n')` 后按选项取值可能拿到 nil，统一走
   `util.split` / `util.split-lines` 函数参数包装。
4. **跨模块函数名与 std 重名**：`util.div` 会在部分调用路径被 mangle 成 `util.div__i64`
   而报 unknown callee（与 `std/math.div` 重名）；已统一改名 `util.idiv` 规避。
   另：`no fmt` 会剪掉未被直接引用的 `# 模块` 导入（`test-buf.no` 曾因此回退）。
5. **FFI 指针返回值**（编译器 MIR 回归，已在 `no/src/mir/cabi.go` 修复）：
   `ffiTypeInfo` 归一化后的 `"ptr"`/`"pptr"`/`"ppptr"` 未回环识别，导致二次归一化时
   退化为 i64 并生成 `ptrtoint i64 %call`，在 `noui/src/plat/gpu.no` 的 `gpu-surf-wh`
   (`_memcpy(...)`) 处触发 LLVM 校验失败；补回三个 case 后通过。
6. **FFI `bool` 参数**（编译器 MIR 回归，已在 `no/src/mir/codegen.go` 修复）：
   Nolang bool 是 `i1`，传给 C ABI 的 `i32`/`bool` 参数时误用 `trunc i1 to i32`
   （非法 IR）；改为 `zext i1 to i32`（`noui/src/plat/native.no` 的对话框 `allow-many bool` 触发）。
7. 行存储为块级 rope（第二十九阶段）：块内编辑为 O(块行数 ≤ 256 + log 块数)，无整行 memmove、无后续块平移；仅块数变化（跨块大删/大粘贴导致块数增减）时才有 O(块数) 的元数据数组搬移与 Fenwick 重建；`text()` 整篇拼接因按块收集行数组比旧全量行数组略慢（10 万行 9.2→26.5ms）；池按窗口容量预分配（每块最多 256 槽，块 128 行时约一半槽位为空，10 万行约 5MB 文本槽）；`reset` 仍为线性重建（10 万行约 53ms）。第二十四阶段的分块索引基准（3 轮交替中位数：中部连续编辑 636×、行尾 38×、拆行 59×、整行删除 49×）作为上一代基线保留对照。撤销历史快照按标签打包为字符串保存。
8. 文件打开/打开文件夹/另存为均已接 `noui` 原生对话框（`app-open-file` / `app-open-folder` / `app-save-file` 异步回调；另存为经 `native.dialog-save-file` 调用 `SDL_ShowSaveFileDialog`，过滤器为 All files）；文本输入提示框 kind 4 保留为回退路径；多光标已支持（键盘逐行添加 + `Alt+拖拽` 列选择/框选，按显示像素列对齐，支持制表符与宽字符）。终端面板已可用并支持多会话标签页（最多 4 个）、标签拖拽重排与「×」关闭按钮，以及左右 / 上下双 pane 分屏（分屏时标签拖拽重排暂禁用，每个 pane 各有独立滚动条与回滚历史）；编辑器有纵横两条滚动条、文件树 / 终端有垂直滚动条（终端分屏时逐 pane 独立），均有悬停/拖拽高亮；编辑器纵向滚轮带缓动动画（约 1/3 收敛），终端 / 文件树滚轮与横向滚动仍为即时。
9. 模块级标量全局在箭头分支内赋值后，跨函数读回可能仍是初始值（`inp.no` 的 `INP-DRAG` 实测如此，导致拖拽状态丢失）；需要在多个函数间持久化的小状态统一改用 `[0]` 数组形式。
10. LSP 已接 `nolang-lsp` 的诊断 / 悬浮 / 跳转定义 / 语义补全 / 重命名 / 格式化 / 文档符号 / 占用高亮 / 引用 / 签名帮助 / 代码操作 / 工作区符号 / 语义令牌 / 折叠范围（上一阶段同步修复了 `no/src/lsp`：`documentSymbol` 只返回本文档符号并去重、highlight/references 去重、`signatureHelp` 支持调用参数内定位与活动参数，并重建 `no/vscode-nolang/server/lsp`）；代码操作为服务端已提供的 quickfix（溢出注解 / 诊断修复建议），工作区符号只覆盖服务端已打开 / 已索引的文档，语义令牌目前只对 `.no`/`.noml` 生效、分类来自服务端 AST（未识别标识符保持词法配色），折叠范围为服务端花括号匹配与本地缩进合并；`nolang-lsp` 首次解析文档较慢（数秒，取决于机器），解析完成前补全/重命名/签名可能返回旧的或空结果，界面照常可用。
11. 编译器兼容（2027-01-01 起 `no` 更严格）：局部变量名不得与编译器 std 短名表重名（`stdsig_gen.go` 约 170 个短名，含 `raw`(`fs/raw`)/`line`/`word`/`list`/`path`/`txt`/`num`/`arr`/`os`/`err` 等；已批量重命名为 `lo-raw`/`lo-line`/`lo-word`/`lo-list`/`lo-path`/`lo-txt`/`lo-arr`/`lo-os`/`lo-err`，paint 里用 `ptxt`/`lnum`；`no fmt` 会去掉显式类型标注，所以不用 `name str = ...` 规避）；option（`?T`）不能隐式传给 `T` 形参（`INP-TT-DRAG[0] ?? -1` 等显式解包，`cur.push-str(ch ?? '')`）；`search.pump` 的 `msg ?str` 解包在 `ok -> { s = it }` 中 `it` 被推断为 `i64`，改为 `recv-timeout(0) ?? ''` 直接解包；`noui` 平台层 FFI 参数正从 `i64` 迁移到 `i32`（`noui/src/plat/{sdl,gpu}.no` 为 `i32`、`app.no`/`components/core.no` 部分调用仍传 `i64` / `?str`），本阶段在隔离副本临时补 `.to-i32()` / `?? ''` 验证，未改动主仓库 `noui/src/plat/*`、`app.no`、`core.no` 的并行改动。
12. Git 面板每次打开 / 操作同步调用 `git` 命令（`status` / `add` / `restore --staged` / `commit` / `diff` / `apply`，单次约几十毫秒），大仓库或慢磁盘上会有可感知等待；列表只展示 `git status -uall` 的未忽略条目，文件级暂存按整文件切换；diff 预览是只读文本视图（不做并排双栏 diff / 语法高亮），以 `-U3` 解析 hunk，逐 hunk 暂存 / 取消暂存 / 丢弃通过 `git apply --recount` 重组单 hunk 补丁实现（不做逐行暂存，相邻改动若被 3 行上下文合并为同一 hunk 只能整段操作）；未跟踪文件不提供 diff（提示在列表暂存），工作区已删除文件提示「文件不存在」；丢弃工作区 hunk 影响磁盘文件并重载已打开的编辑器标签（不保留其撤销历史）。
13. 文本缓存性能只在无头 dummy 驱动下测量（软件 `RenderPresent` 约 3.5–4.5ms/帧，占整帧 ~80%）；纹理缓存上限 1024 条，满后按 tick 最旧驱逐；宽度缓存为直接映射 1024 桶（哈希冲突回退重算，不影响正确性）；GPU 后端的文字纹理缓存另有实现（`plat/gpu.no`），未纳入本次优化。
14. 按帧重绘的空闲跳过依赖各子系统显式标脏（`frame.mark()` / `mark-input()`）：漏标最多延迟一个保活周期（`FR-KEEPALIVE = 60` 轮，主循环 8ms 延迟下约 0.48s）自愈；保活与窗口尺寸变化会强制上屏（覆盖最小化恢复 / 尺寸变化等情况）。场景指纹是 32 位哈希（碰撞概率可忽略，但理论上存在），仅用于「省略同场景的重复上屏」，不影响绘制正确性。`DRAWN` 计数在 dummy 驱动下受 `RenderPresent` 固定开销影响，只作帧数统计不作耗时指标。
15. Git gutter 标记来自 `git diff -U0 HEAD`（磁盘工作树相对 HEAD），未保存的编辑不实时改变标记（保存后刷新）；未跟踪文件不显示标记；已暂存的新文件按整文件新增显示；每次刷新调用一次 `git diff` 子进程（打开 / 切标签 / 保存 / 刷新树时触发）。
16. 增量结构缓存（第三十一阶段）：`syntax` 只建模缩进块（不含括号 AST 与按语言语法节点），服务于折叠 / 缩进 / 空行；增量依赖 `buf` 单次 `apply-range` 的 `edit-line/last/delta`，multi-edit、undo/redo 组操作与 reset 走全量重建；行数变化时尾部 IND/BLK 为原地平移（O(尾部长度) 复制，不是 O(变化量)）；h0 祖先回溯为 O(d) 数组读、`build-fe-from` 为 O(n - h0) 栈扫描（近尾部编辑微秒级，顶部编辑接近全量）。`hl.state-at` 增量要求 revision 恰 +1 且同标签同语言，否则整表失效。
17. 工作区替换（第三十三阶段）：后台线程与搜索共用一条请求通道，替换进行中新的查询输入会被忽略（直到完成并自动重跑当前查询）；替换文本为单一输入框纯文本，正则替换不展开 `$1`/`\1` 反向引用；按行匹配（跨行模式不适用），不区分大小写时按 `to-lower()` 副本定位（ASCII 正确，非 ASCII 大小写折叠可能使偏移不一致）；保留文件原有 LF/CRLF 的检测结果（混合行尾文件会统一为检测到的一种）；单文件 <2MB、跳过隐藏目录 / `node_modules` / `target` / `dist`，超限文件不替换；替换直接写盘无逐文件确认（结果列表为预览），无跨文件撤销，受影响且已打开的标签会被重载（其撤销历史清空，未保存改动也会被覆盖）。
18. 括号树（第三十四阶段）：`brackets.no` 全量扫描按 `buf.revision` / 标签 / 语言缓存，编辑后首次查询（或 paint 首帧）全量重建，大文档（接近 2MB 上限）重建可能有几十毫秒级卡顿；超过 `BR-MAXB`（2MB）直接禁用括号树，匹配下划线 / 跳转回退到字符级 `buf.bracket-pair`（不跳过字符串与注释），彩虹括号不绘制。只识别圆括号 / 方括号 / 花括号，不匹配尖括号 `< >`；字符串与行注释不跨行（与 `hl` 词法一致），未做 Rust 原始字符串（`r"..."` / `r#"..."#`）、多行字符串、嵌套块注释（Rust `/* /* */ */`）；Markdown / Plain 不跳过任何内容；列 / 多光标只对主光标匹配与扩展选区（扩展选区会清除额外光标）；`expand-select` 扫描全部括号项 O(括号数) 找最小外层，超长文档上有一次可感知延迟；彩虹括号重绘依赖每行括号项区间，绘制在语义令牌叠加之后（会覆盖括号字符的语义着色）。
19. 行操作与自动保存（第三十六阶段）：行操作（移动/复制/删除）只作用于主光标与 `sel-line-range` 行范围，会清空额外光标（多光标不参与整行移动/复制/删除），也不合并多光标撤销组；块注释仅支持 Rust `/* */` 与 Markdown `<!-- -->`，Nolang 的 `;;` 行式块注释与 TOML/JSON 未实现（toast 提示不支持）；`toggle-block-comment` 仅识别选区首尾恰好是定界符的情况（不 trim 首尾空白、不支持嵌套/多个不连续片段），无选区时作用于当前行内容（保留缩进，不包行尾换行）；自动保存默认关闭，开启后按 1s 节流顺序保存所有有路径的脏标签，保存过程走 `ws.switch-to` 切换缓冲区（会触发切标签的 LSP/折叠/撤销栈切换代价），未命名标签不会被自动保存、外部修改冲突提示仍由外部监听负责；自动保存计时依赖每帧 `inp.tick()`，窗口空闲（帧闸跳过 tick？不，tick 每帧都跑）时仍会触发；查找预填仅限单行 ≤200 字符选区，且会覆盖原查找历史。
20. 打包发布（第三十七阶段）：`nocode/scripts/build-cross.sh` 覆盖 6 平台：darwin-arm64 / darwin-amd64 / linux-amd64 / linux-arm64 / windows-amd64 / windows-arm64；Windows 目标用 zig 编 noterm ConPTY/Win32 静态库（pty.c/vt.c）+ cmake 编 zlib + SDL3/SDL3_ttf 官方 mingw/VC 预编译包，产物 `nocode-windows-<arch>-<ver>.exe` 并复制对应架构 `SDL3-windows-<arch>.dll` / `SDL3_ttf-windows-<arch>.dll` 到 `nocode/dist`（运行需与 exe 同目录；不能只靠 `file` 确认 DLL，脚本按架构路径精确选取）；Windows 下 `src/term.no` 通过 `COMSPEC` 回退启动 cmd.exe/ConPTY 终端，`src/lspc.no` 的 fork LSP 启动按平台注解降级为不启动（编辑/终端可用，LSP 不可用；注意编译器 `eacpsx01` 护栏检查的是平台过滤前 AST，lspc 以 `# std/process proc` 别名调用 POSIX 分支并标注 `#{mac-*, linux-*}`，Windows 分支为 no-op）。交叉构建依赖 noterm 源码（`NOTERM_DIR`，默认 `../noterm`，CI 临时 clone）与 zig/cmake；Linux 两架构与 darwin-amd64 的 SDL3/SDL_ttf/zlib 从源码静态交叉编译（Linux 约 5 分钟/架构），darwin-arm64 原生链接 brew 的 SDL3/SDL3_ttf 动态库（运行时需 `libSDL3.dylib`/`libSDL3_ttf.dylib`）；`noimg` 依赖通过隔离工作区的绝对路径 `.workspace.noml` 注入（宿主 `.workspace.noml` → 同级 `notools/noimg` → 临时 clone notools）；隔离工作区只复制 noui 的 `package.noml`+`src`（+ 根 `ui*.noml`）与 nocode 的 `package.noml`/`main.no`/`src`；产物未 strip debug 信息（linux 约 28MB、darwin-arm64 约 1.8MB 因动态链接 SDL）；本地仅用 `file` 验证产物架构/ABI（Windows exe 为 PE32+、DLL 架构已校验），未在 Linux / Windows 实机运行过交叉产物；CI 的 release job 在 macos-latest（arm64）上执行 6 平台构建，需在 CI 上实际发版验证一次产物（release CI 会 clone noterm，Windows 合并前需确保 noterm 的 ConPTY `pty.c`/`vt.c` 改动已推送）。

## 后续路线图（面向「完整复制 Zed」）

- **P1 编辑内核增强**：行操作与块注释 ✅（第三十六阶段：`Alt+↑/↓` 移动行、`Alt+Shift+↑/↓` 复制行、`Ctrl+Shift+K` 删除行、`Ctrl+Shift+/` 按语言块注释，命令面板 7 条新命令）、多光标 ✅（`Ctrl+Alt+↑/↓` 添加、多光标编辑与组撤销）、选中下一个相同 / 全部相同 ✅（`Ctrl+D` / `Ctrl+Shift+D`）、列选择 ✅（`Alt+拖拽` 框选，按显示像素列对齐，制表符 / 宽字符行不错位）、自动缩进/括号配对 ✅、行注释切换 ✅、查找正则/整词 ✅、
  跳转到行 `Ctrl+G` ✅、命令面板 `Ctrl+Shift+P` ✅、文件快速打开 `Ctrl+P` ✅、另存为 ✅、
  单词补全浮层 ✅（完整语义补全待接 `nolang-lsp` 的 completion）、缩进参考线 ✅。
- **P2 工作区**：文件对话框打开文件/文件夹 ✅（原生异步）、另存对话框 ✅（原生 `SDL_ShowSaveFileDialog` 异步）、未保存关闭确认 ✅、会话恢复 ✅、自动保存 ✅（第三十六阶段：`config` `autosave` 开关默认关，命令面板「切换自动保存」，1s 节流保存所有有路径的脏标签并恢复活动标签）、标签拖拽重排 ✅（编辑区标签，实时换位）、
  最近项目 ✅（最近文件列表 + 快速打开优先展示）、文件树重命名/新建/删除 ✅、右键菜单 ✅、git 状态标记 ✅、Git 面板 ✅（变更列表 / 暂存与取消暂存 / 全部暂存 / 提交 / 状态栏分支与更改数）、Git diff 预览与 hunk 级暂存 / 取消暂存 / 丢弃 ✅（第三十二阶段：`git.no` diff 解析 + `git apply --recount` 单 hunk 补丁，`gitp.no` diff 视图与键鼠交互）、Git gutter 行级变更标记 ✅（新增 / 修改 / 删除，gutter 竖条）。
- **P3 语法与语言智能**：增量结构缓存 ✅（第三十一阶段：`syntax.no` 每行缩进 / 空行 / 缩进块折叠终点按 `buf.edit-line/last/delta` 增量重算，折叠改查表；`hl.state-at` 保留编辑行之前的跨行状态增量推进；括号树由 `brackets.no` 提供，未做完整多语言 AST / 语法节点选择）、多行注释/字符串状态 ✅（Rust 块注释、Markdown 围栏、Nolang `;;` 块注释与反引号原始字符串）、
  括号树与结构导航 ✅（第三十四阶段：`brackets.no` 语言感知括号扫描（跳过字符串 / 注释）、跨行配对与嵌套深度、`Ctrl+M` 跳转匹配括号、`Ctrl+Shift+M` 扩展选择到外层括号、彩虹括号三色着色与持久化开关、未配对红色下划线；超限 2MB 禁用回退字符级匹配；未做 `< >` 匹配 / 嵌套块注释 / Rust 原始字符串 / 完整 AST）、折叠 ✅（缩进 + LSP 折叠范围）、LSP（复用 `nolang-lsp` 服务端：诊断 ✅、悬浮 ✅、跳转定义 ✅、语义补全 ✅、重命名 ✅、格式化 ✅、文档符号 ✅（本地大纲 + LSP）、诊断逐条跳转 ✅、占用高亮 ✅、引用查找 ✅、签名帮助 ✅、代码操作 ✅、工作区符号 ✅、语义令牌 ✅（叠加着色）、折叠范围 ✅；剩余 `codeAction` 仅 quickfix 类 / 语义令牌增量模式未做）、后台线程异步索引与搜索
  （工作区搜索 ✅ 含选项、**工作区替换 ✅**（第三十三阶段：后台线程逐文件替换写盘 + 已打开标签重载 + 提示与结果刷新）；LSP `didChange` 实时同步 ✅；外部文件变更监听 ✅ 轮询自动重载/冲突保护/文件树刷新）。
- **P4 性能与规模**：分块行索引 ✅（第二十四阶段：每块 128 行、受影响块重算 + 后续块偏移平移、单行内替换快速路径）、块级 rope + Fenwick 前缀和 ✅（第二十九阶段：`buf.no` 平铺行块池 + 块窗口就地编辑 + Fenwick 点更新 O(log 块数)，消除整行 O(n) memmove 与 O(块数) 后续块平移；10 万行基准 拆行 228→17µs、整行删/恢复 242→16µs、文档头插/删 214→40µs、跨块粘贴 570→18µs、行内编辑 11→10µs（持平）、`reset` 61→53ms）、视口局部高亮缓存 ✅（`hl.no` 只对可见行调用）、按帧脏标记重绘 ✅（`frame.no`：脏标记门控主循环，空闲跳过 `paint` + `app-frame`，60 轮保活兜底；场景指纹相同跳过重复上屏；无头 40 帧 `DRAWN=1`、120 帧 `DRAWN=3`）、滚动条悬浮反馈 ✅（横向滚动条 ✅）
  重绘、文本纹理缓存命中优化 ✅（`noui/src/plat/sdl.no`：1024 条 + FNV 哈希索引 O(1) + 后移删除；文本宽度直接映射缓存；同机交替 A/B 5 轮中位数：场景文字绘制 `text_only` 1191→211µs（5.6×）、scene 项绘制 369→139µs（2.65×）、`paint()` 726→509µs（1.43×）、整帧含软件 present 4808→4617µs（1.04×，dummy 驱动 `RenderPresent` 占 ~80% 为噪声上限））。
- **P5 产品化**（优先复用现有仓库/标准库）：主题切换 ✅（One Dark / One Light）、设置持久化 ✅（`std/json` + `std/fs`）、
  终端面板 ✅（接 `noterm-core` 的 PTY/VT 静态库：`src/term.no`，`` Ctrl+` `` 切换、输入转发、回滚、多会话标签页、标签拖拽重排与「×」关闭、左右 / 上下双 pane 分屏、滚动条）、滚动条 ✅（编辑器 / 文件树 / 终端，点击轨道与拖拽滑块）、外部文件变更监听 ✅（`src/watch.no` + `ws.reload-external` / `check-tree-watch`）、**CI 无头回归 ✅**（第三十五阶段：`scripts/run-nocode-tests.sh` 并行运行器 + 退出码 / 日志 `FAILS=0` 双判定 + 工具链预检，接入 `.github/workflows/test.yml` 的 `Headless nocode suite` step；根 `Makefile` 新增 `nocode-build/nocode-run/nocode-headless/nocode-test`）、多窗口、**打包发布 ✅**（第三十七阶段：`nocode/scripts/build-cross.sh` 6 平台交叉构建（darwin-arm64 原生、darwin-amd64 用 Apple clang -arch x86_64 + 源码静态库、linux-amd64/arm64 用 zig 交叉、windows-amd64/arm64 用 zig 编 ConPTY 静态库 + SDL3/ttf 预编译包并附 DLL；从源码编 noterm 的 PTY/VT 静态库、组装隔离工作区（noui + nocode + `.workspace.noml` 注入 noimg 绝对路径）；`.github/workflows/release.yml` 新增 nocode 构建 step（clone noterm、`CROSS_WORK_DIR` 复用 noui 已构建的 SDL 交叉静态库）并把 6 个 `nocode-*` 二进制（含 2 个 Windows exe）纳入 release 资产与 checksums，附带 Windows SDL3/SDL3_ttf DLL；根 `Makefile` 新增 `nocode-package`；Windows 使用 noterm ConPTY（LSP 暂降级））。
  通用能力优先走 `std/*`（如 `std/regexp`、`std/json`、`std/process`、`std/fs`）与 nohub 已有包
  （`lsp`、`nogit`、`noedit`、`noterm-core`、`nodb` 等），仅在其不满足需求时才本地实现。
- **norust 回补验证**：以 `zed` 各 crate 为语料，逐步支持 impl/trait/泛型/宏/生命周期
  的最小可运行转换，并把 nocode 手写实现作为对照基线。

## 说明

- 本包所有源码遵守 Nolang 约定：`;` 注释独占行、每条语句独占一行、4 空格缩进，
  已通过 `no fmt -w nocode` 校验。
- 依赖 nolang `v0.4.97`（`nocode/package.noml`）。
