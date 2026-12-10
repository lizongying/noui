---
sidebar_position: 6
---

# 布局 / 容器

共 **11** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-resizable

- kind：`C-RESIZABLE`
- 构造：`no-resizable()`
- 能力：panels, sizes, direction

```no
h = no-resizable()
no-set-color(h, 0x4A90E2FF)
```

## no-dock

- kind：`C-DOCK`
- 构造：`no-dock()`
- 能力：panels, tabs, splits

```no
h = no-dock()
no-set-color(h, 0x4A90E2FF)
```

## no-grid

- kind：`C-GRID`
- 构造：`no-grid(cols i64, rows i64)`
- 能力：cells, gaps

```no
h = no-grid(4, 4)
no-set-color(h, 0x4A90E2FF)
```

## no-text-node

- kind：`C-TEXT`
- 构造：`no-text-node(text str)`
- 能力：styled text runs

```no
h = no-text-node('text')
no-set-color(h, 0x4A90E2FF)
```

## no-theme

- kind：`C-THEME`
- 构造：`no-theme()`
- 能力：palette, size, mode

```no
h = no-theme()
no-set-color(h, 0x4A90E2FF)
```

## no-sizing

- kind：`C-SIZING`
- 构造：`no-sizing()`
- 能力：width, height, min/max

```no
h = no-sizing()
no-set-color(h, 0x4A90E2FF)
```

## no-styled

- kind：`C-STYLED`
- 构造：`no-styled()`
- 能力：base style container

```no
h = no-styled()
no-set-color(h, 0x4A90E2FF)
```

## no-root

- kind：`C-ROOT`
- 构造：`no-root()`
- 能力：root container

```no
h = no-root()
no-set-color(h, 0x4A90E2FF)
```

## no-window-ext

- kind：`C-WINDOW-EXT`
- 构造：`no-window-ext()`
- 能力：window options

```no
h = no-window-ext()
no-set-color(h, 0x4A90E2FF)
```

## no-searchable-list

- kind：`C-SEARCHABLE-LIST`
- 构造：`no-searchable-list()`
- 能力：query + items + filtered

```no
h = no-searchable-list()
no-set-color(h, 0x4A90E2FF)
```

## no-index-path

- kind：`C-INDEX-PATH`
- 构造：`no-index-path()`
- 能力：path segments

```no
h = no-index-path()
no-set-color(h, 0x4A90E2FF)
```
