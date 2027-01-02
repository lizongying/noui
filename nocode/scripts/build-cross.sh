#!/usr/bin/env bash
# 交叉构建 nocode 二进制 —— 6 平台矩阵（与 noui/scripts/build-cross.sh 同源做法）：
#   darwin-arm64  macOS 原生（llvm clang + brew SDL3 动态库；noterm 库由源码编）
#   darwin-amd64  Apple clang -arch x86_64 + 源码静态库（SDL3/zlib/ttf + noterm）
#   linux-amd64   zig 交叉 + 源码静态库（dummy/offscreen，SDL_UNIX_CONSOLE_BUILD）
#   linux-arm64   zig 交叉 + 源码静态库
#   windows-amd64 zig 交叉（mingw）+ noterm ConPTY/Win32 静态库 + SDL3/ttf mingw 预编译包
#   windows-arm64 zig 交叉（aarch64-windows-gnu）+ 同上，SDL3/ttf 用 VC.zip arm64 库
#
# Windows 的终端面板使用 noterm-core 的 ConPTY 实现（pty.c 的 _WIN32 分支），
# LSP 客户端在 Windows 下按平台注解降级为不启动（编辑/终端可用）。
#
# 依赖（均在宿主上）：no 编译器、bash、cmake、clang/xcrun（darwin 另两架构）、zig。
# noterm 源码：默认 ../../noterm/noterm-core/src（可用 NOTERM_DIR 覆盖）；CI 需自行
# clone（release.yml 会 clone 到 runner 临时目录并传 NOTERM_DIR）。
# SDL3 / SDL_ttf / zlib 源码：优先用 noui/dist/.cross 下的已有缓存，没有则下载到
# $WORK（默认 nocode/dist/.cross）。
#
# 产物（相对 nocode/dist/）：
#   nocode-{darwin-arm64,darwin-amd64,linux-amd64,linux-arm64}-<ver>
#   nocode-windows-{amd64,arm64}-<ver>.exe
#   SDL3-windows-{amd64,arm64}.dll / SDL3_ttf-windows-{amd64,arm64}.dll
#
# 用法: nocode/scripts/build-cross.sh <version> [all|darwin-arm64|darwin-amd64|linux-amd64|linux-arm64|windows-amd64|windows-arm64]
set -euo pipefail

# 有些环境把 https://github.com/ 用 insteadOf 重写成 ssh（无交互会卡 host key），
# 用 GIT_CONFIG_* 环境变量对所有 git 子进程强制走 https。
export GIT_CONFIG_COUNT=1
export GIT_CONFIG_KEY_0=url.https://github.com/.insteadOf
export GIT_CONFIG_VALUE_0=https://github.com/

W=$(cd "$(dirname "$0")/.." && pwd)          # nocode 包根
ROOT=$(cd "$W/.." && pwd)                    # 仓库根（noui 与 nocode 同级）
NOUI="$ROOT/noui"
VER="${1:-dev}"
WHAT="${2:-all}"
WORK="${CROSS_WORK_DIR:-$W/dist/.cross}"     # 中间产物（dist/ 已被忽略）
DIST="$W/dist"
NO="${NO:-$(command -v no || true)}"
ZIG="${ZIG:-$(command -v zig || true)}"
NOTERM="${NOTERM_DIR:-$ROOT/../noterm}"
CACHE="${CROSS_SRC_CACHE:-$NOUI/dist/.cross}" # noui 交叉缓存（只读复用源码）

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

say() { echo "[nc-cross] $*"; }

need() { command -v "$1" >/dev/null 2>&1 || { echo "[nc-cross] 缺少工具: $1" >&2; exit 1; }; }
need curl
need git
need cmake
need "$NO"
need "$ZIG"
[ -f "$NOTERM/noterm-core/src/pty.c" ] || {
    echo "[nc-cross] 找不到 noterm 源码: $NOTERM/noterm-core/src（设 NOTERM_DIR）" >&2
    exit 1
}
"$ZIG" version

# ─────────────────────────────────────────────────────────────────────────────
# 源码准备（优先复用 noui 交叉缓存中的源码目录，只读；否则下载到 $WORK）
# ─────────────────────────────────────────────────────────────────────────────
SRC_SDL3=""
SRC_TTF=""
SRC_ZLIB=""

