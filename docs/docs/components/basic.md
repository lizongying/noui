---
sidebar_position: 1
---

# 基础与通用

共 **16** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-label

- kind：`C-LABEL`
- 构造：`cmp-label(text str)`
- 能力：text, color, size

```no
h = cmp-label('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-button

- kind：`C-BUTTON`
- 构造：`cmp-button(text str)`
- 能力：variant(primary/danger/ghost), disabled, click

```no
h = cmp-button('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-badge

- kind：`C-BADGE`
- 构造：`cmp-badge(text str)`
- 能力：color, dot

```no
h = cmp-badge('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-tag

- kind：`C-TAG`
- 构造：`cmp-tag(text str)`
- 能力：closable, color

```no
h = cmp-tag('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-icon

- kind：`C-ICON`
- 构造：`cmp-icon(name str)`
- 能力：name, size, color

```no
h = cmp-icon('name')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-kbd

- kind：`C-KBD`
- 构造：`cmp-kbd(key str)`
- 能力：key text

```no
h = cmp-kbd('key')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-link

- kind：`C-LINK`
- 构造：`cmp-link(text str)`
- 能力：href, underline

```no
h = cmp-link('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-separator

- kind：`C-SEPARATOR`
- 构造：`cmp-separator()`
- 能力：orientation

```no
h = cmp-separator()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-avatar

- kind：`C-AVATAR`
- 构造：`cmp-avatar(name str)`
- 能力：initials, color

```no
h = cmp-avatar('name')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-empty

- kind：`C-EMPTY`
- 构造：`cmp-empty(text str)`
- 能力：title, description

```no
h = cmp-empty('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-spinner

- kind：`C-SPINNER`
- 构造：`cmp-spinner()`
- 能力：speed

```no
h = cmp-spinner()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-marker

- kind：`C-MARKER`
- 构造：`cmp-marker(text str)`
- 能力：color

```no
h = cmp-marker('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-sprite

- kind：`C-SPRITE`
- 构造：`cmp-sprite(img i64)`
- 能力：Sprite 组件

```no
h = cmp-sprite(4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-date-picker

- kind：`C-DATE-PICKER`
- 构造：`cmp-date-picker()`
- 能力：Date Picker 组件

```no
h = cmp-date-picker()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-editor

- kind：`C-EDITOR`
- 构造：`cmp-editor()`
- 能力：Editor 组件

```no
h = cmp-editor()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-dock-grab

- kind：`C-DOCK-GRAB`
- 构造：`cmp-dock-grab()`
- 能力：Dock Grab 组件

```no
h = cmp-dock-grab()
cmp-set-color(h, 0x4A90E2FF)
```
