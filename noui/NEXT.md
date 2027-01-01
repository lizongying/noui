# noui 下一步

> **历史说明（2027-01-01）**：C shim（`noui/src/shim/`、`build-shims.sh`）已移除，平台能力全部迁至 `noui/src/plat/*.no`（`#{c}` FFI / `#{cstruct}` / `fn`/`fn!` 回调）。下文涉及 shim 的条目为阶段历史记录，不代表当前实现。

> 状态：**代码与流程均已完成**（截至阶段 90：上一轮审查的低优先级遗留全部清零；
> 全量套件 151/151，含新增的文字纹理缓存 / 关窗请求 / 实体退订 / 测量缓存 /
> 图片释放五个回归档）。「尚未做」为空，已知边界见 `ARCHITECTURE-NOTES.md`
> §5.81 / §5.82 / §5.83 / §5.84。
>
> 最近更新：阶段90 清遗留——软件后端文字纹理缓存、CLOSE_REQUESTED 透传（多窗口）、
> entity 退订与销毁、命中表区段复用、cs-measure 布局期缓存、app-img-free、
> CI 固定编译器 v0.4.51、ccwrap 前缀可覆盖；架构笔记同步到 §5.84。
> 进度明细见 `README.md` 的「验收记录」、`ARCHITECTURE-NOTES.md`；验证入口是
> `scripts/run-noui-tests.sh`（无头全量，dummy 驱动 + 帧闸，CI 同路）。

## 现在能做什么

noui 是一个可运行的声明式 UI 装配层：组件树（`src/components*.no`）→ Scene
指令池（`src/no-scene.no`）→ SDL3 绘制（软件渲染器或 SDL_GPU），窗口 / 输入 /
文本 / 图片 / 多窗口齐备。阶段 81 补齐了审查 P2 的平台能力缺口；阶段 82 打通
GPU 纹理管线；阶段 83 统一鼠标 / 手指 / 压感笔的主指针语义；阶段 84 补上拖放
会话与放置区（`F-DROP` + `dva-drop-*`）；阶段 85 把字体候选清单产品化（C 侧持有
清单 + 内置默认 + DPI 重开）；工程化收尾补上「阶段 × 组件双向索引」
（`README.md` 开头「目录索引」、`ARCHITECTURE.md` §0）；阶段 86 完成一次全量
审查修复（runner 扫 `FAILED`、坐标 ABI、关窗纹理顺序、字体失败路径、滚动容器
双重绘制、多窗口稀疏槽位、事件面加固等）；阶段 87 接入 CI。
架构决策详见 `ARCHITECTURE.md` §5.1–§5.2 与 `ARCHITECTURE-NOTES.md`
（原 §5.3–§5.80，编号保留）。

## 已做完（近期）

- [x] **阶段90：清掉上一轮的低优先级遗留**：文字纹理缓存（同窗同色同串复用，
  LRU 256，字体重开 / 关窗清表）、CLOSE_REQUESTED 透传（多窗口发事件 25 +
  `app-handle-close`）、entity 退订 / 销毁（`entity-unobserve` / `entity-destroy`）、
  DV-PAL-SRC / CP-SRC 区段复用、`cs-measure` 布局期记忆化、`app-img-free`（GPU 走
  延迟释放）、CI 固定 nolang v0.4.51 并与 package.noml 对齐、ccwrap 前缀可用
  环境变量覆盖。新增 5 个回归档，全量 **151/151**；架构笔记同步到 §5.84。
- [x] **阶段89：第二轮全面审查优化**：内核 / 组件 / C shim / 脚本 / 文档五域
  交叉审查后的批量修复——PNG 像素读回通道序（ABGR8888 + 新增 `noui_img_pixel`
  读回口）、GPU 后端裁剪接线（`_noui-gpu-clip`）、关闭 dialog 不再吞点击、
  editor 按码点切片（中文 / emoji 不再毁文本）、可见窗口 `i0` 改通用 floor、
  声明式 Enter 先判焦点再路由、flow grow 负值夹紧、字体候选全失败时回退内置表、
  GPU init 失败清理、多窗口镜像守卫。新增 3 个回归档，全量 **146/146**；
  文档同步到 §5.83。
- [x] **阶段87：启用 CI 的 `noui-test` job**：移除 `if: false`，`runs-on:
  macos-latest`（arm64 与 shim 默认 `/opt/homebrew` 前缀一致）；新增
  「Verify toolchain paths」步骤先确认 clang / SDL3 / SDL3_ttf 头文件存在；
  YAML 用 Ruby 解析校验无残留 `if`。本地等价复验：`JOBS=4` 下 143/143、
  0 超时（9:59）。job 超时初设 20，CI 首次实跑（3 核 runner）19 分钟未结束后
  放宽到 45（阶段89 同步）。
- [x] **阶段88：剩余审查项收尾**：`*_font_reopen` 以 `g_font_pts` 为基准缩放
  （旧版硬编码 16pt），`dva-run` 按 `app-event-window()` 对齐输入焦点与窗口尺寸，
  删除从未接线却会抽干事件队列的 `noui_gpu_should_quit`；`app-font-list.no`
  增加 20pt × scale2 = 40pt 回归断言。全量 143/143。
- [x] **阶段86：代码审查修复**：3 个 Explore 子代理 + 主线程复核后的批量修复，
  含测试判定（分支内 `exit(1)` 被吞 → runner 加扫 `FAILED`）、四形参 f64→double
  ABI、关窗 UAF、字体先开后关 + GPU 文字缓存失效、C-SCROLL 双重绘制、多窗口
  稀疏槽位（`_noui-window-alive/first-alive/max-id`）、注入事件路由、`ev_pack`
  无符号打包、拖放门控与载荷排空。全量 143/143 真绿。

## 尚未做

无。原第 2 条平台边界（Linux / Windows 未验证、GPU 仅 Metal 实测、内置字体
仅 macOS 路径）已显式记入 `ARCHITECTURE-NOTES.md` §5.81——属已知边界而非待办。

## 约定

- 新增平台能力：先在 `src/plat/{sdl,gpu,native}.no` 用 `#{c}` 直连 SDL3/SDL3_ttf（必要时用 `#{cstruct}` 声明布局），再在 `src/app.no` 做后端无关封装 + 解码函数，
  再补 `tests/*.no`（纯逻辑优先，避免依赖真窗口），最后过全量套件。
- 全量基线：`cd noui && ./scripts/run-noui-tests.sh`，必须 100% 通过；
  CI job 同名同路（`.github/workflows/test.yml` 的 `noui-test`）。