fetch_sdl3_src() {
    if [ -n "$SRC_SDL3" ]; then return; fi
    local cache="$CACHE/sdl3-src"
    if [ -f "$cache/CMakeLists.txt" ]; then
        SRC_SDL3="$cache"
        return
    fi
    local dir="$WORK/sdl3-src"
    if [ ! -f "$dir/CMakeLists.txt" ]; then
        say "下载 SDL3 源码 ($SDL3_TAG)"
        rm -rf "$dir"
        mkdir -p "$dir"
        curl -fsSL "https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/$SDL3_TAG" \
            | tar xzf - -C "$dir" --strip-components=1
    fi
    SRC_SDL3="$dir"
}

fetch_sdlttf_src() {
    if [ -n "$SRC_TTF" ]; then return; fi
    local cache="$CACHE/sdlttf-src"
    if [ -f "$cache/CMakeLists.txt" ] && [ -f "$cache/external/freetype/CMakeLists.txt" ]; then
        SRC_TTF="$cache"
        return
    fi
    local dir="$WORK/sdlttf-src"
    if [ ! -f "$dir/CMakeLists.txt" ] || [ ! -f "$dir/external/freetype/CMakeLists.txt" ]; then
        say "下载 SDL_ttf 源码 + vendored 依赖 ($SDLTTF_TAG)"
        rm -rf "$dir"
        git clone --depth 1 --branch "$SDLTTF_TAG" https://github.com/libsdl-org/SDL_ttf.git "$dir"
        git -C "$dir" submodule update --init --depth 1 external/freetype external/harfbuzz
    fi
    SRC_TTF="$dir"
}

fetch_zlib_src() {
    if [ -n "$SRC_ZLIB" ]; then return; fi
    local cache="$CACHE/zlib-src"
    if [ -f "$cache/CMakeLists.txt" ]; then
        SRC_ZLIB="$cache"
        return
    fi
    local dir="$WORK/zlib-src"
    if [ ! -f "$dir/CMakeLists.txt" ]; then
        say "下载 zlib 源码 ($ZLIB_TAG)"
        rm -rf "$dir"
        mkdir -p "$dir"
        curl -fsSL "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/$ZLIB_TAG" \
            | tar xzf - -C "$dir" --strip-components=1
    fi
    SRC_ZLIB="$dir"
}

# ─────────────────────────────────────────────────────────────────────────────
# zig 交叉工具链 wrapper（与 noui/scripts/build-cross.sh 一致）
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

# 生成 no build 的 cc wrapper（zig：过滤 "-x ir"，注入各 -L 库目录）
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

# ─────────────────────────────────────────────────────────────────────────────
# noterm PTY/VT 静态库（nocode 终端面板的链接依赖，按目标架构从源码编）
# ─────────────────────────────────────────────────────────────────────────────
build_noterm_zig() {
    local out="$1" target="$2"
    mkdir -p "$out"
    say "编译 noterm 静态库 (zig ${target})"
    "$ZIG" cc --target=$target -O2 -std=c11 -c "$NOTERM/noterm-core/src/pty.c" -o "$out/pty.o"
    "$ZIG" cc --target=$target -O2 -std=c11 -c "$NOTERM/noterm-core/src/vt.c" -o "$out/vt.o"
    rm -f "$out/libnoterm_pty.a" "$out/libnoterm_vt.a"
    "$ZIG" ar rcs "$out/libnoterm_pty.a" "$out/pty.o"
    "$ZIG" ar rcs "$out/libnoterm_vt.a" "$out/vt.o"
    rm -f "$out/pty.o" "$out/vt.o"
}

build_noterm_clang() {
    local out="$1" arch="$2"
    mkdir -p "$out"
    say "编译 noterm 静态库 (clang -arch ${arch})"
    local sdk=""
    sdk=$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)
    local sdkflags=""
    [ -n "$sdk" ] && sdkflags="-isysroot $sdk"
    /usr/bin/clang -arch "$arch" $sdkflags -O2 -std=c11 -c "$NOTERM/noterm-core/src/pty.c" -o "$out/pty.o"
    /usr/bin/clang -arch "$arch" $sdkflags -O2 -std=c11 -c "$NOTERM/noterm-core/src/vt.c" -o "$out/vt.o"
    rm -f "$out/libnoterm_pty.a" "$out/libnoterm_vt.a"
    /usr/bin/ar rcs "$out/libnoterm_pty.a" "$out/pty.o"
    /usr/bin/ar rcs "$out/libnoterm_vt.a" "$out/vt.o"
    rm -f "$out/pty.o" "$out/vt.o"
}

