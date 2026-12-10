---
sidebar_position: 1
---

# 组件目录

noui 提供 **86 个组件**，统一以 `no-*` 构造函数创建，返回 `i64` 句柄；属性通过 `no-set-*` 设置。

## 分类

| 分类 | 数量 | 文档 |
| --- | ---: | --- |
| 基础与通用 | 16 | [基础与通用](./basic.md) |
| 表单 / 输入 | 15 | [表单 / 输入](./form.md) |
| 导航 | 10 | [导航](./nav.md) |
| 覆盖层 / 反馈 | 18 | [覆盖层 / 反馈](./overlay.md) |
| 数据展示 | 16 | [数据展示](./data.md) |
| 布局 / 容器 | 11 | [布局 / 容器](./layout.md) |

## 通用 API

| 函数 | 说明 |
| --- | --- |
| `no-count()` | 当前组件实例数 |
| `no-set-text(h, s)` | 主文本 |
| `no-set-text2(h, s)` | 副文本 |
| `no-set-color(h, c)` | 颜色 `0xRRGGBBAA` |
| `no-set-value(h, v)` | 主数值 |
| `no-set-value2(h, v)` | 次数值 |
| `no-set-lay(h, v)` | 布局方向 |
| `no-set-gap(h, v)` | 间距（1/100 px） |
| `no-set-pad(h, v)` | 内边距 |
| `no-set-sw(h, v)` | 宽度（1/100 px） |
| `no-set-sh(h, v)` | 高度 |
| `no-add-child(parent, child)` | 挂子节点 |
| `no-child(parent, i)` | 取第 i 个子节点 |
| `no-detach(parent, child)` | 摘除子节点 |
| `no-flag-set(h, bit)` / `no-flag-clear(h, bit)` | 状态位 |

只读 getter 属于框架内部实现，名称以 `_no-` 开头（如 `_no-kind` / `_no-text` / `_no-color` / `_no-value` / `_no-lay` / `_no-gap` / `_no-pad` / `_no-sw` / `_no-sh` / `_no-valid` / `_no-has` / `_no-parent-of` / `_no-children` / `_no-scroll-*`），不是稳定公开 API。

完整权威清单见仓库 `noui/src/components-catalog.md`。
