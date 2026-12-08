---
sidebar_position: 1
---

# 组件目录

noui 提供 **86 个组件**，统一以 `cmp-*` 构造函数创建，返回 `i64` 句柄；属性通过 `cmp-set-*` 设置。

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
| `cmp-count()` | 当前组件实例数 |
| `cmp-kind(h)` | 组件 kind 常量 |
| `cmp-text(h)` / `cmp-set-text(h, s)` | 主文本 |
| `cmp-text2(h)` / `cmp-set-text2(h, s)` | 副文本 |
| `cmp-color(h)` / `cmp-set-color(h, c)` | 颜色 `0xRRGGBBAA` |
| `cmp-value(h)` / `cmp-set-value(h, v)` | 主数值 |
| `cmp-value2(h)` / `cmp-set-value2(h, v)` | 次数值 |
| `cmp-lay(h)` / `cmp-set-lay(h, v)` | 布局方向 |
| `cmp-gap(h)` / `cmp-set-gap(h, v)` | 间距（1/100 px） |
| `cmp-pad(h)` / `cmp-set-pad(h, v)` | 内边距 |
| `cmp-sw(h)` / `cmp-set-sw(h, v)` | 宽度（1/100 px） |
| `cmp-sh(h)` / `cmp-set-sh(h, v)` | 高度 |
| `cmp-add-child(parent, child)` | 挂子节点 |
| `cmp-child(parent, i)` | 取第 i 个子节点 |
| `cmp-detach(parent, child)` | 摘除子节点 |
| `cmp-valid(h)` | 句柄是否有效 |
| `cmp-flag-set(h, bit)` / `cmp-flag-clear(h, bit)` | 状态位 |

完整权威清单见仓库 `noui/src/components-catalog.md`。
