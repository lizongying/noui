#!/usr/bin/env bash
# 交叉编译 noui demo：darwin/arm64（原生）+ linux/amd64 + windows/amd64（zig 交叉）。
#
# 背景：noui demo 直接调用 SDL3/SDL3_ttf 的 C shim，不是纯 Nolang 程序，
#       无法像 notools 那样用 build-nolang action 直接交叉。这里用 zig 做 C 交叉：
#   - macOS：brew 装 LLVM/SDL3/TTF，build-shims.sh 编出两个 shim（含 GPU/MSL），
#             ccwrap.sh 用 homebrew clang 编 Render demo。
#   - Linux ：从源码交叉编 SDL3 + SDL_ttf(vendored freetype/harfbuzz) + zlib 静态库，
#             zig cc 编 shim，no build -cc <wrapper> -target x86_64-linux-gnu 编 demo。
#             注意 Linux 无 X11/Wayland（SDL_UNIX_CONSOLE_BUILD=ON，dummy/offscreen 驱动），
#             GPU 后端是 macOS/MSL 专属，故 Linux/Windows demo 去掉 noui-gpu-shim 链接。
#   - Windows：下载 SDL3/SDL3_ttf 的 mingw 预编译包，zig 交叉编 shim 与 demo。
#
# 产物（相对 noui/dist/）：
#   noui-demo-darwin-arm64-<ver> / noui-demo-linux-amd64-<ver> / noui-demo-windows-amd64-<ver>.exe
#   libnoui-shim.a / libnoui-gpu-shim.a（macOS 原生，含 GPU）
#
# 关键坑（实测）：
#   - Nolang 的 -cc 必须是可执行 wrapper 路径；它给 wrapper 传 "-x ir <file>.ll"，
#     而 zig cc 不认 "ir" 这个 language token（靠 .ll 扩展名识别），wrapper 需过滤掉 "-x ir"。
#   - zig 0.17 的 CMake 交叉：CMAKE_C/CXX_COMPILER 必须是不带空格参数的 wrapper 脚本；
#     CMAKE_AR/RANLIB 同理。harfbuzz 是 C++，必须设置 CMAKE_CXX_COMPILER=zig c++。
#   - SDL3 CMake 交叉会误探测到 macOS homebrew 的 libusb 静态库而报错，需 -DSDL_HIDAPI=OFF。
#   - SDL_ttf vendored 依赖需要 git submodule（codeload tar 不含），并关掉 plutosvg。
set -euo pipefail

# 有些环境把 https://github.com/ 用 insteadOf 重写成 ssh（无交互时会卡在 host key 确认）。
# 用 GIT_CONFIG_COUNT 环境变量对所有 git 子进程生效，强制走 https。
export GIT_CONFIG_COUNT=1
export GIT_CONFIG_KEY_0=url.https://github.com/.insteadOf
export GIT_CONFIG_VALUE_0=https://github.com/

W=$(cd "$(dirname "$0")/.." && pwd)         # noui 包根目录
VER="${1:-dev}"
WORK="${CROSS_WORK_DIR:-$W/dist/.cross}"    # 中间产物（.gitignore 已忽略 dist/）
DIST="$W/dist"
ZIG="${ZIG:-$(command -v zig)}"

SDL3_TAG="release-3.4.20"
SDLTTF_TAG="release-3.2.2"
ZLIB_TAG="v1.3.1"

mkdir -p "$WORK" "$DIST"

say() { echo "[cross] $*"; }

need() { command -v "$1" >/dev/null 2>&1 || { echo "[cross] 缺少工具: $1" >&2; exit 1; }; }
need curl
need git
need cmake
need "$ZIG"
"$ZIG" version

# ─────────────────────────────────────────────────────────────────────────────
# 通用：写 zig cc/c++/ar/ranlib wrapper + CMake toolchain 文件
# ─────────────────────────────────────────────────────────────────────────────
make_zig_wrappers() {
    local name="$1" target="$2"
    local dir="$WORK/$name"
    mkdir -p "$dir/bin"
    cat > "$dir/bin/cc" <<EOF
#!/bin/sh
exec "$ZIG" cc --target=$target "\$@"
EOF
    cat > "$dir/bin/cxx" <<EOF
#!/bin/sh
exec "$ZIG" c++ --target=$target "\$@"
EOF
    cat > "$dir/bin/ar" <<EOF
#!/bin/sh
exec "$ZIG" ar "\$@"
EOF
    cat > "$dir/bin/ranlib" <<EOF
#!/bin/sh
exec "$ZIG" ranlib "\$@"
EOF
    chmod +x "$dir/bin/cc" "$dir/bin/cxx" "$dir/bin/ar" "$dir/bin/ranlib"
    local system processor
    case "$target" in
        x86_64-linux-*)   system=Linux;   processor=x86_64;;
        x86_64-windows-*) system=Windows; processor=x86_64;;
        *) echo "[cross] 未支持的 target: $target" >&2; exit 1;;
    esac
    cat > "$dir/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME $system)
