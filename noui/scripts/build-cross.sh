#!/usr/bin/env bash
# 交叉编译 noui demo —— 6 平台矩阵（对齐 notools）：
#   darwin/arm64   macOS 原生（brew SDL3 动态库 + GPU shim/MSL）
#   darwin/amd64   Apple clang -arch x86_64 + 源码静态库（Metal framework）
#   linux/amd64    zig 交叉 + 源码静态库（dummy/offscreen）
#   linux/arm64    zig 交叉 + 源码静态库（dummy/offscreen）
#   windows/amd64  zig 交叉 + SDL3/ttf 官方 mingw 预编译包
#   windows/arm64  zig 交叉 + SDL3/ttf 官方 VC.zip arm64 库（MSVC COFF）
#
# 背景：noui demo 直接调 SDL3/SDL3_ttf 的 C shim，不是纯 Nolang 程序，
# 不能像 notools 那样用 build-nolang action 直接交叉。GPU 后端是 macOS/MSL
# 专属，只有 darwin/arm64 带 GPU shim，其余平台用临时 package.noml 去掉
# noui-gpu-shim 链接（走 SDL_Render 回退后端）。
#
# 产物（相对 noui/dist/）：
#   noui-demo-{darwin-arm64,darwin-amd64,linux-amd64,linux-arm64,
#              windows-amd64.exe,windows-arm64.exe}-<ver>
#   libnoui-shim.a / libnoui-gpu-shim.a（macOS arm64 原生）
#   SDL3-windows-{amd64,arm64}.dll / SDL3_ttf-windows-{amd64,arm64}.dll
#
# 关键坑（都经本地实测）：
#   - Nolang 的 -cc 必须是可执行 wrapper 路径；它给 wrapper 传 "-x ir <file>.ll"，
#     zig cc 不认 "ir" 这个 language token（靠 .ll 扩展名识别），zig wrapper 需过滤 "-x ir"；
#     Apple clang 认该 token，不过滤。
#   - zig 0.17 CMake 交叉：CMAKE_C/CXX_COMPILER 必须是不带空格参数的 wrapper；
#     CMAKE_AR/RANLIB 同理。ar wrapper 要把 CMake 的 "qc" 转成 "rcs"（zig ar 不认 qc）；
#     ranlib wrapper 不能带 --target（zig ranlib 不认）。
#   - harfbuzz 是 C++，必须设置 CMAKE_CXX_COMPILER。
#   - SDL3 CMake 交叉会误探测 macOS homebrew 的 libusb，需 -DSDL_HIDAPI=OFF。
#     Linux 还需 -DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF。
#   - SDL_ttf vendored 依赖需要 git submodule（codeload tar 不含），并关掉 plutosvg。
#   - darwin/amd64 用 zig 自带 macOS SDK 会缺 IOKit/CoreFoundation 头，改用 Apple
#     clang -arch x86_64（完整系统 SDK）+ CMAKE_OSX_ARCHITECTURES；静态链接要显式列
#     SDL3 依赖的 macOS frameworks（见 MAC_FRAMEWORKS）。
#   - windows/amd64 mingw 包含 i686/x86_64 两套，必须按 '*x86_64*' 过滤；包里只有
#     libSDL3.dll.a，需 cp 成 libSDL3.a 别名；zlibstatic 产出 libzlibstatic.a，需 cp 成 libz.a。
#   - windows/arm64 用 VC.zip（含 lib/arm64/SDL3.lib），zig windows-gnu 可直接链接；
#     SDL3_ttf.lib 是导入库，win32-arm64.zip 提供运行时 DLL。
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

# SDL3 静态链接 macOS 所需 frameworks（取自 sdl3.pc 的 Libs.private）
MAC_FRAMEWORKS="-Wl,-framework,CoreMedia -Wl,-framework,CoreVideo -Wl,-framework,Cocoa \
-Wl,-weak_framework,UniformTypeIdentifiers -Wl,-framework,IOKit -Wl,-framework,ForceFeedback \
-Wl,-framework,Carbon -Wl,-framework,CoreAudio -Wl,-framework,AudioToolbox \
-Wl,-framework,AVFoundation -Wl,-framework,Foundation -Wl,-framework,GameController \
-Wl,-framework,Metal -Wl,-framework,QuartzCore -Wl,-weak_framework,CoreHaptics -lpthread -lm"

mkdir -p "$WORK" "$DIST"

say() { echo "[cross] $*"; }

