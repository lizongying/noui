#!/bin/sh
# noui 组件 Dashboard 一键构建 + 运行
# 展示全部真实组件，分类分组，滚轮浏览，点击交互，ESC 退出。
set -e

W=$(cd "$(dirname "$0")" && pwd)
NO=${NO:-$(command -v no 2>/dev/null || true)}
if [ -z "$NO" ] && [ -x "$(cd "$W/.." 2>/dev/null && pwd)/bin/no" ]; then
  NO=$(cd "$W/.." && pwd)/bin/no
fi
if [ -z "$NO" ] || [ ! -x "$NO" ]; then
  echo "找不到编译器 no：请安装到 PATH 或设置 NO=<路径>" >&2
  exit 2
fi
SDL_LIB=/opt/homebrew/opt/sdl3/lib
TTF_LIB=/opt/homebrew/opt/sdl3_ttf/lib
export PATH="/opt/homebrew/bin:/opt/homebrew/opt/llvm/bin:$PATH"

echo "[1/3] 编译 C shim"
chmod +x "$W/build-shims.sh"
"$W/build-shims.sh"

echo "[2/3] 构建组件 Dashboard"
chmod +x "$W/ccwrap.sh"
cd "$W"
"$NO" build -cc "$W/ccwrap.sh" -o dist/dashboard dashboard.no

echo "[3/3] 运行（滚轮浏览，点击组件交互，ESC 退出）"
export DYLD_LIBRARY_PATH="$SDL_LIB:$TTF_LIB:$DYLD_LIBRARY_PATH"
"$W/dist/dashboard"