set(CMAKE_SYSTEM_PROCESSOR $processor)
set(CMAKE_C_COMPILER "$dir/bin/cc")
set(CMAKE_CXX_COMPILER "$dir/bin/cxx")
set(CMAKE_AR "$dir/bin/ar")
set(CMAKE_RANLIB "$dir/bin/ranlib")
EOF
}

# ─────────────────────────────────────────────────────────────────────────────
# 源码下载（codeload 对 tar 稳定；SDL_ttf 的 vendored 依赖需 git submodule）
# ─────────────────────────────────────────────────────────────────────────────
fetch_sdl3_src() {
    local dir="$WORK/sdl3-src"
    [ -f "$dir/CMakeLists.txt" ] && return
    say "下载 SDL3 源码 ($SDL3_TAG)"
    mkdir -p "$dir"
    curl -fsSL "https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/$SDL3_TAG" \
        | tar xzf - -C "$dir" --strip-components=1
}

fetch_sdlttf_src() {
    local dir="$WORK/sdlttf-src"
    [ -f "$dir/CMakeLists.txt" ] && [ -f "$dir/external/freetype/CMakeLists.txt" ] && return
    say "下载 SDL_ttf 源码 + vendored 依赖 ($SDLTTF_TAG)"
    rm -rf "$dir"
    git clone --depth 1 --branch "$SDLTTF_TAG" https://github.com/libsdl-org/SDL_ttf.git "$dir"
    git -C "$dir" submodule update --init external/freetype external/harfbuzz
}

fetch_zlib_src() {
    local dir="$WORK/zlib-src"
    [ -f "$dir/CMakeLists.txt" ] && return
    say "下载 zlib 源码 ($ZLIB_TAG)"
    mkdir -p "$dir"
    curl -fsSL "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/$ZLIB_TAG" \
        | tar xzf - -C "$dir" --strip-components=1
}

# ─────────────────────────────────────────────────────────────────────────────
# Linux/amd64：源码交叉编全套依赖 + shim + demo
# ─────────────────────────────────────────────────────────────────────────────
build_linux() {
    local target=x86_64-linux-gnu
    say "准备 Linux 交叉工具链"
    make_zig_wrappers linux "$target"
    local B="$WORK/linux" TC="$WORK/linux/toolchain.cmake"

    fetch_sdl3_src
    fetch_sdlttf_src
    fetch_zlib_src

    say "交叉编 SDL3 (Linux 静态库, dummy/offscreen)"
    cmake -S "$WORK/sdl3-src" -B "$B/sdl3-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_UNIX_CONSOLE_BUILD=ON \
        -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_HIDAPI=OFF \
        -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/sdl3-build" --target SDL3-static -j4 >/dev/null

    say "交叉编 zlib (Linux 静态库)"
    cmake -S "$WORK/zlib-src" -B "$B/zlib-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" -j4 >/dev/null

    say "交叉编 SDL_ttf + vendored freetype/harfbuzz (Linux 静态库)"
    cmake -S "$WORK/sdlttf-src" -B "$B/ttf-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" \
        -DSDL3_DIR="$B/sdl3-build" \
        -DSDLTTF_VENDORED=ON -DSDLTTF_PLUTOSVG=OFF \
        -DBUILD_SHARED_LIBS=OFF -DSDLTTF_SAMPLES=OFF -DSDLTTF_INSTALL=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/ttf-build" --target SDL3_ttf-static -j4 >/dev/null

    say "交叉编 noui shim (Linux)"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$WORK/sdl3-src/include" -I"$WORK/sdlttf-src/include" \
        "$W/src/shim/shim.c" -o "$B/shim.o"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$WORK/zlib-src" -I"$B/zlib-build" \
        "$W/src/shim/img_png.c" -o "$B/img_png.o"
    mkdir -p "$B/libs"
    "$ZIG" ar rcs "$B/libs/libnoui-shim.a" "$B/shim.o" "$B/img_png.o"

    # no build 的 cc wrapper：注入库路径 + 过滤 "-x ir"（zig cc 不认该 token）
    cat > "$B/ccwrap" <<EOF
#!/bin/sh
args=""
prev=""
for a in "\$@"; do
  if [ "\$prev" = "-x" ] && [ "\$a" = "ir" ]; then prev=""; continue; fi
  if [ "\$a" = "-x" ]; then prev="-x"; continue; fi
  prev=""
  args="\$args \"\$a\""
done
eval exec "$ZIG" cc --target=$target \\
  -L"$B/libs" -L"$B/sdl3-build" -L"$B/ttf-build" \\
  -L"$B/ttf-build/external/freetype" -L"$B/ttf-build/external/harfbuzz" \\
  -L"$B/zlib-build" \\
  \$args
EOF
    chmod +x "$B/ccwrap"

    say "编 Linux demo（临时去掉 GPU shim 链接）"
    local pkg="$B/pkg"
    rm -rf "$pkg"; cp -R "$W" "$pkg"
    python3 - "$pkg/package.noml" <<'PY'
import sys
p=sys.argv[1]; s=open(p).read()
s=s.replace("'noui-gpu-shim', ", "")
open(p,'w').write(s)
PY
    ( cd "$pkg" && no build -cc "$B/ccwrap" -target "$target" -o "$DIST/noui-demo-linux-amd64-$VER" . )
    file "$DIST/noui-demo-linux-amd64-$VER"
}