need() { command -v "$1" >/dev/null 2>&1 || { echo "[cross] 缺少工具: $1" >&2; exit 1; }; }
need curl
need git
need cmake
need "$ZIG"
"$ZIG" version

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
# zig 交叉工具链 wrapper（Linux/Windows 两架构共用）
# 用法: make_zig_wrappers <name> <target> <cmake_system> <cmake_processor>
# ─────────────────────────────────────────────────────────────────────────────
make_zig_wrappers() {
    local name="$1" target="$2" system="$3" processor="$4"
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
    # CMake 用 "ar qc lib.a objs..."，zig ar 只认 rcs
    cat > "$dir/bin/ar" <<EOF
#!/bin/sh
args=""
for a in "\$@"; do
  case "\$a" in
    qc|q|rc|c) args="\$args rcs";;
    *) args="\$args \"\$a\"";;
  esac
done
eval exec "$ZIG" ar \$args
EOF
    # zig ranlib 不接受 --target，直接转发
    cat > "$dir/bin/ranlib" <<EOF
#!/bin/sh
exec "$ZIG" ranlib "\$@"
EOF
    chmod +x "$dir/bin/cc" "$dir/bin/cxx" "$dir/bin/ar" "$dir/bin/ranlib"
    cat > "$dir/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME $system)
set(CMAKE_SYSTEM_PROCESSOR $processor)
set(CMAKE_C_COMPILER "$dir/bin/cc")
set(CMAKE_CXX_COMPILER "$dir/bin/cxx")
set(CMAKE_AR "$dir/bin/ar")
set(CMAKE_RANLIB "$dir/bin/ranlib")
EOF
}

# 生成 no build 的 cc wrapper（注入 -L 库路径 + 过滤 "-x ir"）
make_no_ccwrap_zig() {
    local out="$1" target="$2"; shift 2
    local ldflags=""
    for d in "$@"; do ldflags="$ldflags -L\"$d\""; done
    cat > "$out" <<EOF
#!/bin/sh
args=""; prev=""
for a in "\$@"; do
  if [ "\$prev" = "-x" ] && [ "\$a" = "ir" ]; then prev=""; continue; fi
  if [ "\$a" = "-x" ]; then prev="-x"; continue; fi
  prev=""; args="\$args \"\$a\""
done
eval exec "$ZIG" cc --target=$target $ldflags \$args
EOF
    chmod +x "$out"
}

# 临时 package.noml：去掉 GPU shim 链接（GPU 仅 darwin/arm64 可用）
make_pkg_no_gpu() {
    local src="$1" dst="$2"
    rm -rf "$dst"; cp -R "$src" "$dst"
    python3 - "$dst/package.noml" <<'PY'
import sys
p=sys.argv[1]; s=open(p).read()
s=s.replace("'noui-gpu-shim', ", "")
open(p,'w').write(s)
PY
}

# 从源码交叉编 SDL3 + zlib + SDL_ttf 全套静态库（Linux 两架构 / darwin-amd64 共用）
# 用法: build_sdl_stack_from_source <B> <cmake_args...>
# 依赖调用方已配置好 cmake（toolchain 或 OSX_ARCHITECTURES），产物目录为 $B/{sdl3,zlib,ttf}-build
build_sdl_stack_from_source() {
    local B="$1"; shift
    local extra=("$@")
    say "交叉编 SDL3 静态库"
    cmake -S "$WORK/sdl3-src" -B "$B/sdl3-build" "${extra[@]}" \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_HIDAPI=OFF \
        -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF \
        -DSDL_TEST=OFF -DSDL_EXAMPLES=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/sdl3-build" --target SDL3-static -j4 >/dev/null

    say "交叉编 zlib 静态库"
    cmake -S "$WORK/zlib-src" -B "$B/zlib-build" "${extra[@]}" \
        -DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" --target zlibstatic -j4 >/dev/null
    [ -f "$B/zlib-build/libzlibstatic.a" ] && cp "$B/zlib-build/libzlibstatic.a" "$B/zlib-build/libz.a"

    say "交叉编 SDL_ttf + vendored freetype/harfbuzz 静态库"
    cmake -S "$WORK/sdlttf-src" -B "$B/ttf-build" "${extra[@]}" \
        -DSDL3_DIR="$B/sdl3-build" \
        -DSDLTTF_VENDORED=ON -DSDLTTF_PLUTOSVG=OFF \
        -DBUILD_SHARED_LIBS=OFF -DSDLTTF_SAMPLES=OFF -DSDLTTF_INSTALL=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/ttf-build" --target SDL3_ttf-static -j4 >/dev/null
}

