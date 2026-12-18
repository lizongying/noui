# mui —— Material UI 组件的 Nolang / native 实现

基于 [MUI Material UI](https://mui.com/material-ui/) 官方组件与默认 light 主题，
在 `noui/src/mui/` 下提供一套**同名/同构 API** 的 native（SDL/GPU 自绘）组件，
每个组件都配一份**独立 HTML 对照页**和一份 **noml 声明**。

> 对照基准：<https://mui.com/material-ui/>（MUI v6，Material Design 2，默认 light 主题）。
> 一致性目标（已与需求方确认）：**语义 + 几何 + 动画相位一致**。native 用整数定点
> （×100）与 `cs-emit-*` 圆角/投影/文本原语，HTML 用自包含 CSS；两者共用
> `tokens.no` 的同一套令牌，接受渲染层差异（抗锯齿、字体度量、缓动曲线离散化）。

## 目录结构

| 路径 | 职责 |
| --- | --- |
| `tokens.no` | MUI 设计令牌：调色板、几何、排版、动效、缓动采样表。与所有 HTML 的 `:root` 一一对应。 |
| `core.no` | 自有 SoA 组件池、variant/size/state 模型、动画相位、paint 分发；只调用 `no-scene.cs-emit-*`，不改 `app.no`/`no-scene.no`。 |
| `*.no`（130 个组件） | 每个组件 struct + MUI 风格构造器/方法（`variant` `color` `size` `disabled` …），统一经 `core.mu-*` 操作。 |
| `widgets.no` | 对外 facade，重导出 tokens/core/全部 130 个组件。 |
| `<组件>.html` | **每个组件一份独立自包含 HTML**，手写 CSS 忠实复刻该 MUI 组件外观与动画，可直接双击打开。 |
| `mui.noml` | 声明式组件树示例（134 个对象，覆盖全部组件），方言同项目 `ui.noml`。 |
| `methods.noml` | 命令方法目录（40 个 `do-*` + 31 个 `get-*/is-*`，另含 4 个 `invoke*`）。 |
| `<组件>.noml` | **每个组件一份 noml 声明**，演示该组件如何声明式表示。 |
| `../scripts/gen-mui.no` | noml → `.no` 生成器（`mui-build()`），几何 px×100 转定点。 |
| `mui-gen.no` | `mui.noml` 的生成产物（勿手改）。 |
| `../../tests/mui-tokens.no` | 令牌/渲染一致性 + 55 + 69 组件全量 smoke 断言（36 项，全绿）。 |
| `../../tests/main-mui.no` | 窗口 demo，手工构造 20 个代表组件并推进 ripple 动画。 |

## 已实现组件（130 个：官方 supported-components 全量 + 独立 API 子组件 + MUI X）

分两批交付，每个组件都有 native `.no` + 独立 HTML 对照 + `.noml` 声明，共用 `core.no` 的 SoA 池与 `cs-emit-*` 自绘。

**第一批（61）** 顶层常用组件：

| 分类 | 组件 |
| --- | --- |
| 首批核心 | Button, IconButton, TextField, Chip, Card, AppBar |
| 导航 | Menu, Tabs, Stepper, Breadcrumbs, BottomNavigation, Drawer, SpeedDial, Pagination, Link |
| 输入/表单 | Checkbox, Radio, Switch, Slider, Rating, Input, Select, Autocomplete, ButtonGroup, ToggleButton, Fab, FormControl, TransferList |
| 数据展示 | Avatar, Badge, Divider, ImageList, List, Table, Typography, Tooltip, Paper, Timeline, Box, Container |
| 反馈 | Alert, Dialog, Snackbar, Backdrop, LinearProgress, CircularProgress, Skeleton, Modal, Popover, Popper |
| 布局/过渡 | Accordion, Stack, Grid, Collapse, Fade, Grow, Zoom, MobileStepper |
| MUI X | DataGrid, DatePicker, TreeView |

**第二批（69）** 官方缺口：顶层遗漏 + 官方每个都有独立 API 页的子组件：

| 分类 | 组件 |
| --- | --- |
| 顶层遗漏 | Icon, Masonry, Banner, NumberField, SwipeableDrawer, Grid2, Slide |
| Accordion | AccordionSummary, AccordionDetails |
| Alert / Avatar | AlertTitle, AvatarGroup |
| Card | CardContent, CardActions, CardHeader, CardMedia, CardActionArea |
| Dialog | DialogTitle, DialogContent, DialogContentText, DialogActions |
| Form | FormLabel, FormHelperText, FormGroup, FormControlLabel, RadioGroup, ToggleButtonGroup |
| Input | InputLabel, InputAdornment, OutlinedInput, FilledInput |
| List | ListItem, ListItemText, ListItemIcon, ListItemAvatar, ListItemButton, ListItemSecondaryAction, ListSubheader |
| Table | TableHead, TableBody, TableRow, TableCell, TableContainer, TableFooter, TableSortLabel, TablePagination |
| Stepper | Step, StepLabel, StepIcon, StepConnector, StepContent, StepButton |
| Tabs / Toolbar / Button | Tab, Toolbar, ButtonBase |
| ImageList | ImageListItem, ImageListItemBar |
| Timeline | TimelineItem, TimelineSeparator, TimelineConnector, TimelineContent, TimelineDot |
| 其它独立 API | TreeItem, BottomNavigationAction, PaginationItem, SnackbarContent, SpeedDialAction, SpeedDialIcon |

> `Switch` 因是 Nolang 保留字，文件名/模块名为 `mui-switch`。官方明确无视觉输出的
> `CssBaseline`/`Portal`/`Hidden`/`UseMediaQuery`/`ScopedCssBaseline`/`ClickAwayListener`/`GlobalStyles`
> 为行为/辅助组件，无 paint 与 HTML 对照（其行为由宿主 app 提供，非视觉组件）。
> MUI X 的 Data Grid/Date Pickers/Tree View 以代表组件实现（DataGrid/DatePicker/TreeView）。

每个组件的 mk/kind 常量、paint 函数与分发见 `core.no`；props 见各自 `.no` 的 setter。
统一 setter：`color/text/text2/disabled/hover/focus/selected/checked/error/elevation/value/bounds/place/phase/advance/measure/handle`。

## 动画对照（相位驱动）

MUI 的 CSS 动画在 native 侧用 `phase ∈ [0,1000]` 表示，缓动走
`tokens.mui-ease`（cubic-bezier(0.4,0,0.2,1) 的 11 点采样 + 线性插值）。

| 效果 | HTML | native | 时长 |
| --- | --- | --- | --- |
| Button / IconButton ripple | `@keyframes ripple { to { transform: scale(4); opacity: 0 } }` | `mu-ripple-radius(h)` 随 eased phase 增长 + 半透明 round | 550ms |
| Button hover | `background-color 250ms cubic-bezier(.4,0,.2,1)` | `MSF-HOVER` 位 → `mui-role-hover` 加深色 | 250ms |
| TextField label 上浮 | `transform 200ms cubic-bezier(.4,0,.2,1)` | `MSF-FOCUS`/有值 → label 位置切换（单字号） | 200ms |
| 静态相位对照 | `.ripple.hold { scale(1.8); opacity:.3 }` | `phase=450` | — |

## 用法

### 命令式

```nolang
# noui/src/mui/widgets
b = button.new-button('Contained')
b.variant(MV-CONTAINED)
b.color(MR-PRIMARY)
b.bounds(2400, 9600, 12800, 3650)
b.phase(450)          ; ripple 相位
core.mu-render()      ; 清屏 + 发出全部 Scene 指令
```

### 声明式（noml）

```nolang
; mui.noml 中的一个对象
{
  kind: 'button'
  text: 'Contained'
  variant: 'contained'
  color: 'primary'
  x: 24
  y: 96
  w: 128
  ht: 37
}
```

编译（在 `noui/` 目录）：

```sh
no run -cc ./ccwrap.sh scripts/gen-mui.no                       # mui.noml -> src/mui/mui-gen.no
no run -cc ./ccwrap.sh scripts/gen-mui.no src/mui/button.noml /tmp/button-gen.no
```

## 验证

```sh
# 无窗口一致性断言（30 项）
cd noui && no run -cc ./ccwrap.sh tests/mui-tokens.no     # 期望 ALL PASS / FAILS=0

# 窗口 demo（dummy 驱动下按帧闸收尾）
cd noui && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy NOUI_MAX_FRAMES=3 \
  no run -cc ./ccwrap.sh tests/main-mui.no
```

## 声明式链路（noml → .no）

```sh
cd noui
no run -cc ./ccwrap.sh scripts/gen-mui.no                         # mui.noml -> mui-gen.no（134 对象）
no run -cc ./ccwrap.sh scripts/gen-mui.no src/mui/button.noml /tmp/button-gen.no
no run -cc ./ccwrap.sh src/mui/mui-gen.no                          # 直接执行生成的组件树
```

生成器把每个组件对象发射为独立函数 `mb-N()`，由 `mui-build()` 统一调用；
属性统一走 `core.mu-set-*` 全局函数（用 `struct.h` 句柄），以规避 Nolang 编译器对
「被 import 模块内跨模块实例方法」的解析缺陷。因该缺陷，`mui-gen.no` 适合作为入口直接
`no run`，不作为模块 import；窗口 demo `tests/main-mui.no` 因此手工构造组件而非 import 生成物。

## 验证状态

- `no run -cc ./ccwrap.sh tests/mui-tokens.no` → **ALL PASS / FAILS=0**（36 项：色值、缓动、首批组件 emit、55+69 组件全量 smoke、scene kind 合法性）。
- 130 个组件联合编译：通过（361 scene ops）。
- 130 个独立 `.noml`（抽样 24 个第二批 + 首批全量）逐个生成：全通过。
- 窗口 demo：dummy 驱动下正常收尾（bye frames）。
- 所有 `.no`/`.noml` 经 `no fmt -d` 确认后 `no fmt -w`，再生成复验，格式稳定（fmt -d 无 diff）。

## 全量官方 props 配置（2026-12-18）

在 130 组件之上补齐**官方 props 逐组件全量配置**，并逐项映射到 native 渲染与 HTML 对照页。

### 架构

| 层 | 文件 | 职责 |
| --- | --- | --- |
| 通用属性表 | `core.no`（`PP-H/PP-K/PP-S/PP-I`） | 按 handle + 属性名存任意 prop；str / i64 / bool 三类，bool 存 0\|1，enum 存字符串值。 |
| 读写 API | `core.no` | `mu-set-prop-s/i/b`、`mu-prop-s/i/b`、`mu-has-prop`；`MP-*` 为 120 个官方 prop 名常量。 |
| 投影层 | `mu-apply-props` | 每个组件 paint 前把通用属性投影到既有槽位（variant/color/size/state/value/elevation/label 等）。 |
| 叠加层 | `mu-paint-props-overlay` | 把"额外视觉元素"类 prop 直接 emit：startIcon/endIcon/icon/helperText/placeholder/required/badgeContent/loading/marks。 |
| 逐组件 paint | `mu-paint-*` | 20+  paint 函数读取新 prop 改变几何/颜色：alert.severity、slider.min/max/valueLabel、badge.invisible、tabs.value/centered、stepper.activeStep、stack.direction/spacing、grid.columns、card/appbar e elevation 等。 |
| 组件 API | 130 个 `.no` | 每个组件提供 `prop-s/prop-i/prop-b` 通用 setter + 约 89 个 MUI 风格命名 setter（共 11,584 个），skip 已存在同名方法。 |
| 声明目录 | `props.noml` | 120 个官方 props 的 key / 常量 / 类型 / 值域，作为单一事实来源。 |
| 生成器 | `scripts/gen-mui.no` | 未知 noml 键自动按类型分派到 `core.mu-set-prop-s/i/b`；`is-bool-key` 分类 79 个布尔 prop。 |
| HTML | 130 个 `.html` | 每个页面注入 props 配置面板：交互控件演示关键 native 映射 + 全部 120 props 清单。 |

### 用法

```nolang
b = button.new-button('Props')
b.disable-ripple(true)
b.loading(true)
b.start-icon('+')
b.prop-s('data-testid', 'submit')   ; 任意 prop 名
b.prop-i('data-n', 7)
b.prop-b('data-flag', true)
```

声明式（`mui.noml`，任意官方 prop 键）：

```nolang
{
  kind: 'button'
  text: 'Rich'
  severity: 'error'
  disableRipple: 1
  startIcon: '+'
  x: 24
  y: 96
}
```

### 验证（2026-12-18）

- `tests/mui-tokens.no` → ALL PASS / FAILS=0（原 36 项）。
- `tests/mui-props.no` → ALL PASS / FAILS=0（33 项：属性表读写、命名 setter 写入、severity 颜色、disableRipple 抑制、图标 emit、badge invisible、slider min/max/value、89 prop 全量 setter）。
- 130 组件 + 11,584 setter 联合编译：通过。
- 扩展生成器：134 对象全量重生成 + 编译通过；任意 prop noml 生成物编译通过。
- 130 HTML 注入 props 面板：完成。
- 窗口 demo（dummy 驱动）：正常收尾。
- 所有 `.no`/`.noml` 经 `no fmt -d` 无 diff。

## 全量官方事件系统（2026-12-18）

在 130 组件 + 全量 props 之上补齐**官方 on* 事件全量配置**，并逐项联动 native 状态与渲染。

### 架构

| 层 | 文件 | 职责 |
| --- | --- | --- |
| 事件名常量 | `core.no`（`ME-*`） | 73 项 MUI/React 官方 on* 事件名（`onClick`/`onChange`/`onMouseEnter`/`onKeyDown`/`onDrop`…）。 |
| 监听器注册 | `core.no`（`EH/EN/ET`） | `mu-on(h,name,tag)` 按 handle+事件名注册 handler tag；`mu-off`/`mu-listening`/`mu-handler-tag`。130 组件各得 `on-<kebab>(tag)`（如 `b.on-click('save')`）。 |
| 事件日志 | `core.no`（`EQ-*`） | append-only 日志 + 游标：`mu-fire`/`mu-fire-force` 投递，`mu-event-drain()` 取事件，`mu-event-name/h/tag/k/v/text` 读取；`mu-event-clear`。 |
| 命中 + 派发 | `core.no` | `mu-hit(px,py)` 逆序命中（顶层优先）；`mu-dispatch(t,px,py,aux,text)` 把 `app-poll` 的按下/抬起/移动/键/文本/滚轮/双击转成语义事件。 |
| 状态联动 | `mu-event-effect` | enter/over→hover、focus→focus、down→active+phase 0、up→清 active、change/input→value、toggle→checked、open/close→OPEN；paint 逐项读取，真实改变 scene（hover 变色、press 叠加层）。 |

Nolang 无闭包/一等函数，handler 用字符串 tag 表示；app 层按 `mu-event-drain()` 取 tag 分派（等价 React 回调槽）。未注册的事件不投递、不改状态（与 React"无 handler 即无响应"一致）；hover/focus 属框架级视觉状态，`mu-dispatch` 内强制投递。

### 声明式 / HTML / 目录

- `events.noml`：73 项事件目录（name + ME 常量）。
- `gen-mui.no`：识别 `on*`（如 `onClick: 'save'`），emit `core.mu-on(...)`；`mui.noml` 已含示例。
- 130 个 HTML 各自注入自包含"Events 配置面板"：live 交互演示 hover/press/click 等 CSS 效果 + 全 73 事件清单。
- `tests/mui-events.no`：40 项断言（注册/tag、fire/drain、命中/topmost、dispatch 五类事件、hover/press/checked/value/open 渲染联动），全绿。
- `tests/main-mui.no`：主循环把 `app-poll` 事件经 `mu-dispatch` 派发给组件，端到端验证。

### 验证（2026-12-18）

`mui-events.no` / `mui-props.no` / `mui-tokens.no` 均 `FAILS=0 / ALL PASS`；`mui-gen.no` 134 对象重生成并编译通过；窗口 demo dummy 驱动正常收尾；`no fmt -d src/mui/` 无 diff；130 组件 × 73 事件注册器全量落位。

## 全量组件方法（2026-12-18）

在 props / events 之上补齐**每个组件都可用的方法层**：官方 ref 命令方法、通用命令方法与状态读取方法，三类共 75 个 API × 130 组件（9,750 个方法）。

### 架构

| 层 | 文件 | 职责 |
| --- | --- | --- |
| 方法名常量 + 日志 | `core.no`（`MN-*`、`ML-*`） | 40 个方法名常量；append-only 方法日志（handle/name/int/str/bool + 游标），`mu-method-count/count-h/drain/h/name/i/s/b/clear` 可查。 |
| 通用调用 | `core.no` | `mu-call(h,name)` / `mu-call-i` / `mu-call-s` / `mu-call-b`：先记录再联动；组件侧 `invoke*` 委托。 |
| 状态联动 | `mu-method-effect` | focus→focus ring、press/release→active 叠加、show/hide→M2-HIDDEN（paint+hit 跳过）、check/open/select/value/text/started/paused 等逐项改槽位；命令同时 fire 对应事件（onClick/onChange/onScroll…）。 |
| 状态读取 | `mu-get-i/s/b` | 按 key 读 MU-VAL/PHASE/VAR/ROLE/SIZE/KIND/TEXT 与状态/标志位；组件侧 `get-*` / `is-*` / `get-prop-s/i/b`。 |
| 组件 API | 130 个 `.no` | `do-*()`（40）、`do-go-to/set-value/scroll-to/sort-by(i64)`、`do-set-text(str)`、`invoke*`（4）、`get-*`（11）、`is-*`（14）、`get-prop-*`（3）、`method-count`。 |
| 声明目录 | `methods.noml` | 40 + 31 方法目录，含 core 常量、参数类型、视觉/事件效果说明。 |
| 生成器 | `scripts/gen-mui.no` | 识别 `call` / `call-i='method=value'` / `call-s` / `call-b`，发射 `core.mu-call*`；`mui.noml` 已含示例。 |
| HTML | 130 个 `.html` | 每页注入 Methods 面板：20 个 live 按钮复现等价视觉状态 + 全 40 + 31 方法清单。 |

### 用法

```nolang
b = button.new-button('Methods')
b.do-focus()          ; focus ring
b.do-set-value(7)     ; value=7 + onValueChange
b.do-next()           ; value=8 + onIndexChange
b.do-set-text('abc')  ; text + onInput
b.invoke('hide')      ; 通用按名调用
v = b.get-value()     ; getter
check(b.is-focused()) ; 状态查询
```

声明式（`mui.noml`）：

```nolang
{
  kind: 'button'
  text: 'Contained'
  call: 'focus'
  call-i: 'setValue=50'
  onClick: 'on-contained-click'
}
```

### 验证（2026-12-18）

`tests/mui-methods.no` → **ALL PASS / FAILS=0**（58 项：方法日志与 drain、focus ring/hide/press 的 scene 联动、hidden 命中跳过、40 命令方法状态效果、getter、事件投递）；`mui-tokens.no` / `mui-props.no` / `mui-events.no` 全绿；`mui-gen.no` 134 对象重生成并编译通过；窗口 demo dummy 驱动正常；`no fmt -d` 全 mui 空 diff。

---

## Calendar（照 calendar.html 的 native 实现）

用户提供的 `calendar.html` 是**视觉规格稿**；native 侧不是照抄 HTML，而是用 Nolang + `cs-emit-*` 画出一模一样的月历。

| 文件 | 作用 |
| --- | --- |
| `calendar.html` | 视觉规格稿（372px 卡片、16px 圆角、双层阴影、6×7 日期、today 环、selected 填充、12 月面板、方法按钮/log）。 |
| `calendar.no` | `calendar_inst` wrapper：状态 setter（`view/select/today/set-log`）、getter、9 个 `do-*` 命令、25 个 `on-*` 事件注册。 |
| `calendar.noml` | 单组件声明示例（含 `call-i:'goTo=15'` 与 `onDateChange`）。 |
| `core.no` | `MK-CALENDAR=131` + `cal-*` 日期数学/布局 + `mu-cal-method-effect` + `mu-paint-calendar` + `mu-dispatch` 指针命中。 |
| `tokens.no` | `MUI-CAL-*` 几何与合成色令牌，与 HTML 的 px / rgba 一一对应。 |

native 实现要点：

- 日期数学：`cal-leap` / `cal-dim` / `cal-wd`（Sakamoto，周一=0），6×7 = 42 格跨月补位。
- 状态存 props：`cal.viewY/M` `cal.selY/M/D` `cal.todayY/M/D` `cal.hover.region` `cal.press.cell` `cal.log`；focus/open 用 `MSF-FOCUS` / `MSF-OPEN`。
- 绘制：卡片双层 shadow + 圆角 + focus ring、标题、上/下月圆钮、星期行（周末主色）、42 格（today 环、selected 填充+shadow、跨月灰、周末主色、ripple）、12 月面板、分隔线、选中日期、方法按钮（flex-wrap）、log。
- 交互：`mu-dispatch` 把坐标交给 `mu-cal-dispatch`，命中标题（开合面板）/上/下月/日期格（选日 + `onDateChange`）/12 月面板（切月）/键盘左右（切月）。
- 方法名复用通用常量：`previous/next/goTo/setValue/focus/blur/reset/open/close`；`cal-method-name` 保证 calendar 只走 `mu-cal-method-effect`，其他通用方法（show/hide/click…）仍走原逻辑。

用法：

```nolang
c = calendar.new-calendar()
c.select(2026, 12, 18)
c.today(2026, 12, 18)
c.on-date-change('on-cal-date')
c.do-previous()          ; 11 月
c.do-go-to(21)           ; 选中 21 日
c.do-open()              ; 12 月面板
core.mu-render()
```

验证（2026-12-18）：`tests/mui-calendar.no` → **ALL PASS / FAILS=0**（45 项：日期数学、初始状态、scene 结构、focus ring、方法联动、跨年、12 月面板、指针命中）；`tests/main-calendar.no` dummy 驱动 EXIT=0；`mui-gen.no` 135 对象重生成编译；`no fmt -d` 全 mui 空 diff。
