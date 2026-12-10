---
sidebar_position: 4
---

# 覆盖层 / 反馈

共 **18** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-dialog

- kind：`C-DIALOG`
- 构造：`no-dialog(title str)`
- 能力：open, title, actions

```no
h = no-dialog('title')
no-set-color(h, 0x4A90E2FF)
```

## no-popover

- kind：`C-POPOVER`
- 构造：`no-popover()`
- 能力：open, side, title, body

```no
h = no-popover()
no-set-color(h, 0x4A90E2FF)
```

## no-tooltip

- kind：`C-TOOLTIP`
- 构造：`no-tooltip(text str)`
- 能力：visible, text

```no
h = no-tooltip('text')
no-set-color(h, 0x4A90E2FF)
```

## no-hover-card

- kind：`C-HOVER-CARD`
- 构造：`no-hover-card()`
- 能力：visible, content

```no
h = no-hover-card()
no-set-color(h, 0x4A90E2FF)
```

## no-notification

- kind：`C-NOTIFICATION`
- 构造：`no-notification(text str)`
- 能力：level, timeout

```no
h = no-notification('text')
no-set-color(h, 0x4A90E2FF)
```

## no-alert

- kind：`C-ALERT`
- 构造：`no-alert(text str)`
- 能力：level, closable

```no
h = no-alert('text')
no-set-color(h, 0x4A90E2FF)
```

## no-message

- kind：`C-MESSAGE`
- 构造：`no-message(text str)`
- 能力：level

```no
h = no-message('text')
no-set-color(h, 0x4A90E2FF)
```

## no-message-scroller

- kind：`C-MESSAGE-SCROLLER`
- 构造：`no-message-scroller()`
- 能力：messages, scroll

```no
h = no-message-scroller()
no-set-color(h, 0x4A90E2FF)
```

## no-sheet

- kind：`C-SHEET`
- 构造：`no-sheet(title str)`
- 能力：open, side, title

```no
h = no-sheet('title')
no-set-color(h, 0x4A90E2FF)
```

## no-progress

- kind：`C-PROGRESS`
- 构造：`no-progress()`
- 能力：value, max, indeterminate

```no
h = no-progress()
no-set-color(h, 0x4A90E2FF)
```

## no-skeleton

- kind：`C-SKELETON`
- 构造：`no-skeleton()`
- 能力：lines, animated

```no
h = no-skeleton()
no-set-color(h, 0x4A90E2FF)
```

## no-shimmer

- kind：`C-SHIMMER`
- 构造：`no-shimmer()`
- 能力：duration, band, color, phase

```no
h = no-shimmer()
no-set-color(h, 0x4A90E2FF)
```

## no-bubble

- kind：`C-BUBBLE`
- 构造：`no-bubble(text str)`
- 能力：text, position

```no
h = no-bubble('text')
no-set-color(h, 0x4A90E2FF)
```

## no-speech

- kind：`C-SPEECH`
- 构造：`no-speech(text str)`
- 能力：text, lang

```no
h = no-speech('text')
no-set-color(h, 0x4A90E2FF)
```

## no-inspector

- kind：`C-INSPECTOR`
- 构造：`no-inspector()`
- 能力：target, fields

```no
h = no-inspector()
no-set-color(h, 0x4A90E2FF)
```

## no-window-border

- kind：`C-WINDOW-BORDER`
- 构造：`no-window-border()`
- 能力：radii, width

```no
h = no-window-border()
no-set-color(h, 0x4A90E2FF)
```

## no-native-menu

- kind：`C-NATIVE-MENU`
- 构造：`no-native-menu()`
- 能力：items

```no
h = no-native-menu()
no-set-color(h, 0x4A90E2FF)
```

## no-attachment

- kind：`C-ATTACHMENT`
- 构造：`no-attachment(name str)`
- 能力：name, size

```no
h = no-attachment('name')
no-set-color(h, 0x4A90E2FF)
```
