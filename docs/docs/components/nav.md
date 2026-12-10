---
sidebar_position: 3
---

# 导航

共 **10** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-tab

- kind：`C-TAB`
- 构造：`no-tab()`
- 能力：tabs, active

```no
h = no-tab()
no-set-color(h, 0x4A90E2FF)
```

## no-breadcrumb

- kind：`C-BREADCRUMB`
- 构造：`no-breadcrumb()`
- 能力：items, separator

```no
h = no-breadcrumb()
no-set-color(h, 0x4A90E2FF)
```

## no-sidebar

- kind：`C-SIDEBAR`
- 构造：`no-sidebar()`
- 能力：groups, collapsed

```no
h = no-sidebar()
no-set-color(h, 0x4A90E2FF)
```

## no-menu

- kind：`C-MENU`
- 构造：`no-menu()`
- 能力：items, open

```no
h = no-menu()
no-set-color(h, 0x4A90E2FF)
```

## no-pagination

- kind：`C-PAGINATION`
- 构造：`no-pagination(total i64)`
- 能力：page, total

```no
h = no-pagination(4)
no-set-color(h, 0x4A90E2FF)
```

## no-toolbar

- kind：`C-TOOLBAR`
- 构造：`no-toolbar()`
- 能力：items

```no
h = no-toolbar()
no-set-color(h, 0x4A90E2FF)
```

## no-title-bar

- kind：`C-TITLE-BAR`
- 构造：`no-title-bar(title str)`
- 能力：title, buttons

```no
h = no-title-bar('title')
no-set-color(h, 0x4A90E2FF)
```

## no-status-bar

- kind：`C-STATUS-BAR`
- 构造：`no-status-bar()`
- 能力：segments

```no
h = no-status-bar()
no-set-color(h, 0x4A90E2FF)
```

## no-command

- kind：`C-COMMAND`
- 构造：`no-command()`
- 能力：palette, query

```no
h = no-command()
no-set-color(h, 0x4A90E2FF)
```

## no-history

- kind：`C-HISTORY`
- 构造：`no-history()`
- 能力：entries, index

```no
h = no-history()
no-set-color(h, 0x4A90E2FF)
```
