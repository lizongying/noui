# calendar —— 照 `calendar.html` 的 Nolang native 实现（独立 package）

工作区根 `/Users/lizongying/IdeaProjects/noui/calendar` 下的**独立 Nolang package**，用
Nolang + `no-scene` 的 scene 指令逐项还原根目录 `calendar.html` 的视觉与交互。
不依赖 `mui` 的组件池/属性系统；只复用平台层 `noui/src/app`（窗口/事件泵/上屏）与
`noui/src/no-scene`（定点绘制原语）。

## 运行

从工作区根（workspace.noml 所在目录）用 Make 目标（推荐）：

```sh
make calendar-run        # 构建并打开日历窗口（一直运行，ESC/q/关窗退出）
make calendar-headless   # 构建 + dummy 驱动无头跑通（NOUI_MAX_FRAMES=900 帧闸自动退出）
make calendar-test       # 跑 calendar/tests/calendar.no
make calendar-build      # 只构建到 calendar/dist/calendar
# 指定编译器：make calendar-run NO=/path/to/no
```

等价的底层命令：

```sh
no run -cc ./noui/ccwrap.sh calendar
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy no run -cc ./noui/ccwrap.sh calendar
no run -cc ./noui/ccwrap.sh calendar/tests/calendar.no
```

`calendar/package.noml` 的 `link-libs` 与 `noui` 一致（SDL3 / SDL3_ttf / z）；
ccwrap 用 `noui/ccwrap.sh`（注入 sdl3/sdl3_ttf 的 -I/-L）。
`workspace.noml` 已登记 `calendar: '/calendar'`。

## 文件

| 文件 | 作用 |
| --- | --- |
| `main.no` | 入口：初始化窗口（1000×640）、事件泵、每帧 `paint.mc-paint` + `app.app-frame`。 |
| `src/theme.no` | 全部颜色（`:root` CSS 变量合成到不透明）与几何令牌（px×100 定点）。 |
| `src/dt.no` | 日期数学：闰年 / 月天数 / Sakamoto 星期（周一=0）/ `getDay`（周日=0）/ key / ±1 天。 |
| `src/evstore.no` | 日程 SoA 并行数组（day/title/time/color/alive），seed 5 条示例事件。 |
| `src/state.no` | 全局状态：view/sel/today/pickedColor/hover/press/输入 token 栈。 |
| `src/paint.no` | 绘制：卡片双层阴影 + 圆角、toolbar、周一起始星期行、6×7 日期格、右侧日程面板、添加表单。 |
| `src/hit.no` | 命中测试 + 交互：切月/今天/选日/选色/输入/添加/删除；键盘 ESC/q/退格/回车。 |
| `src/weather.no` | 天气：`main.no` 在 `awy` 组内用 `th` 起独立后台线程，直接以 Nolang `std/http` 拉 Open-Meteo CSV，经 `chan[str]` 回传，主循环每帧非阻塞 `recv-timeout(0)` 轮询；直接走 Nolang `std/http`，无外部 C 网络代码。 |
| `tests/calendar.no` | 回归测试：日期数学、日程、状态、scene 结构、命中区域。 |
| `calendar.html` | 视觉规格稿副本（源自工作区根 `calendar.html`）。 |

## 与 HTML 的对应关系

- **颜色**：`--primary #1976d2` → `theme.CT-PRIMARY`；半透明 text/divider/hover 用白底合成后的不透明值
  （如 `rgba(0,0,0,.87)` → `0x212121ff`）；周末 `rgba(245,124,0,.4)` → `0xf9c68cff`。
- **几何**：全部 px×100 定点，与 no-scene 一致。卡片 920×580、圆角 16、body padding 24、
  day 44×44、row-gap 2、today ring inset 3、side-panel 300 宽、event-item 62 高。
- **交互**：`prev/next` 切月（跨年归位）、`today` 回到今天、点日期选中并同步右侧详情、
  事件 `×` 删除、颜色圆点选色、标题/时间输入（`app-text` token 栈 + 退格）、回车/添加按钮提交。
- **视觉反馈**：hover 底色、press 缩放近似、selected 主色填充 + 淡阴影、today 同心圆环、
  周末主色、跨月灰显、事件圆点（selected 时用白色覆盖）。

## 已知边界

- native 渲染器只有单一 TTF 字号，HTML 里的 22/14/12px 等差异由几何占位体现，字号差异不还原。
- CSS 动画（fade / transition / ripple）以离散状态（hover/press）近似，不做逐帧插值。
- 事件列表在选中日事件很多时不滚动；示例数据下单日最多 2 条，不会溢出表单区。

## 验证（2026-12-18）

- `no run -cc ./noui/ccwrap.sh calendar/tests/calendar.no` → **ALL PASS**（50 项：日期数学 16 /
  日程 6 / 状态 9 / scene 9 / 命中 10）。
- `no build -cc ./noui/ccwrap.sh calendar` → Build successful；dummy 驱动 900 帧 EXIT=0。
- 真实窗口截图核对：6×7 网格、星期行、选中态、周末色、跨月灰、右侧详情与表单均与
  根 `calendar.html` 一致。
