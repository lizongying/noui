---
sidebar_position: 2
---

# 表单 / 输入

共 **15** 个组件。每个示例都可直接放入 Nolang 源文件（先导入 `# noui/src/components`）。

## cmp-checkbox

- kind：`C-CHECKBOX`
- 构造：`cmp-checkbox(text str)`
- 能力：checked, toggle

```no
h = cmp-checkbox('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-radio

- kind：`C-RADIO`
- 构造：`cmp-radio(text str)`
- 能力：selected, group

```no
h = cmp-radio('text')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-switch

- kind：`C-SWITCH`
- 构造：`cmp-switch()`
- 能力：on, toggle

```no
h = cmp-switch()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-input

- kind：`C-INPUT`
- 构造：`cmp-input(placeholder str)`
- 能力：value, focus, caret, text buffer, 语法高亮

```no
h = cmp-input('placeholder')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-textarea

- kind：`C-TEXTAREA`
- 构造：`cmp-textarea(placeholder str)`
- 能力：multiline value, 行几何 / 上下移光标, 视口

```no
h = cmp-textarea('placeholder')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-number-input

- kind：`C-NUMBER-INPUT`
- 构造：`cmp-number-input()`
- 能力：value, min, max, step, 吸附 / 提交

```no
h = cmp-number-input()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-otp-input

- kind：`C-OTP-INPUT`
- 构造：`cmp-otp-input(slots i64)`
- 能力：digits, slots, 活动槽 / 退格 / 灌入

```no
h = cmp-otp-input(4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-search

- kind：`C-SEARCH`
- 构造：`cmp-search()`
- 能力：query, clear, 右端清除区

```no
h = cmp-search()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-select

- kind：`C-SELECT`
- 构造：`cmp-select(placeholder str)`
- 能力：options, selected, open

```no
h = cmp-select('placeholder')
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-combobox

- kind：`C-COMBOBOX`
- 构造：`cmp-combobox()`
- 能力：query, options, selected, 匹配表 / 高亮 / 展开面板

```no
h = cmp-combobox()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-slider

- kind：`C-SLIDER`
- 构造：`cmp-slider(min i64, max i64)`
- 能力：value, step

```no
h = cmp-slider(4, 4)
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-stepper

- kind：`C-STEPPER`
- 构造：`cmp-stepper()`
- 能力：value, min, max, step, [−]/[+] 命中

```no
h = cmp-stepper()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-color-picker

- kind：`C-COLOR-PICKER`
- 构造：`cmp-color-picker()`
- 能力：rgba, hue

```no
h = cmp-color-picker()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-form

- kind：`C-FORM`
- 构造：`cmp-form()`
- 能力：fields container

```no
h = cmp-form()
cmp-set-color(h, 0x4A90E2FF)
```

## cmp-questionnaire

- kind：`C-QUESTIONNAIRE`
- 构造：`cmp-questionnaire()`
- 能力：questions

```no
h = cmp-questionnaire()
cmp-set-color(h, 0x4A90E2FF)
```
