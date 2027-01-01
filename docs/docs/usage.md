---
sidebar_position: 3
---

# 用法

noui 的 UI 由三层组成：

```
组件树 (src/components.no)  →  Scene 指令池 (src/no-scene.no)  →  SDL3 绘制 (plat/ 平台层)
        ↑
   声明式视图 (src/dv.no)
```

## 命令式：直接构造组件

所有组件实例存在大写全局 SoA 池。底层 `no-*` 构造函数返回 `i64` 句柄，用 `ui()`
包成 `widget` 后即可写方法式链式调用；原有 `no-set-*` 自由函数仍然有效，两套写法
可混用（也为避免改动 151 个既有测试的调用约定）。

```no
# noui/src/components

; 创建一个按钮（ui-button('提交') 等价于 ui(no-button('提交'))）
btn = ui-button('提交')

; 颜色 0xRRGGBBAA
btn.set-color(0x4A90E2FF)

; 布局：LAY-ROW / LAY-COL
btn.set-lay(LAY-ROW)

; 尺寸（单位 1/100 px）
btn.set-sw(16000)
btn.set-sh(6400)

; 文本 / 数值
btn.set-text('确定')
btn.set-value(1)

; setter 返回 widget，可链式
btn.set-color(0x4A90E2FF).set-sw(16000).set-text('确定')
```

任意组件都能包装：`t = ui(no-table(3, 2))`；需要原始句柄时用 `btn.h`，例如
`no-set-sh(btn.h, 6400)`。方法清单见 [组件 API](./components/catalog.md)。

## 容器与子节点

```no
; 自由函数写法
root = no-root()
panel = no-group-box('设置')
child = no-label('亮度')

no-add-child(panel, child)
no-add-child(root, panel)

; 等价的方法式写法
root = ui-root()
panel = ui(no-group-box('设置'))
child = ui-label('亮度')

panel.add-child(child)
root.add-child(panel)
```

## 复杂组件：填数据池

带多行数据的组件（table / tree / list / breadcrumb 等）用「先 add、再 set」的池式 API：

```no
table = no-table(3, 2)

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

root = no-root()
btn = no-button('点击')

no-add-child(root, btn)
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
| 尺寸 / 坐标 | 组件内部单位为 1/100 px（`no-set-sw(h, 16000)` = 160px） |
| FFI 标量 | `i32` / `i64` / `f64` / `str`，不传结构体 |
| 行注释 | `;`（不是 `//`，也不是语句分隔符） |

## 常用 API 速查

| 分类 | 函数 |
| --- | --- |
| 方法式 | `ui(h)` / `ui-button` / `ui-label` / `ui-root` / `ui-input`；`widget.set-*` / `.text()` / `.color()` / `.add-child()`；`.h` 取回原始句柄 |
| 构造 | `no-label` / `no-button` / `no-input` / `no-table` / `no-root` … |
| 属性 | `no-set-text` / `-text2` / `-color` / `-value` / `-lay` / `-gap` / `-pad` |
| 结构 | `no-add-child` / `no-child` / `no-detach`；内部只读 `_no-parent-of` |
| 状态 | `no-flag-set` / `no-flag-clear`；内部只读 `_no-valid` / `_no-has` |
| 帧 | `app-frame` / `app-draw` / `app-event-poll` |
