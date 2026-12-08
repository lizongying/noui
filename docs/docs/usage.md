---
sidebar_position: 3
---

# 用法

noui 的 UI 由三层组成：

```
组件树 (src/components.no)  →  Scene 指令池 (src/cmp-scene.no)  →  SDL3 绘制 (shim)
        ↑
   声明式视图 (src/dv.no)
```

## 命令式：直接构造组件

所有组件实例存在大写全局 SoA 池，构造函数返回 `i64` 句柄；属性通过 `cmp-set-*` 设置。

```no
# noui/src/components

; 创建一个按钮
btn = cmp-button('提交')

; 颜色 0xRRGGBBAA
cmp-set-color(btn, 0x4A90E2FF)

; 布局：LAY-ROW / LAY-COL
cmp-set-lay(btn, LAY-ROW)

; 尺寸（单位 1/100 px）
cmp-set-sw(btn, 16000)
cmp-set-sh(btn, 6400)

; 文本 / 数值
cmp-set-text(btn, '确定')
cmp-set-value(btn, 1)
```

## 容器与子节点

```no
root = cmp-root()
panel = cmp-group-box('设置')
child = cmp-label('亮度')

cmp-add-child(panel, child)
cmp-add-child(root, panel)
```

## 复杂组件：填数据池

带多行数据的组件（table / tree / list / breadcrumb 等）用「先 add、再 set」的池式 API：

```no
table = cmp-table(3, 2)

r0 = tbl-add-row(table)
tbl-set-cell(table, r0, 0, 'Name')
tbl-set-cell(table, r0, 1, 'Lang')
```

每个组件的专属 API 见 [组件目录](./components/catalog.md)。

## 声明式视图

`src/dv.no` 提供 `dv-*` 系列函数，把组件树同步到 Scene：

```no
# noui/src/dv
# noui/src/components

root = cmp-root()
btn = cmp-button('点击')

cmp-add-child(root, btn)
dv-root(root)
dv-sync()
```

## 事件与帧循环

演示入口 `main.no` 展示最小主循环：

```no
!! {
    e = _noui-poll()
    ; 解码事件 → 更新状态

    (1 == _noui-should-quit()) -> { break }

    _noui-begin-frame(30, 30, 40, 255)
    ; 绘制指令
    _noui-end-frame()
    _noui-delay(16)
}
```

真实应用推荐用 `app.no` 封装：`app-init` / `app-window-create` / `app-frame` / `app-draw`。

## 颜色与几何约定

| 项 | 约定 |
| --- | --- |
| 颜色 | `0xRRGGBBAA`，例如 `0x4A90E2FF` |
| 尺寸 / 坐标 | 组件内部单位为 1/100 px（`cmp-set-sw(h, 16000)` = 160px） |
| FFI 标量 | `i32` / `i64` / `f64` / `str`，不传结构体 |
| 行注释 | `;`（不是 `//`，也不是语句分隔符） |

## 常用 API 速查

| 分类 | 函数 |
| --- | --- |
| 构造 | `cmp-label` / `cmp-button` / `cmp-input` / `cmp-table` / `cmp-root` … |
| 属性 | `cmp-set-text` / `-text2` / `-color` / `-value` / `-lay` / `-gap` / `-pad` |
| 结构 | `cmp-add-child` / `cmp-child` / `cmp-detach` / `cmp-parent-of` |
| 状态 | `cmp-valid` / `cmp-has` / `cmp-flag-set` / `cmp-flag-clear` |
| 帧 | `app-frame` / `app-draw` / `app-event-poll` |
