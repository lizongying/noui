---
sidebar_position: 1
---

# noui 简介

noui 是 [Nolang](https://github.com/lizongying/nolang) 生态的 GPUI 风格声明式 UI 框架：用 Nolang 实现内核与平台层，通过 `#{c}` FFI 直连 SDL3（底层 Metal / Vulkan），配合 `#{cstruct}` 布局声明；无 C shim。

- **90 个实现阶段**、**151 个无头测试档**，全量套件 CI 同路验证。
- **86 个组件**，覆盖基础、表单、导航、覆盖层、数据展示、布局六大类。
- **双渲染后端**：软件渲染器与 SDL_GPU；窗口、输入、文本、图片、多窗口齐备。
- **声明式视图层**：组件树 → Scene 指令池 → SDL3 绘制。
- **WASM 在线演示**：浏览器内运行组件渲染器，无需本地工具链（见 [WASM 演示](./wasm.md)）。

## 一句话安装

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
brew install llvm sdl3 sdl3_ttf          # macOS
cd noui && ./run.sh
```

## 作为 Nolang 依赖导入

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

```no
# 你的 view.no
# noui/src/components
# noui/src/dv

btn = no-button('Hello noui')
```

## 目录结构

```
noui/
├── workspace.noml          # 工作区根定义
├── noui/                   # 同名 Nolang 包
│   ├── main.no             # 演示入口（计数器窗口）
│   ├── package.noml        # 包清单（link-libs / 编译器版本）
│   ├── src/                # 内核 / 组件 / 声明式视图 / plat/ 平台层
│   └── tests/              # 151 档无头测试
├── docs/                   # 本站（Docusaurus）
└── .github/                # CI：测试 / 发版 / docs 部署
```