# ─────────────────────────────────────────────────────────────────────────────
# Linux（amd64 / arm64）：源码交叉全套 + shim + demo
# ─────────────────────────────────────────────────────────────────────────────
build_linux() {
    local arch="$1"
    local target system processor
    case "$arch" in
        amd64) target=x86_64-linux-gnu;  system=Linux; processor=x86_64;;
        arm64) target=aarch64-linux-gnu; system=Linux; processor=aarch64;;
        *) echo "[cross] 未支持的 linux 架构: $arch" >&2; exit 1;;
    esac
    say "准备 Linux/$arch 交叉工具链 ($target)"
    make_zig_wrappers "linux-$arch" "$target" "$system" "$processor"
    local B="$WORK/linux-$arch" TC="$WORK/linux-$arch/toolchain.cmake"

    fetch_sdl3_src; fetch_sdlttf_src; fetch_zlib_src
    build_sdl_stack_from_source "$B" -DCMAKE_TOOLCHAIN_FILE="$TC" -DSDL_UNIX_CONSOLE_BUILD=ON

    say "交叉编 noui shim (linux/$arch)"
    mkdir -p "$B/libs"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$WORK/sdl3-src/include" -I"$WORK/sdlttf-src/include" \
        "$W/src/shim/shim.c" -o "$B/shim.o"
    "$ZIG" cc --target="$target" -c -O1 \
        -I"$WORK/zlib-src" -I"$B/zlib-build" \
        "$W/src/shim/img_png.c" -o "$B/img_png.o"
    "$ZIG" ar rcs "$B/libs/libnoui-shim.a" "$B/shim.o" "$B/img_png.o"

    make_no_ccwrap_zig "$B/ccwrap" "$target" \
        "$B/libs" "$B/sdl3-build" "$B/ttf-build" \
        "$B/ttf-build/external/freetype" "$B/ttf-build/external/harfbuzz" "$B/zlib-build"

    say "编 linux/$arch demo（临时去掉 GPU shim 链接）"
    local pkg="$B/pkg"
    make_pkg_no_gpu "$W" "$pkg"
    ( cd "$pkg" && no build -cc "$B/ccwrap" -target "$target" \
        -o "$DIST/noui-demo-linux-$arch-$VER" . )
    file "$DIST/noui-demo-linux-$arch-$VER"
}

