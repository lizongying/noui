---
sidebar_position: 2
---

# 表单 / 输入

共 **15** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## no-checkbox

- kind：`C-CHECKBOX`
- 构造：`no-checkbox(text str)`
- 能力：checked, toggle

```no
h = no-checkbox('text')
no-set-color(h, 0x4A90E2FF)
```

## no-radio

- kind：`C-RADIO`
- 构造：`no-radio(text str)`
- 能力：selected, group

```no
h = no-radio('text')
no-set-color(h, 0x4A90E2FF)
```

## no-switch

- kind：`C-SWITCH`
- 构造：`no-switch()`
- 能力：on, toggle

```no
h = no-switch()
no-set-color(h, 0x4A90E2FF)
```

## no-input

- kind：`C-INPUT`
- 构造：`no-input(placeholder str)`
- 能力：value, focus, caret, text buffer, 语法高亮

```no
h = no-input('placeholder')
no-set-color(h, 0x4A90E2FF)
```

## no-textarea

- kind：`C-TEXTAREA`
- 构造：`no-textarea(placeholder str)`
- 能力：multiline value, 行几何 / 上下移光标, 视口

```no
h = no-textarea('placeholder')
no-set-color(h, 0x4A90E2FF)
```

## no-number-input

- kind：`C-NUMBER-INPUT`
- 构造：`no-number-input()`
- 能力：value, min, max, step, 吸附 / 提交

```no
h = no-number-input()
no-set-color(h, 0x4A90E2FF)
```

## no-otp-input

- kind：`C-OTP-INPUT`
- 构造：`no-otp-input(slots i64)`
- 能力：digits, slots, 活动槽 / 退格 / 灌入

```no
h = no-otp-input(4)
no-set-color(h, 0x4A90E2FF)
```

## no-search

- kind：`C-SEARCH`
- 构造：`no-search()`
- 能力：query, clear, 右端清除区

```no
h = no-search()
no-set-color(h, 0x4A90E2FF)
```

## no-select

- kind：`C-SELECT`
- 构造：`no-select(placeholder str)`
- 能力：options, selected, open

```no
h = no-select('placeholder')
no-set-color(h, 0x4A90E2FF)
```

## no-combobox

- kind：`C-COMBOBOX`
- 构造：`no-combobox()`
- 能力：query, options, selected, 匹配表 / 高亮 / 展开面板

```no
h = no-combobox()
no-set-color(h, 0x4A90E2FF)
```

## no-slider

- kind：`C-SLIDER`
- 构造：`no-slider(min i64, max i64)`
- 能力：value, step

```no
h = no-slider(4, 4)
no-set-color(h, 0x4A90E2FF)
```

## no-stepper

- kind：`C-STEPPER`
- 构造：`no-stepper()`
- 能力：value, min, max, step, [−]/[+] 命中

```no
h = no-stepper()
no-set-color(h, 0x4A90E2FF)
```

## no-color-picker

- kind：`C-COLOR-PICKER`
- 构造：`no-color-picker()`
- 能力：rgba, hue

```no
h = no-color-picker()
no-set-color(h, 0x4A90E2FF)
```

## no-form

- kind：`C-FORM`
- 构造：`no-form()`
- 能力：fields container

```no
h = no-form()
no-set-color(h, 0x4A90E2FF)
```

## no-questionnaire

- kind：`C-QUESTIONNAIRE`
- 构造：`no-questionnaire()`
- 能力：questions

```no
h = no-questionnaire()
no-set-color(h, 0x4A90E2FF)
```