# ─────────────────────────────────────────────────────────────────────────────
# Windows/amd64：mingw 预编译包 + zig 交叉 shim + demo
# ─────────────────────────────────────────────────────────────────────────────
build_windows() {
    local target=x86_64-windows-gnu
    say "准备 Windows 交叉工具链"
    make_zig_wrappers windows "$target"
    local B="$WORK/windows" TC="$WORK/windows/toolchain.cmake"
    mkdir -p "$B/sdl3" "$B/ttf" "$B/zlib" "$B/libs"

    say "下载 SDL3 / SDL3_ttf mingw 预编译包 + zlib 源码"
    # 已解压过则跳过下载（本地复跑/CI 缓存友好）
    if [ ! -f "$B/sdl3/x86_64-w64-mingw32/include/SDL3/SDL.h" ]; then
        curl -fsSL -o "$B/sdl3.tar.gz" \
            "https://github.com/libsdl-org/SDL/releases/download/$SDL3_TAG/SDL3-devel-${SDL3_TAG#release-}-mingw.tar.gz"
        tar xzf "$B/sdl3.tar.gz" -C "$B/sdl3" --strip-components=1
    fi
    if [ ! -f "$B/ttf/x86_64-w64-mingw32/include/SDL3_ttf/SDL_ttf.h" ]; then
        curl -fsSL -o "$B/ttf.tar.gz" \
            "https://github.com/libsdl-org/SDL_ttf/releases/download/$SDLTTF_TAG/SDL3_ttf-devel-${SDLTTF_TAG#release-}-mingw.tar.gz"
        tar xzf "$B/ttf.tar.gz" -C "$B/ttf" --strip-components=1
    fi

    fetch_zlib_src
    say "交叉编 zlib (Windows，只构建静态库)"
    # zlib 的 CMakeLists 无视 BUILD_SHARED_LIBS，总会定义一个 SHARED target，
    # 并在 MINGW 下给它加 windres 生成 zlib1rc.obj —— macOS runner 没有 windres。
    # 我们只需要静态库 libz.a，所以只构建 zlibstatic target，绕开 SHARED/RC。
    cmake -S "$WORK/zlib-src" -B "$B/zlib-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" --target zlibstatic -j4 >/dev/null
    # Windows 下 zlibstatic target 产出 libzlibstatic.a（UNIX 分支才会设 OUTPUT_NAME z），
    # 但 -lz 需要 libz.a，复制一份别名。
    [ -f "$B/zlib-build/libzlibstatic.a" ] && cp "$B/zlib-build/libzlibstatic.a" "$B/zlib-build/libz.a"

    # mingw 包同时含 i686 / x86_64 两套头与库，必须选 x86_64（与交叉 target 一致），
    # 否则 find | head -1 会取到排序在前的 i686，链接 64 位目标时找不到库。
    # SDL.h 位于 <pkg>/<arch>/include/SDL3/SDL.h；源码写 #include <SDL3/SDL.h>，
    # 因此 -I 指向 include/ 那一层（SDL.h 所在目录的父目录），不是 SDL3/ 本身。
    # 注意：mingw 包只有 libSDL3.dll.a（DLL 导入库），没有 libSDL3.a 静态库；
    # zig 交叉下需把它复制成 libSDL3.a 别名才能被 -lSDL3 找到（见下），
    # 运行时需把 SDL3.dll 一起放到 exe 旁。
    local SDL3_INC SDL3_LIB TTF_INC TTF_LIB SDL3_H TTF_H SDL3_A TTF_A
    SDL3_H=$(find "$B/sdl3" -type f -name SDL.h -path '*x86_64*' | head -1)
    TTF_H=$(find "$B/ttf" -type f -name SDL_ttf.h -path '*x86_64*' | head -1)
    SDL3_A=$(find "$B/sdl3" -type f -name 'libSDL3.dll.a' -path '*x86_64*' | head -1)
    TTF_A=$(find "$B/ttf" -type f -name 'libSDL3_ttf.dll.a' -path '*x86_64*' | head -1)
    [ -n "$SDL3_H" ] && [ -n "$TTF_H" ] && [ -n "$SDL3_A" ] && [ -n "$TTF_A" ] \
        || { echo "[cross] 未找到 mingw 包 x86_64 的头/库（找到: H=$SDL3_H TTF=$TTF_H A=$SDL3_A TTF_A=$TTF_A）" >&2; exit 1; }
    SDL3_INC=$(dirname "$(dirname "$SDL3_H")")
    TTF_INC=$(dirname "$(dirname "$TTF_H")")
    SDL3_LIB=$(dirname "$SDL3_A")
    TTF_LIB=$(dirname "$TTF_A")
    say "SDL3 include=$SDL3_INC lib=$SDL3_LIB"
    say "SDL_ttf include=$TTF_INC lib=$TTF_LIB"
    # zig 在 windows target 下 -lSDL3 只认 libSDL3.a / SDL3.lib，不认 libSDL3.dll.a，
    # 因此把 mingw 的 DLL 导入库复制成 libSDL3.a 别名放入 $B/libs（wrapper 的 -L 首位）。
    cp "$SDL3_A" "$B/libs/libSDL3.a"
    cp "$TTF_A" "$B/libs/libSDL3_ttf.a"
    # 运行时 DLL 放到 demo 同目录（stage 步骤会把它们一起发布）
    cp "$(dirname "$SDL3_LIB")/../bin/SDL3.dll" "$DIST/SDL3.dll" 2>/dev/null || true
    cp "$(dirname "$TTF_LIB")/../bin/SDL3_ttf.dll" "$DIST/SDL3_ttf.dll" 2>/dev/null || true

    say "交叉编 noui shim (Windows)"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$SDL3_INC" -I"$TTF_INC" \
        "$W/src/shim/shim.c" -o "$B/shim.o"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$WORK/zlib-src" -I"$B/zlib-build" \
        "$W/src/shim/img_png.c" -o "$B/img_png.o"
    "$ZIG" ar rcs "$B/libs/libnoui-shim.a" "$B/shim.o" "$B/img_png.o"

    cat > "$B/ccwrap" <<EOF
#!/bin/sh
args=""
prev=""
for a in "\$@"; do
  if [ "\$prev" = "-x" ] && [ "\$a" = "ir" ]; then prev=""; continue; fi
  if [ "\$a" = "-x" ]; then prev="-x"; continue; fi
  prev=""
  args="\$args \"\$a\""
done
eval exec "$ZIG" cc --target=$target \\
  -L"$B/libs" -L"$SDL3_LIB" -L"$TTF_LIB" -L"$B/zlib-build" \\
  \$args
EOF
    chmod +x "$B/ccwrap"

    say "编 Windows demo（临时去掉 GPU shim 链接）"
    local pkg="$B/pkg"
    rm -rf "$pkg"; cp -R "$W" "$pkg"
    python3 - "$pkg/package.noml" <<'PY'
import sys
p=sys.argv[1]; s=open(p).read()
s=s.replace("'noui-gpu-shim', ", "")
open(p,'w').write(s)
PY
    ( cd "$pkg" && no build -cc "$B/ccwrap" -target "$target" -o "$DIST/noui-demo-windows-amd64-$VER.exe" . )
    file "$DIST/noui-demo-windows-amd64-$VER.exe"
}

# ─────────────────────────────────────────────────────────────────────────────
# macOS/arm64：沿用现有原生构建（含 GPU shim）
# ─────────────────────────────────────────────────────────────────────────────
build_macos() {
    say "编 macOS/arm64 demo（原生，含 GPU shim）"
    export PATH="/opt/homebrew/bin:/opt/homebrew/opt/llvm/bin:$PATH"
    ( cd "$W" && ./build-shims.sh )
    ( cd "$W" && no build -cc "$W/ccwrap.sh" -o "$DIST/noui-demo-darwin-arm64-$VER" . )
    file "$DIST/noui-demo-darwin-arm64-$VER"
}

usage() {
    echo "用法: build-cross.sh <version> [all|macos|linux|windows]"
    echo "  version  写入 demo 文件名的版本（如 0.1.3）"
    echo "  all      编三平台（默认）；也可单独编某一平台"
    exit 2
}

[ $# -ge 1 ] || usage
VER="$1"
WHAT="${2:-all}"

case "$WHAT" in
    all)    build_macos; build_linux; build_windows;;
    macos)  build_macos;;
    linux)  build_linux;;
    windows) build_windows;;
    *)      usage;;
esac

say "完成，产物："
ls -lh "$DIST"/noui-demo-*