# ─────────────────────────────────────────────────────────────────────────────
# Windows（amd64 / arm64）：预编译库 + zig 交叉 shim + demo
#   amd64: mingw 包（libSDL3.dll.a → libSDL3.a 别名）
#   arm64: VC.zip（lib/arm64/SDL3.lib → libSDL3.a 别名）
# ─────────────────────────────────────────────────────────────────────────────
build_windows() {
    local arch="$1"
    local target system processor
    case "$arch" in
        amd64) target=x86_64-windows-gnu;  system=Windows; processor=x86_64;;
        arm64) target=aarch64-windows-gnu; system=Windows; processor=aarch64;;
        *) echo "[cross] 未支持的 windows 架构: $arch" >&2; exit 1;;
    esac
    say "准备 Windows/$arch 交叉工具链 ($target)"
    make_zig_wrappers "windows-$arch" "$target" "$system" "$processor"
    local B="$WORK/windows-$arch" TC="$WORK/windows-$arch/toolchain.cmake"
    mkdir -p "$B/libs"

    local SDL3_INC SDL3_LIB TTF_INC TTF_LIB SDL3_A TTF_A
    if [ "$arch" = amd64 ]; then
        mkdir -p "$B/sdl3" "$B/ttf"
        say "下载 SDL3 / SDL_ttf mingw 预编译包"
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
        # mingw 包含 i686/x86_64 两套，必须按 x86_64 过滤；SDL.h 在 <arch>/include/SDL3/，
        # -I 要指向 include/ 那一层（源码写 #include <SDL3/SDL.h>）。
        local SDL3_H TTF_H
        SDL3_H=$(find "$B/sdl3" -type f -name SDL.h -path '*x86_64*' | head -1)
        TTF_H=$(find "$B/ttf" -type f -name SDL_ttf.h -path '*x86_64*' | head -1)
        SDL3_A=$(find "$B/sdl3" -type f -name 'libSDL3.dll.a' -path '*x86_64*' | head -1)
        TTF_A=$(find "$B/ttf" -type f -name 'libSDL3_ttf.dll.a' -path '*x86_64*' | head -1)
        [ -n "$SDL3_H" ] && [ -n "$TTF_H" ] && [ -n "$SDL3_A" ] && [ -n "$TTF_A" ] \
            || { echo "[cross] 未找到 mingw 包 x86_64 的头/库" >&2; exit 1; }
        SDL3_INC=$(dirname "$(dirname "$SDL3_H")")
        TTF_INC=$(dirname "$(dirname "$TTF_H")")
        SDL3_LIB=$(dirname "$SDL3_A")
        TTF_LIB=$(dirname "$TTF_A")
    else
        mkdir -p "$B/sdl3" "$B/ttf"
        say "下载 SDL3 / SDL_ttf VC.zip（arm64）"
        if [ ! -f "$B/sdl3/SDL3-3.4.20/include/SDL3/SDL.h" ]; then
            curl -fsSL -o "$B/sdl3.zip" \
                "https://github.com/libsdl-org/SDL/releases/download/$SDL3_TAG/SDL3-devel-${SDL3_TAG#release-}-VC.zip"
            unzip -q -o "$B/sdl3.zip" -d "$B/sdl3"
        fi
        if [ ! -f "$B/ttf/SDL3_ttf-3.2.2/include/SDL3_ttf/SDL_ttf.h" ]; then
            curl -fsSL -o "$B/ttf.zip" \
                "https://github.com/libsdl-org/SDL_ttf/releases/download/$SDLTTF_TAG/SDL3_ttf-devel-${SDLTTF_TAG#release-}-VC.zip"
            unzip -q -o "$B/ttf.zip" -d "$B/ttf"
        fi
        SDL3_INC="$B/sdl3/SDL3-3.4.20/include"
        TTF_INC="$B/ttf/SDL3_ttf-3.2.2/include"
        SDL3_LIB="$B/sdl3/SDL3-3.4.20/lib/arm64"
        TTF_LIB="$B/ttf/SDL3_ttf-3.2.2/lib/arm64"
        SDL3_A="$SDL3_LIB/SDL3.lib"
        TTF_A="$TTF_LIB/SDL3_ttf.lib"
        [ -f "$SDL3_A" ] && [ -f "$TTF_A" ] \
            || { echo "[cross] 未找到 VC.zip arm64 库" >&2; exit 1; }
    fi
    say "SDL3 include=$SDL3_INC lib=$SDL3_LIB"
    say "SDL_ttf include=$TTF_INC lib=$TTF_LIB"
    # zig windows target 下 -lSDL3 只认 libSDL3.a / SDL3.lib，不认 dll.a；统一 cp 成 libSDL3.a 别名。
    cp "$SDL3_A" "$B/libs/libSDL3.a"
    cp "$TTF_A" "$B/libs/libSDL3_ttf.a"
    # 运行时 DLL 按架构命名发布（用户下载后按需改名放到 exe 旁）。
    cp "$SDL3_LIB/../bin/SDL3.dll" "$DIST/SDL3-windows-$arch.dll" 2>/dev/null \
        || cp "$SDL3_LIB/SDL3.dll" "$DIST/SDL3-windows-$arch.dll"
    cp "$TTF_LIB/../bin/SDL3_ttf.dll" "$DIST/SDL3_ttf-windows-$arch.dll" 2>/dev/null \
        || cp "$TTF_LIB/SDL3_ttf.dll" "$DIST/SDL3_ttf-windows-$arch.dll"

    fetch_zlib_src
    say "交叉编 zlib (Windows/${arch}，只构建静态库绕开 windres)"
    cmake -S "$WORK/zlib-src" -B "$B/zlib-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" --target zlibstatic -j4 >/dev/null
    [ -f "$B/zlib-build/libzlibstatic.a" ] && cp "$B/zlib-build/libzlibstatic.a" "$B/zlib-build/libz.a"

    say "交叉编 noui shim (windows/$arch)"
    "$ZIG" cc --target="$target" -c -O1 -I"$SDL3_INC" -I"$TTF_INC" \
        "$W/src/shim/shim.c" -o "$B/shim.o"
    "$ZIG" cc --target="$target" -c -O1 -I"$WORK/zlib-src" -I"$B/zlib-build" \
        "$W/src/shim/img_png.c" -o "$B/img_png.o"
    "$ZIG" ar rcs "$B/libs/libnoui-shim.a" "$B/shim.o" "$B/img_png.o"

    make_no_ccwrap_zig "$B/ccwrap" "$target" "$B/libs" "$B/zlib-build"

    say "编 windows/$arch demo（临时去掉 GPU shim 链接）"
    local pkg="$B/pkg"
    make_pkg_no_gpu "$W" "$pkg"
    ( cd "$pkg" && no build -cc "$B/ccwrap" -target "$target" \
        -o "$DIST/noui-demo-windows-$arch-$VER.exe" . )
    file "$DIST/noui-demo-windows-$arch-$VER.exe"
}

