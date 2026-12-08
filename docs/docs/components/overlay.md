---
sidebar_position: 4
---

# 覆盖层 / 反馈

共 **18** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-dialog

- kind：`C-DIALOG`
- 构造：`cmp-dialog(title str)`
- 能力：open, title, actions

```no
h = cmp-dialog('title')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-popover

- kind：`C-POPOVER`
- 构造：`cmp-popover()`
- 能力：open, side, title, body

```no
h = cmp-popover()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-tooltip

- kind：`C-TOOLTIP`
- 构造：`cmp-tooltip(text str)`
- 能力：visible, text

```no
h = cmp-tooltip('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-hover-card

- kind：`C-HOVER-CARD`
- 构造：`cmp-hover-card()`
- 能力：visible, content

```no
h = cmp-hover-card()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-notification

- kind：`C-NOTIFICATION`
- 构造：`cmp-notification(text str)`
- 能力：level, timeout

```no
h = cmp-notification('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-alert

- kind：`C-ALERT`
- 构造：`cmp-alert(text str)`
- 能力：level, closable

```no
h = cmp-alert('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-message

- kind：`C-MESSAGE`
- 构造：`cmp-message(text str)`
- 能力：level

```no
h = cmp-message('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-message-scroller

- kind：`C-MESSAGE-SCROLLER`
- 构造：`cmp-message-scroller()`
- 能力：messages, scroll

```no
h = cmp-message-scroller()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-sheet

- kind：`C-SHEET`
- 构造：`cmp-sheet(title str)`
- 能力：open, side, title

```no
h = cmp-sheet('title')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-progress

- kind：`C-PROGRESS`
- 构造：`cmp-progress()`
- 能力：value, max, indeterminate

```no
h = cmp-progress()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-skeleton

- kind：`C-SKELETON`
- 构造：`cmp-skeleton()`
- 能力：lines, animated

```no
h = cmp-skeleton()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-shimmer

- kind：`C-SHIMMER`
- 构造：`cmp-shimmer()`
- 能力：duration, band, color, phase

```no
h = cmp-shimmer()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-bubble

- kind：`C-BUBBLE`
- 构造：`cmp-bubble(text str)`
- 能力：text, position

```no
h = cmp-bubble('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-speech

- kind：`C-SPEECH`
- 构造：`cmp-speech(text str)`
- 能力：text, lang

```no
h = cmp-speech('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-inspector

- kind：`C-INSPECTOR`
- 构造：`cmp-inspector()`
- 能力：target, fields

```no
h = cmp-inspector()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-window-border

- kind：`C-WINDOW-BORDER`
- 构造：`cmp-window-border()`
- 能力：radii, width

```no
h = cmp-window-border()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-native-menu

- kind：`C-NATIVE-MENU`
- 构造：`cmp-native-menu()`
- 能力：items

```no
h = cmp-native-menu()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-attachment

- kind：`C-ATTACHMENT`
- 构造：`cmp-attachment(name str)`
- 能力：name, size

```no
h = cmp-attachment('name')
cmp-set-color(h, 0x4A90E2FF)
```
