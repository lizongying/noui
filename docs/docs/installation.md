---
sidebar_position: 2
---

# 安装

## 1. 安装 Nolang 编译器

```bash
curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh
```

验证：

```bash
no version
```

编译器也可用环境变量显式指定：

```bash
NO=/path/to/no ./scripts/run-noui-tests.sh
```

noui 锁定编译器版本 `v0.4.51`（见 `noui/package.noml`）。

## 2. 系统依赖

### macOS

```bash
brew install llvm sdl3 sdl3_ttf
```

默认前缀 `/opt/homebrew`（Apple Silicon）。如遇头文件找不到，检查：

```bash
ls /opt/homebrew/include/SDL3/SDL.h
ls /opt/homebrew/include/SDL3_ttf/SDL_ttf.h
```

### Linux / Windows

- CI 通过 `zig` 交叉编译源码构建 SDL3 / SDL3_ttf / zlib；参见 `noui/scripts/build-cross.sh`。
- 发行版提供 6 平台 demo 资产（darwin / linux / windows × amd64 / arm64）与运行期 DLL。

## 3. 构建 C shim

```bash
cd noui
./build-shims.sh
```

产物位于 `noui/dist/`：

- `libnoui-shim.a`（SDL_Render + TTF）
- `libnoui-gpu-shim.a`（SDL_GPU）

## 4. 跑全量测试

```bash
./scripts/run-noui-tests.sh            # 全量 151 档
./scripts/run-noui-tests.sh tests/dv.no  # 单档
```

测试使用 dummy 视频 / 音频驱动 + 帧闸，无需真实窗口。

## 5. 运行窗口 demo

```bash
./run.sh
```

出现 480×320 计数窗口，点击 `-` / `+` 改数字，ESC 退出。

## 6. 在项目中引用 noui

从 GitHub Release 下载 AST 包并添加依赖：

```bash
no add noui:v0.1.10@github.com/lizongying/noui
```

在源码中导入模块（`#` 为 Nolang 的模块导入前缀）：

```no
# noui/src/components
# noui/src/dv
# noui/src/app

hello = cmp-label('Hello, noui')
```
