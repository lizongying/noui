#!/bin/sh
# -cc 链接包装器：注入 sdl3/sdl3_ttf 的 -I/-L 路径
# 路径基于脚本自身位置计算，移动工程目录后无需修改。
# 三个前缀可用环境变量覆盖（Linux CI / 非 homebrew 安装 / 自编译 SDL）：
#   NOUI_LLVM_PREFIX      默认 /opt/homebrew/opt/llvm
#   NOUI_SDL3_PREFIX      默认 /opt/homebrew/opt/sdl3
#   NOUI_SDL3_TTF_PREFIX  默认 /opt/homebrew/opt/sdl3_ttf
W=$(cd "$(dirname "$0")" && pwd)
LLVM_PREFIX=${NOUI_LLVM_PREFIX:-/opt/homebrew/opt/llvm}
SDL3_PREFIX=${NOUI_SDL3_PREFIX:-/opt/homebrew/opt/sdl3}
TTF_PREFIX=${NOUI_SDL3_TTF_PREFIX:-/opt/homebrew/opt/sdl3_ttf}
NC_LIB=""
[ -d "$W/../nocode/lib" ] && NC_LIB="-L$W/../nocode/lib"
exec "$LLVM_PREFIX/bin/clang" \
  -I"$SDL3_PREFIX/include" \
  -I"$TTF_PREFIX/include" \
  -L"$SDL3_PREFIX/lib" \
  -L"$TTF_PREFIX/lib" \
  $NC_LIB \
  "$@"