# ─────────────────────────────────────────────────────────────────────────────
# 隔离工作区：noui + nocode 两个包按仓库布局放进临时根（自带 workspace.noml），
# 避免 no build 沿源文件回溯到宿主仓库的根 workspace.noml。
# ─────────────────────────────────────────────────────────────────────────────
# 定位 noimg 依赖包（noui 的 plat 引用 # noimg/src/png、# noimg/src/image）：
# ① 宿主仓库根 .workspace.noml 的 noimg 映射；② 同级 notools/noimg；
# ③ 都没有则浅克隆 notools 到 $WORK/notools。返回绝对路径。
resolve_noimg() {
    local cand=""
    if [ -f "$ROOT/.workspace.noml" ]; then
        cand=$(sed -n "s/^[[:space:]]*noimg:[[:space:]]*'\(.*\)'.*/\1/p" "$ROOT/.workspace.noml" | head -1)
        [ -n "$cand" ] || cand=$(sed -n 's/^[[:space:]]*noimg:[[:space:]]*"\(.*\)".*/\1/p' "$ROOT/.workspace.noml" | head -1)
        if [ -n "$cand" ]; then
            case "$cand" in
                /*) ;;
                *) cand="$ROOT/$cand" ;;
            esac
        fi
    fi
    if [ -z "$cand" ] || [ ! -d "$cand" ]; then
        if [ -d "$ROOT/../notools/noimg" ]; then
            cand="$ROOT/../notools/noimg"
        fi
    fi
    if [ -z "$cand" ] || [ ! -d "$cand" ]; then
        local dst="$WORK/notools"
        if [ ! -d "$dst/noimg" ]; then
            say "下载 notools（noimg 依赖）"
            git clone --depth 1 https://github.com/lizongying/notools.git "$dst" >/dev/null 2>&1
        fi
        cand="$dst/noimg"
    fi
    ( cd "$cand" && pwd )
}

make_nocode_ws() {
    local dst="$1"
    rm -rf "$dst"
    mkdir -p "$dst/noui" "$dst/nocode"
    cp "$NOUI/package.noml" "$dst/noui/package.noml"
    cp -R "$NOUI/src" "$dst/noui/src"
    for extra in ui.noml ui-round.noml; do
        [ -f "$NOUI/$extra" ] && cp "$NOUI/$extra" "$dst/noui/$extra"
    done
    cp "$W/package.noml" "$W/main.no" "$dst/nocode/"
    cp -R "$W/src" "$dst/nocode/src"
    cat > "$dst/workspace.noml" <<'EOF'
{
  noui: '/noui'
  nocode: '/nocode'
}
EOF
    # noimg 映射（绝对路径，避免相对路径按隔离根解析错位）
    local noimg=""
    noimg=$(resolve_noimg) || noimg=""
    if [ -n "$noimg" ] && [ -d "$noimg" ]; then
        printf "{\n  noimg: '%s'\n}\n" "$noimg" > "$dst/.workspace.noml"
    fi
}

# 从源码交叉编 SDL3 + zlib + SDL_ttf 全套静态库（Linux 两架构 / darwin-amd64 共用）
build_sdl_stack_from_source() {
    local B="$1"; shift
    local extra=("$@")
    fetch_sdl3_src; fetch_sdlttf_src; fetch_zlib_src
    say "交叉编 SDL3 静态库"
    cmake -S "$SRC_SDL3" -B "$B/sdl3-build" "${extra[@]}" \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_HIDAPI=OFF \
        -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF \
        -DSDL_TEST=OFF -DSDL_EXAMPLES=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/sdl3-build" --target SDL3-static -j4 >/dev/null

    say "交叉编 zlib 静态库"
    cmake -S "$SRC_ZLIB" -B "$B/zlib-build" "${extra[@]}" \
        -DBUILD_SHARED_LIBS=OFF -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" --target zlibstatic -j4 >/dev/null
    [ -f "$B/zlib-build/libzlibstatic.a" ] && cp "$B/zlib-build/libzlibstatic.a" "$B/zlib-build/libz.a"

    say "交叉编 SDL_ttf + vendored freetype/harfbuzz 静态库"
    cmake -S "$SRC_TTF" -B "$B/ttf-build" "${extra[@]}" \
        -DSDL3_DIR="$B/sdl3-build" \
        -DSDLTTF_VENDORED=ON -DSDLTTF_PLUTOSVG=OFF \
        -DBUILD_SHARED_LIBS=OFF -DSDLTTF_SAMPLES=OFF -DSDLTTF_INSTALL=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/ttf-build" --target SDL3_ttf-static -j4 >/dev/null
}

# ─────────────────────────────────────────────────────────────────────────────
# macOS arm64：原生（brew SDL3/SDL3_ttf 动态库 + llvm clang）
# ─────────────────────────────────────────────────────────────────────────────
build_macos_arm64() {
    say "编 darwin/arm64 nocode（原生）"
    local B="$WORK/darwin-arm64"
    mkdir -p "$B"
    build_noterm_clang "$B/nc-lib" arm64
    cat > "$B/ccwrap" <<EOF
#!/bin/sh
exec /opt/homebrew/opt/llvm/bin/clang \
  -I/opt/homebrew/opt/sdl3/include -I/opt/homebrew/opt/sdl3_ttf/include \
  -L"$B/nc-lib" -L/opt/homebrew/opt/sdl3/lib -L/opt/homebrew/opt/sdl3_ttf/lib \
  "\$@"
EOF
    chmod +x "$B/ccwrap"
    make_nocode_ws "$B/ws"
    ( cd "$B/ws" && "$NO" build -cc "$B/ccwrap" -o "$DIST/nocode-darwin-arm64-$VER" nocode )
    file "$DIST/nocode-darwin-arm64-$VER"
}

# ─────────────────────────────────────────────────────────────────────────────
# macOS amd64：Apple clang -arch x86_64 + 源码静态库 + frameworks
# ─────────────────────────────────────────────────────────────────────────────
build_macos_amd64() {
    say "编 darwin/amd64 nocode（Apple clang -arch x86_64 + 源码静态库）"
    local B="$WORK/darwin-amd64"
    mkdir -p "$B"
    build_sdl_stack_from_source "$B" \
        -DCMAKE_OSX_ARCHITECTURES=x86_64 \
        -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++
    build_noterm_clang "$B/nc-lib" x86_64
    cat > "$B/ccwrap" <<EOF
#!/bin/sh
exec /usr/bin/clang -arch x86_64 \
  -L"$B/nc-lib" -L"$B/sdl3-build" -L"$B/ttf-build" \
  -L"$B/ttf-build/external/freetype" -L"$B/ttf-build/external/harfbuzz" \
  -L"$B/zlib-build" \
  "\$@" $MAC_FRAMEWORKS
EOF
    chmod +x "$B/ccwrap"
    make_nocode_ws "$B/ws"
    # 必须显式 -target：CI runner 是 arm64，不传时 no 按宿主生成 arm64 目标文件
    ( cd "$B/ws" && "$NO" build -cc "$B/ccwrap" -target x86_64-macos-gnu \
        -o "$DIST/nocode-darwin-amd64-$VER" nocode )
    file "$DIST/nocode-darwin-amd64-$VER"
}

# ─────────────────────────────────────────────────────────────────────────────
# Linux（amd64 / arm64）：zig 交叉 + 源码静态库（dummy/offscreen）
# ─────────────────────────────────────────────────────────────────────────────
build_linux() {
    local arch="$1"
    local target system processor
    case "$arch" in
        amd64) target=x86_64-linux-gnu;  system=Linux; processor=x86_64;;
        arm64) target=aarch64-linux-gnu; system=Linux; processor=aarch64;;
        *) echo "[nc-cross] 未支持的 linux 架构: $arch" >&2; exit 1;;
    esac
    say "准备 Linux/$arch 交叉工具链 ($target)"
    make_zig_wrappers "linux-$arch" "$target" "$system" "$processor"
    local B="$WORK/linux-$arch" TC="$WORK/linux-$arch/toolchain.cmake"
    mkdir -p "$B"
    build_sdl_stack_from_source "$B" -DCMAKE_TOOLCHAIN_FILE="$TC" -DSDL_UNIX_CONSOLE_BUILD=ON
    build_noterm_zig "$B/nc-lib" "$target"
    make_no_ccwrap_zig "$B/ccwrap" "$target" \
        "$B/nc-lib" "$B/sdl3-build" "$B/ttf-build" \
        "$B/ttf-build/external/freetype" "$B/ttf-build/external/harfbuzz" "$B/zlib-build"
    make_nocode_ws "$B/ws"
    say "编 linux/$arch nocode（隔离工作区）"
    ( cd "$B/ws" && "$NO" build -cc "$B/ccwrap" -target "$target" \
        -o "$DIST/nocode-linux-$arch-$VER" nocode )
    file "$DIST/nocode-linux-$arch-$VER"
}


# ─────────────────────────────────────────────────────────────────────────────
# Windows（amd64 / arm64）：zig 交叉 + SDL3/ttf 预编译包 + zlib + noterm ConPTY
# ─────────────────────────────────────────────────────────────────────────────
fetch_win_sdl_libs() {
    local arch="$1" B="$2"
    local SDL3_A TTF_A SDL3_DLL TTF_DLL
    mkdir -p "$B/sdl3" "$B/ttf" "$B/libs"
    if [ "$arch" = amd64 ]; then
        if [ ! -f "$B/sdl3/x86_64-w64-mingw32/include/SDL3/SDL.h" ]; then
            say "下载 SDL3 mingw 预编译包"
            curl -fsSL --retry 5 --retry-all-errors --retry-delay 2 -o "$B/sdl3.tar.gz" \
                "https://github.com/libsdl-org/SDL/releases/download/$SDL3_TAG/SDL3-devel-${SDL3_TAG#release-}-mingw.tar.gz"
            tar xzf "$B/sdl3.tar.gz" -C "$B/sdl3" --strip-components=1
        fi
        if [ ! -f "$B/ttf/x86_64-w64-mingw32/include/SDL3_ttf/SDL_ttf.h" ]; then
            say "下载 SDL_ttf mingw 预编译包"
            curl -fsSL --retry 5 --retry-all-errors --retry-delay 2 -o "$B/ttf.tar.gz" \
                "https://github.com/libsdl-org/SDL_ttf/releases/download/$SDLTTF_TAG/SDL3_ttf-devel-${SDLTTF_TAG#release-}-mingw.tar.gz"
            tar xzf "$B/ttf.tar.gz" -C "$B/ttf" --strip-components=1
        fi
        SDL3_A=$(find "$B/sdl3" -type f -name 'libSDL3.dll.a' -path '*x86_64*' | head -1)
        TTF_A=$(find "$B/ttf" -type f -name 'libSDL3_ttf.dll.a' -path '*x86_64*' | head -1)
    else
        if [ ! -f "$B/sdl3/SDL3-3.4.20/include/SDL3/SDL.h" ]; then
            say "下载 SDL3 VC.zip（arm64）"
            curl -fsSL --retry 5 --retry-all-errors --retry-delay 2 -o "$B/sdl3.zip" \
                "https://github.com/libsdl-org/SDL/releases/download/$SDL3_TAG/SDL3-devel-${SDL3_TAG#release-}-VC.zip"
            unzip -q -o "$B/sdl3.zip" -d "$B/sdl3"
        fi
        if [ ! -f "$B/ttf/SDL3_ttf-3.2.2/include/SDL3_ttf/SDL_ttf.h" ]; then
            say "下载 SDL_ttf VC.zip（arm64）"
            curl -fsSL --retry 5 --retry-all-errors --retry-delay 2 -o "$B/ttf.zip" \
                "https://github.com/libsdl-org/SDL_ttf/releases/download/$SDLTTF_TAG/SDL3_ttf-devel-${SDLTTF_TAG#release-}-VC.zip"
            unzip -q -o "$B/ttf.zip" -d "$B/ttf"
        fi
        SDL3_A="$B/sdl3/SDL3-3.4.20/lib/arm64/SDL3.lib"
        TTF_A="$B/ttf/SDL3_ttf-3.2.2/lib/arm64/SDL3_ttf.lib"
    fi
    [ -f "$SDL3_A" ] && [ -f "$TTF_A" ] || {
        echo "[nc-cross] 未找到 SDL3 / SDL_ttf Windows 库" >&2
        exit 1
    }
    cp "$SDL3_A" "$B/libs/libSDL3.a"
    cp "$TTF_A" "$B/libs/libSDL3_ttf.a"
    if [ "$arch" = amd64 ]; then
        SDL3_DLL=$(find "$B/sdl3" -type f -name 'SDL3.dll' -path '*x86_64*' | head -1)
        TTF_DLL=$(find "$B/ttf" -type f -name 'SDL3_ttf.dll' -path '*x86_64*' | head -1)
    else
        SDL3_DLL=$(find "$B/sdl3" -type f -name 'SDL3.dll' -path '*/lib/arm64/*' | head -1)
        TTF_DLL=$(find "$B/ttf" -type f -name 'SDL3_ttf.dll' -path '*/lib/arm64/*' | head -1)
    fi
    [ -n "$SDL3_DLL" ] && cp "$SDL3_DLL" "$DIST/SDL3-windows-$arch.dll"
    [ -n "$TTF_DLL" ] && cp "$TTF_DLL" "$DIST/SDL3_ttf-windows-$arch.dll"
}

build_windows() {
    local arch="$1"
    local target system processor
    case "$arch" in
        amd64) target=x86_64-windows-gnu;  system=Windows; processor=x86_64;;
        arm64) target=aarch64-windows-gnu; system=Windows; processor=aarch64;;
        *) echo "[nc-cross] 未支持的 windows 架构: $arch" >&2; exit 1;;
    esac
    say "准备 Windows/$arch 交叉工具链 ($target)"
    make_zig_wrappers "windows-$arch" "$target" "$system" "$processor"
    local B="$WORK/windows-$arch" TC="$WORK/windows-$arch/toolchain.cmake"
    mkdir -p "$B"
    fetch_win_sdl_libs "$arch" "$B"

    fetch_zlib_src
    say "交叉编 zlib 静态库 (Windows/$arch)"
    cmake -S "$SRC_ZLIB" -B "$B/zlib-build" \
        -DCMAKE_TOOLCHAIN_FILE="$TC" -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
    cmake --build "$B/zlib-build" --target zlibstatic -j4 >/dev/null
    [ -f "$B/zlib-build/libzlibstatic.a" ] && cp "$B/zlib-build/libzlibstatic.a" "$B/zlib-build/libz.a"

    # noterm 静态库（ConPTY pty.c + Win32 剪贴板 vt.c）按 Windows 目标编译
    build_noterm_zig "$B/nc-lib" "$target"
    make_no_ccwrap_zig "$B/ccwrap" "$target" "$B/nc-lib" "$B/libs" "$B/zlib-build"

    make_nocode_ws "$B/ws"
    say "编 windows/$arch nocode（隔离工作区）"
    ( cd "$B/ws" && "$NO" build -cc "$B/ccwrap" -target "$target" \
        -o "$DIST/nocode-windows-$arch-$VER.exe" nocode )
    file "$DIST/nocode-windows-$arch-$VER.exe"
}

usage() {
    echo "用法: build-cross.sh <version> [all|darwin-arm64|darwin-amd64|linux-amd64|linux-arm64|windows-amd64|windows-arm64]"
    echo "  version  写入产物文件名的版本（如 0.1.26）"
    echo "  all      编 6 平台（默认）；也可单独编某一平台"
    echo "  环境变量: NO / ZIG / NOTERM_DIR / CROSS_WORK_DIR / CROSS_SRC_CACHE"
    exit 2
}

[ $# -ge 1 ] || usage
case "$WHAT" in
    all)
        build_macos_arm64; build_macos_amd64
        build_linux amd64; build_linux arm64
        build_windows amd64; build_windows arm64;;
    darwin-arm64)  build_macos_arm64;;
    darwin-amd64)  build_macos_amd64;;
    linux-amd64)   build_linux amd64;;
    linux-arm64)   build_linux arm64;;
    windows-amd64) build_windows amd64;;
    windows-arm64) build_windows arm64;;
    *) usage;;
esac

say "完成，产物："
ls -lh "$DIST"/nocode-* 2>/dev/null || true
