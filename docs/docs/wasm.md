---
sidebar_position: 1
---

# WASM 演示

[在线演示](/demo) 在浏览器里运行 noui 的组件渲染器，无需本地安装 Nolang 编译器、SDL3 或 clang。

## 设计

noui 本体依赖 SDL3 与 Nolang 平台层，浏览器没有原生窗口系统。演示采用「同构 FFI」思路：

```
 noui-demo.wasm (C, Zig freestanding)        浏览器 JS
 ─────────────────────────────────────    ─────────────────
 noui_clear(color)                  →      Canvas 2D fillRect
 noui_rect(x,y,w,h,color)           →      Canvas 2D fillRect
 noui_text(x,y,size,color)          →      Canvas 2D fillText
            ↑ 标量 / 颜色 0xRRGGBBAA
```

模块只导出标量函数与线性内存：

| 导出 | 用途 |
| --- | --- |
| `render()` | 发出当前组件的绘制指令 |
| `set_component(id)` / `component()` | 切换 / 查询组件（0–85，全部 86 个） |
| `set_shape(s)` / `shape()` | 切换 / 查询视觉族（0–20） |
| `click(x, y)` | 命中测试并更新状态 |
| `set_value(v)` / `value()` | 主数值 |
| `toggle()` | 开关 / 勾选状态 |
| `text_buf()` / `set_text_len(n)` | 标题文本缓冲区 |
| `text2_buf()` / `set_text2_len(n)` | 脚注文本缓冲区 |

## 全部 86 个组件

演示页从 `src/data/components.json` 读取全部 86 个组件，支持分类筛选与搜索。
每个组件带一个 `shape` 字段（0–20），映射到 WASM 模块的一个视觉族：

| shape | 视觉族 | 代表组件 |
| --- | --- | --- |
| 0 | 文本 | label / marker / text-node |
| 1 | 按钮 | button |
| 2 | 标签 | badge / tag / kbd / breadcrumb |
| 3 | 勾选 | checkbox / radio |
| 4 | 开关 | switch |
| 5 | 输入 | input / textarea / select / search |
| 6 | 条 | slider / progress / skeleton / shimmer |
| 7 | 柱状图 | chart |
| 8 | 网格 | table / grid |
| 9 | 图标 | icon / avatar / sprite |
| 10 | 转圈 | spinner |
| 11 | 单元 | tab / pagination / rating / stepper |
| 12 | 横幅 | alert / message / notification |
| 13 | 面板 | form / group-box / dock / root |
| 14 | 行列表 | list / tree / accordion / inspector |
| 15 | 覆盖层 | dialog / popover / sheet / command |
| 16 | 代码 | editor / highlighter / diff |
| 17 | 选择器 | color-picker / date-picker |
| 18 | 小卡 | attachment / bubble / clipboard |
| 19 | 分隔 | separator / dock-grab |
| 20 | 折线 | plot |

## 本地构建

需要 Zig 0.14+（本机实测 0.17）：

```bash
cd docs
./wasm/build.sh
# built ./static/wasm/noui-demo.wasm (27233 bytes)
```

用 Node 快速验证：

```bash
node -e "
const fs=require('fs');
WebAssembly.instantiate(fs.readFileSync('static/wasm/noui-demo.wasm'),{env:{
  noui_clear(){},noui_rect(){},noui_text(){}
}}).then(({instance:e})=>{
  e.exports.set_component(5); e.exports.set_shape(6);
  e.exports.set_value(42); e.exports.render();
  console.log(e.exports.click(240,180), e.exports.value());
});"
```

## 与真实 noui 的关系

- 演示复刻了 noui 的**绘制 FFI 形态**（标量参数、颜色编码、组件 id），后端换成 Canvas 2D。
- 组件视觉由 `docs/wasm/noui-demo.c` 直接绘制；真实应用的组件由 `noui/src/components.no` 构造、
  `no-scene.no` 生成指令，再交给 `noui/src/plat/` 平台层。
- 调用代码示例来自 `noui/src/components.no` 的实际构造函数。
- 完整窗口 demo 仍需本地构建：[安装](./installation.md)。

## 为什么不用 Emscripten

- Nolang 编译器只支持 `wasm32-wasi`（服务器侧 WASI），没有 `wasm32-emscripten` 目标。
- SDL3 的 Emscripten 移植需要额外 ports 与较大运行时；Zig freestanding 产出 10 KB 模块，
  更适合文档站点内嵌。
- 若日后需要完整 SDL3-in-browser，可另起 Emscripten 构建，本站的 FFI 边界设计可直接复用。
