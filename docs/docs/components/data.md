---
sidebar_position: 5
---

# 数据展示

共 **16** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-table

- kind：`C-TABLE`
- 构造：`no-table(cols i64, rows i64)`
- 能力：cells, sort, selection

```no
h = no-table(4, 4)
no-set-color(h, 0x4A90E2FF)
```

## no-list

- kind：`C-LIST`
- 构造：`no-list()`
- 能力：items, selected

```no
h = no-list()
no-set-color(h, 0x4A90E2FF)
```

## no-virtual-list

- kind：`C-VIRTUAL-LIST`
- 构造：`no-virtual-list(len i64)`
- 能力：visible range, item height

```no
h = no-virtual-list(4)
no-set-color(h, 0x4A90E2FF)
```

## no-tree

- kind：`C-TREE`
- 构造：`no-tree()`
- 能力：nodes, expanded, selected

```no
h = no-tree()
no-set-color(h, 0x4A90E2FF)
```

## no-accordion

- kind：`C-ACCORDION`
- 构造：`no-accordion()`
- 能力：sections, expanded

```no
h = no-accordion()
no-set-color(h, 0x4A90E2FF)
```

## no-carousel

- kind：`C-CAROUSEL`
- 构造：`no-carousel()`
- 能力：slides, current

```no
h = no-carousel()
no-set-color(h, 0x4A90E2FF)
```

## no-chart

- kind：`C-CHART`
- 构造：`no-chart()`
- 能力：series, axes

```no
h = no-chart()
no-set-color(h, 0x4A90E2FF)
```

## no-plot

- kind：`C-PLOT`
- 构造：`no-plot()`
- 能力：points, scale

```no
h = no-plot()
no-set-color(h, 0x4A90E2FF)
```

## no-rating

- kind：`C-RATING`
- 构造：`no-rating(max i64)`
- 能力：value, max

```no
h = no-rating(4)
no-set-color(h, 0x4A90E2FF)
```

## no-description-list

- kind：`C-DESCRIPTION-LIST`
- 构造：`no-description-list()`
- 能力：pairs

```no
h = no-description-list()
no-set-color(h, 0x4A90E2FF)
```

## no-group-box

- kind：`C-GROUP-BOX`
- 构造：`no-group-box(title str)`
- 能力：title, children

```no
h = no-group-box('title')
no-set-color(h, 0x4A90E2FF)
```

## no-collapsible

- kind：`C-COLLAPSIBLE`
- 构造：`no-collapsible(title str)`
- 能力：open, title

```no
h = no-collapsible('title')
no-set-color(h, 0x4A90E2FF)
```

## no-diff

- kind：`C-DIFF`
- 构造：`no-diff()`
- 能力：old, new, hunks

```no
h = no-diff()
no-set-color(h, 0x4A90E2FF)
```

## no-highlighter

- kind：`C-HIGHLIGHTER`
- 构造：`no-highlighter(code str)`
- 能力：code, language

```no
h = no-highlighter('code')
no-set-color(h, 0x4A90E2FF)
```

## no-clipboard

- kind：`C-CLIPBOARD`
- 构造：`no-clipboard()`
- 能力：content

```no
h = no-clipboard()
no-set-color(h, 0x4A90E2FF)
```

## no-scroll

- kind：`C-SCROLL`
- 构造：`no-scroll()`
- 能力：offset, content size

```no
h = no-scroll()
no-set-color(h, 0x4A90E2FF)
```