# ─────────────────────────────────────────────────────────────────────────────
# macOS
#   arm64: 原生 build-shims.sh + brew SDL3 动态库（含 GPU shim/MSL）
#   amd64: Apple clang -arch x86_64 + 源码静态库 + frameworks（去 GPU shim）
# ─────────────────────────────────────────────────────────────────────────────
build_macos_arm64() {
    say "编 macOS/arm64 demo（原生，含 GPU shim）"
    export PATH="/opt/homebrew/bin:/opt/homebrew/opt/llvm/bin:$PATH"
    ( cd "$W" && ./build-shims.sh )
    ( cd "$W" && no build -cc "$W/ccwrap.sh" -o "$DIST/noui-demo-darwin-arm64-$VER" . )
    file "$DIST/noui-demo-darwin-arm64-$VER"
}

build_macos_amd64() {
    say "编 macOS/amd64 demo（Apple clang -arch x86_64 + 源码静态库）"
    local B="$WORK/darwin-amd64"
    fetch_sdl3_src; fetch_sdlttf_src; fetch_zlib_src
    # 用 Apple clang + CMAKE_OSX_ARCHITECTURES 交叉（系统 SDK 完整）
    build_sdl_stack_from_source "$B" \
        -DCMAKE_OSX_ARCHITECTURES=x86_64 \
        -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++

    say "编 darwin/amd64 shim"
    mkdir -p "$B/libs"
    /usr/bin/clang -arch x86_64 -c -O1 \
        -I"$WORK/sdl3-src/include" -I"$WORK/sdlttf-src/include" \
        "$W/src/shim/shim.c" -o "$B/shim.o"
    /usr/bin/clang -arch x86_64 -c -O1 \
        -I"$WORK/zlib-src" -I"$B/zlib-build" \
        "$W/src/shim/img_png.c" -o "$B/img_png.o"
    /usr/bin/libtool -static -o "$B/libs/libnoui-shim.a" "$B/shim.o" "$B/img_png.o"

    # Apple clang 认 "-x ir"，无需过滤；静态链接需显式列 SDL3 的 frameworks
    cat > "$B/ccwrap" <<EOF
#!/bin/sh
exec /usr/bin/clang -arch x86_64 \
  -L"$B/libs" -L"$B/sdl3-build" -L"$B/ttf-build" \
  -L"$B/ttf-build/external/freetype" -L"$B/ttf-build/external/harfbuzz" \
  -L"$B/zlib-build" \
  "\$@" $MAC_FRAMEWORKS
EOF
    chmod +x "$B/ccwrap"

    say "编 darwin/amd64 demo（临时去掉 GPU shim 链接）"
    local pkg="$B/pkg"
    make_pkg_no_gpu "$W" "$pkg"
    # 必须显式 -target x86_64-macos-gnu：CI runner 是 arm64，不传时 no build
    # 按宿主生成 arm64 的 noui.o，ccwrap 却用 -arch x86_64 链接 -> _main 未定义。
    ( cd "$pkg" && no build -cc "$B/ccwrap" -target x86_64-macos-gnu \
        -o "$DIST/noui-demo-darwin-amd64-$VER" . )
    file "$DIST/noui-demo-darwin-amd64-$VER"
}

usage() {
    echo "用法: build-cross.sh <version> [all|darwin-arm64|darwin-amd64|linux-amd64|linux-arm64|windows-amd64|windows-arm64]"
    echo "  version  写入 demo 文件名的版本（如 0.1.8）"
    echo "  all      编 6 平台（默认）；也可单独编某一平台"
    exit 2
}

[ $# -ge 1 ] || usage
VER="$1"
WHAT="${2:-all}"

case "$WHAT" in
    all)
        build_macos_arm64; build_macos_amd64
        build_linux amd64; build_linux arm64
        build_windows amd64; build_windows arm64;;
    darwin-arm64)   build_macos_arm64;;
    darwin-amd64)   build_macos_amd64;;
    linux-amd64)    build_linux amd64;;
    linux-arm64)    build_linux arm64;;
    windows-amd64)  build_windows amd64;;
    windows-arm64)  build_windows arm64;;
    *)              usage;;
esac

say "完成，产物："
ls -lh "$DIST"/noui-demo-*
