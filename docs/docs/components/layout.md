---
sidebar_position: 6
---

# 布局 / 容器

共 **11** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-resizable

- kind：`C-RESIZABLE`
- 构造：`cmp-resizable()`
- 能力：panels, sizes, direction

```no
h = cmp-resizable()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-dock

- kind：`C-DOCK`
- 构造：`cmp-dock()`
- 能力：panels, tabs, splits

```no
h = cmp-dock()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-grid

- kind：`C-GRID`
- 构造：`cmp-grid(cols i64, rows i64)`
- 能力：cells, gaps

```no
h = cmp-grid(4, 4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-text-node

- kind：`C-TEXT`
- 构造：`cmp-text-node(text str)`
- 能力：styled text runs

```no
h = cmp-text-node('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-theme

- kind：`C-THEME`
- 构造：`cmp-theme()`
- 能力：palette, size, mode

```no
h = cmp-theme()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-sizing

- kind：`C-SIZING`
- 构造：`cmp-sizing()`
- 能力：width, height, min/max

```no
h = cmp-sizing()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-styled

- kind：`C-STYLED`
- 构造：`cmp-styled()`
- 能力：base style container

```no
h = cmp-styled()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-root

- kind：`C-ROOT`
- 构造：`cmp-root()`
- 能力：root container

```no
h = cmp-root()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-window-ext

- kind：`C-WINDOW-EXT`
- 构造：`cmp-window-ext()`
- 能力：window options

```no
h = cmp-window-ext()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-searchable-list

- kind：`C-SEARCHABLE-LIST`
- 构造：`cmp-searchable-list()`
- 能力：query + items + filtered

```no
h = cmp-searchable-list()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-index-path

- kind：`C-INDEX-PATH`
- 构造：`cmp-index-path()`
- 能力：path segments

```no
h = cmp-index-path()
cmp-set-color(h, 0x4A90E2FF)
```
