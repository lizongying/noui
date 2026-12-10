---
sidebar_position: 1
---

# 基础与通用

共 **16** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-label

- kind：`C-LABEL`
- 构造：`no-label(text str)`
- 能力：text, color, size

```no
h = no-label('text')
no-set-color(h, 0x4A90E2FF)
```

## no-button

- kind：`C-BUTTON`
- 构造：`no-button(text str)`
- 能力：variant(primary/danger/ghost), disabled, click

```no
h = no-button('text')
no-set-color(h, 0x4A90E2FF)
```

## no-badge

- kind：`C-BADGE`
- 构造：`no-badge(text str)`
- 能力：color, dot

```no
h = no-badge('text')
no-set-color(h, 0x4A90E2FF)
```

## no-tag

- kind：`C-TAG`
- 构造：`no-tag(text str)`
- 能力：closable, color

```no
h = no-tag('text')
no-set-color(h, 0x4A90E2FF)
```

## no-icon

- kind：`C-ICON`
- 构造：`no-icon(name str)`
- 能力：name, size, color

```no
h = no-icon('name')
no-set-color(h, 0x4A90E2FF)
```

## no-kbd

- kind：`C-KBD`
- 构造：`no-kbd(key str)`
- 能力：key text

```no
h = no-kbd('key')
no-set-color(h, 0x4A90E2FF)
```

## no-link

- kind：`C-LINK`
- 构造：`no-link(text str)`
- 能力：href, underline

```no
h = no-link('text')
no-set-color(h, 0x4A90E2FF)
```

## no-separator

- kind：`C-SEPARATOR`
- 构造：`no-separator()`
- 能力：orientation

```no
h = no-separator()
no-set-color(h, 0x4A90E2FF)
```

## no-avatar

- kind：`C-AVATAR`
- 构造：`no-avatar(name str)`
- 能力：initials, color

```no
h = no-avatar('name')
no-set-color(h, 0x4A90E2FF)
```

## no-empty

- kind：`C-EMPTY`
- 构造：`no-empty(text str)`
- 能力：title, description

```no
h = no-empty('text')
no-set-color(h, 0x4A90E2FF)
```

## no-spinner

- kind：`C-SPINNER`
- 构造：`no-spinner()`
- 能力：speed

```no
h = no-spinner()
no-set-color(h, 0x4A90E2FF)
```

## no-marker

- kind：`C-MARKER`
- 构造：`no-marker(text str)`
- 能力：color

```no
h = no-marker('text')
no-set-color(h, 0x4A90E2FF)
```

## no-sprite

- kind：`C-SPRITE`
- 构造：`no-sprite(img i64)`
- 能力：Sprite 组件

```no
h = no-sprite(4)
no-set-color(h, 0x4A90E2FF)
```

## no-date-picker

- kind：`C-DATE-PICKER`
- 构造：`no-date-picker()`
- 能力：Date Picker 组件

```no
h = no-date-picker()
no-set-color(h, 0x4A90E2FF)
```

## no-editor

- kind：`C-EDITOR`
- 构造：`no-editor()`
- 能力：Editor 组件

```no
h = no-editor()
no-set-color(h, 0x4A90E2FF)
```

## no-dock-grab

- kind：`C-DOCK-GRAB`
- 构造：`no-dock-grab()`
- 能力：Dock Grab 组件

```no
h = no-dock-grab()
no-set-color(h, 0x4A90E2FF)
```
