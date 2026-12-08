---
sidebar_position: 5
---

# 数据展示

共 **16** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-table

- kind：`C-TABLE`
- 构造：`cmp-table(cols i64, rows i64)`
- 能力：cells, sort, selection

```no
h = cmp-table(4, 4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-list

- kind：`C-LIST`
- 构造：`cmp-list()`
- 能力：items, selected

```no
h = cmp-list()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-virtual-list

- kind：`C-VIRTUAL-LIST`
- 构造：`cmp-virtual-list(len i64)`
- 能力：visible range, item height

```no
h = cmp-virtual-list(4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-tree

- kind：`C-TREE`
- 构造：`cmp-tree()`
- 能力：nodes, expanded, selected

```no
h = cmp-tree()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-accordion

- kind：`C-ACCORDION`
- 构造：`cmp-accordion()`
- 能力：sections, expanded

```no
h = cmp-accordion()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-carousel

- kind：`C-CAROUSEL`
- 构造：`cmp-carousel()`
- 能力：slides, current

```no
h = cmp-carousel()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-chart

- kind：`C-CHART`
- 构造：`cmp-chart()`
- 能力：series, axes

```no
h = cmp-chart()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-plot

- kind：`C-PLOT`
- 构造：`cmp-plot()`
- 能力：points, scale

```no
h = cmp-plot()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-rating

- kind：`C-RATING`
- 构造：`cmp-rating(max i64)`
- 能力：value, max

```no
h = cmp-rating(4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-description-list

- kind：`C-DESCRIPTION-LIST`
- 构造：`cmp-description-list()`
- 能力：pairs

```no
h = cmp-description-list()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-group-box

- kind：`C-GROUP-BOX`
- 构造：`cmp-group-box(title str)`
- 能力：title, children

```no
h = cmp-group-box('title')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-collapsible

- kind：`C-COLLAPSIBLE`
- 构造：`cmp-collapsible(title str)`
- 能力：open, title

```no
h = cmp-collapsible('title')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-diff

- kind：`C-DIFF`
- 构造：`cmp-diff()`
- 能力：old, new, hunks

```no
h = cmp-diff()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-highlighter

- kind：`C-HIGHLIGHTER`
- 构造：`cmp-highlighter(code str)`
- 能力：code, language

```no
h = cmp-highlighter('code')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-clipboard

- kind：`C-CLIPBOARD`
- 构造：`cmp-clipboard()`
- 能力：content

```no
h = cmp-clipboard()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-scroll

- kind：`C-SCROLL`
- 构造：`cmp-scroll()`
- 能力：offset, content size

```no
h = cmp-scroll()
cmp-set-color(h, 0x4A90E2FF)
```
