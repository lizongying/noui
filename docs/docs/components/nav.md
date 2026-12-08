---
sidebar_position: 3
---

# 导航

共 **10** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-tab

- kind：`C-TAB`
- 构造：`cmp-tab()`
- 能力：tabs, active

```no
h = cmp-tab()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-breadcrumb

- kind：`C-BREADCRUMB`
- 构造：`cmp-breadcrumb()`
- 能力：items, separator

```no
h = cmp-breadcrumb()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-sidebar

- kind：`C-SIDEBAR`
- 构造：`cmp-sidebar()`
- 能力：groups, collapsed

```no
h = cmp-sidebar()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-menu

- kind：`C-MENU`
- 构造：`cmp-menu()`
- 能力：items, open

```no
h = cmp-menu()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-pagination

- kind：`C-PAGINATION`
- 构造：`cmp-pagination(total i64)`
- 能力：page, total

```no
h = cmp-pagination(4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-toolbar

- kind：`C-TOOLBAR`
- 构造：`cmp-toolbar()`
- 能力：items

```no
h = cmp-toolbar()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-title-bar

- kind：`C-TITLE-BAR`
- 构造：`cmp-title-bar(title str)`
- 能力：title, buttons

```no
h = cmp-title-bar('title')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-status-bar

- kind：`C-STATUS-BAR`
- 构造：`cmp-status-bar()`
- 能力：segments

```no
h = cmp-status-bar()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-command

- kind：`C-COMMAND`
- 构造：`cmp-command()`
- 能力：palette, query

```no
h = cmp-command()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-history

- kind：`C-HISTORY`
- 构造：`cmp-history()`
- 能力：entries, index

```no
h = cmp-history()
cmp-set-color(h, 0x4A90E2FF)
```
