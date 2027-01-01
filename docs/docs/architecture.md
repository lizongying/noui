---
sidebar_position: 2
---

# 架构

## 纵切面

noui 是 GPUI 风格 UI 框架的可运行纵切面，而非完整 GUI 工具包：

```
声明式视图 (dv.no)
        │  dv-sync()
        ▼
组件树 (components.no)  ──  SoA 全局池（大写变量）
        │  no-scene.no 生成指令
        ▼
Scene 指令池（矩形 / 文本 / 图片 / 裁剪）
        │  app.no 打包为 FFI 标量调用
        ▼
平台层 (src/plat/)  ──  SDL3 Render 或 SDL_GPU（SDL 直连 FFI + #{cstruct} 布局声明）
        ▼
窗口 / 输入 / 字体 / 图片（Metal / Vulkan）
```

## 关键约束（已实测）

- 全部组件实例存于**大写全局 SoA 池**；小写顶层数据被函数引用会触发四档命名硬错误。
- 不支持 vec-of-struct → 每个字段一个平行数组。
- 计数自增用 `n + 1: { ok -> it -> n }` 解包，循环内 `#{overflow}` 不稳。
- guard 用 `(cond) -> { }`；`(cond) { }` 是 while，误用即死循环。
- 跨 `#` 模块的函数内 `vec.push` 会失败 → 组件库收敛在单文件 `components.no`。
- MIR 后端无法在函数内访问全局 vec → UI 状态用标量全局变量 + 顶层主循环管理。

## FFI 边界

FFI 只传标量 / str，不传结构体：

```no
#{c}
_noui-draw-rect = (x f64, y f64, w f64, h f64, r i32, g i32, b i32, a i32)
_noui-font-draw = (x f64, y f64, r i32, g i32, b i32, a i32, text str)
```

Nolang 平台层（`noui/src/plat/*.no`）负责：

- PNG 解码为 ABGR8888（软件读回与 RGBA 字节序一致）
- 软件文字纹理缓存（同窗同色同串，LRU 256）
- GPU 纹理延迟释放与裁剪
- 字体候选清单 + DPI 重开
- 多窗口稀疏槽位与关闭请求透传

## 文件索引

| 文件 | 职责 |
| --- | --- |
| `noui/main.no` | 计数器 demo 入口 |
| `noui/src/app.no` | 平台 FFI 包装与帧循环 |
| `noui/src/components.no` | 86 个组件统一 API（SoA 池） |
| `noui/src/no-scene.no` | 组件树 → Scene 指令 |
| `noui/src/dv.no` | 声明式视图层 |
| `noui/src/entity.no` | 实体订阅 / 退订 / 销毁 |
| `noui/src/geom.no` | 几何辅助 |
| `noui/src/plat/` | SDL 直连层（sdl / gpu / native / abi，纯 Nolang） |
| `noui/tests/` | 151 档无头测试 |
