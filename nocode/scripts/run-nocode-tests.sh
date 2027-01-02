#!/bin/sh
# run-nocode-tests.sh — nocode 无头全量测试运行器
#
# nocode 的测试（tests/test-*.no）都要真编真跑：
#   - 多数测试在 SDL_VIDEODRIVER=dummy 下驱动窗口/输入/绘制层，不弹真实窗口；
#   - 每个测试以 print('FAILS=' - FAILS.to_str()) 收尾，断言失败计数 > 0 即失败；
#   - 编译错误 / 提前崩溃表现为非 0 退出码、或日志没有独立一行 FAILS=0。
#
# 判定：退出码 + 日志双通道
#   - rc 124/137（超时）→ TIMEOUT
#   - rc != 0 → FAIL
#   - 日志缺少独立一行 `FAILS=0` → FAIL（编译失败 / 提前退出 / 输出被截断都抓得到）
#   - 日志出现独立一行 `FAIL ` 前缀 → FAIL
#
# 用法：
#   ./scripts/run-nocode-tests.sh                      # 跑 tests/test-*.no
#   JOBS=8 ./scripts/run-nocode-tests.sh               # 并行度（默认 = CPU 核数）
#   ./scripts/run-nocode-tests.sh tests/test-buf.no    # 只跑指定文件
#   NO=/path/to/no ./scripts/run-nocode-tests.sh       # 指定编译器
#   RUN_TIMEOUT=600 ./scripts/run-nocode-tests.sh      # 单测墙钟上限（秒）
#
# 环境：SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy（脚本自带，无需 export）
set -u

W=$(cd "$(dirname "$0")/.." && pwd)          # nocode/
ROOT=$(cd "$W/.." && pwd)                    # 仓库根（工作区）
CCWRAP="$ROOT/noui/ccwrap.sh"

# 编译器定位（优先级）：NO 环境变量（可为命令名或路径）> PATH 中的 no >
# 同级 no 仓库 bin/no。独立仓库用 setup-nolang 把 no 放到 PATH；
# 仍兼容「no 仓库与 noui 同级」的布局（IdeaProjects/no/bin/no）。
NO=${NO:-}
if [ -n "$NO" ]; then
  NO=$(command -v "$NO" 2>/dev/null || echo "$NO")
else
  NO=$(command -v no 2>/dev/null || true)
fi
if [ -z "$NO" ] && [ -x "$ROOT/../no/bin/no" ]; then
  NO="$ROOT/../no/bin/no"
fi
if [ -z "$NO" ] && [ -x "$ROOT/bin/no" ]; then
  NO="$ROOT/bin/no"
fi

if [ -z "$NO" ] || [ ! -x "$NO" ]; then
  echo "找不到编译器 no：请安装到 PATH（curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh）或设置 NO=<no 可执行文件路径>" >&2
  exit 2
fi
if [ ! -f "$CCWRAP" ]; then
  echo "找不到 ccwrap：$CCWRAP" >&2
  exit 2
fi

export PATH="/opt/homebrew/bin:/opt/homebrew/opt/llvm/bin:$PATH"
export SDL_VIDEODRIVER=dummy
export SDL_AUDIODRIVER=dummy

# 单测墙钟上限（秒）。nocode 测试全是纯逻辑 + dummy 渲染，本机并行 4 全量 < 2 分钟；
# CI macos-latest 3 核下编译会慢 2x 左右，留余量。
RUN_TIMEOUT="${RUN_TIMEOUT:-300}"
# -k 10：TERM 后 10 秒仍未退出就 KILL（编译器/子进程可能不响应 TERM）。
if [ "$(uname -s)" = "Darwin" ]; then
  if command -v gtimeout >/dev/null 2>&1; then
    TIMEOUT_CMD="gtimeout -k 10"
  else
    TIMEOUT_CMD=""   # 没有 coreutils 就退化为不封顶（依赖测试自身退出）
  fi
else
  TIMEOUT_CMD="timeout -k 10"
fi
export RUN_TIMEOUT TIMEOUT_CMD

# 参数：显式给出的测试文件按调用者当前目录解析为绝对路径（worker 会 cd 到 nocode/，
# 相对路径不变绝对会在 cd 后失效）；否则收集 tests/test-*.no
if [ $# -gt 0 ]; then
  TESTS=""
  for a in "$@"; do
    case "$a" in
      /*) TESTS="$TESTS $a" ;;
      *) TESTS="$TESTS $(pwd)/$a" ;;
    esac
  done
else
  TESTS=""
  for f in "$W"/tests/test-*.no; do
    [ -f "$f" ] || continue
    TESTS="$TESTS $f"
  done
fi

JOBS="${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)}"
OUTDIR=$(mktemp -d "${TMPDIR:-/tmp}/nocode-tests.XXXXXX") || exit 2

# ---- 工具链预检 -------------------------------------------------------------
# 编译器与 std 源码不匹配时（典型：NOLANG_STD_SRC 指向正在改动的 nolang 开发树），
# 所有测试都会在编译阶段失败，整片全红且极易误判为代码回归。先跑最小程序探针，
# 失败即退出并给出修复方向，避免浪费整轮墙钟。
printf "print('ok')\n" > "$OUTDIR/preflight.no"
echo "[nocode-tests] 工具链预检：$NO -> $("$NO" version 2>&1 | head -1)"
if [ -n "$TIMEOUT_CMD" ]; then
  # TIMEOUT_CMD 故意不引号：形如 "gtimeout -k 10"，需要按词拆开。
  $TIMEOUT_CMD "$RUN_TIMEOUT" "$NO" run -cc "$CCWRAP" "$OUTDIR/preflight.no" >/dev/null 2>&1
else
  "$NO" run -cc "$CCWRAP" "$OUTDIR/preflight.no" >/dev/null 2>&1
fi
rc=$?
if [ "$rc" -ne 0 ]; then
  echo "[nocode-tests] 工具链预检失败：编译器无法编译运行最小程序（rc=${rc}）。" >&2
  echo "  常见原因：NOLANG_STD_SRC 指向不兼容或改动中的 std 源码树；" >&2
  echo "  可尝试 unset NOLANG_STD_SRC（或指向与 \$NO 匹配的 std 目录）后重跑。" >&2
  exit 2
fi

# 单测工作器：每个测试独立写 <name>.log / <name>.result，避免并行写同一文件交错。
cat >"$OUTDIR/run-one.sh" <<'EOS'
#!/bin/sh
set -u
t="$1"
name=${t##*/}
log="$OUTDIR/$name.log"
res="$OUTDIR/$name.result"
start=$(date +%s)
cd "$W" || exit 1
if [ -n "$TIMEOUT_CMD" ]; then
  # TIMEOUT_CMD 故意不引号：形如 "gtimeout -k 10"，需要按词拆开。
  $TIMEOUT_CMD "$RUN_TIMEOUT" "$NO" run -cc "$CCWRAP" "$t" >"$log" 2>&1
else
  "$NO" run -cc "$CCWRAP" "$t" >"$log" 2>&1
fi
rc=$?
secs=$(( $(date +%s) - start ))
verdict=PASS
if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
  verdict=TIMEOUT
elif [ "$rc" -ne 0 ]; then
  verdict=FAIL
elif ! grep -q '^FAILS=0$' "$log"; then
  verdict=FAIL
elif grep -q '^FAIL ' "$log"; then
  verdict=FAIL
fi
printf '%s\t%s\t%s\n' "$verdict" "$rc" "$secs" >"$res"
printf '[nocode-tests] %-28s %s (%ss)\n' "$name" "$verdict" "$secs"
EOS
chmod +x "$OUTDIR/run-one.sh"
export OUTDIR NO CCWRAP W

echo "[nocode-tests] 测试数：$(echo $TESTS | wc -w | tr -d ' ')　并行度：${JOBS}"
echo "[nocode-tests] 日志目录：$OUTDIR"

expected=0
for t in $TESTS; do expected=$((expected + 1)); done
if [ "$expected" -eq 0 ]; then
  echo "[nocode-tests] 错误：没有可运行的测试（tests/test-*.no 为空）" >&2
  exit 2
fi

# worker 被信号杀死时可能不写 .result；只汇总已存在的结果会把「丢失」算成通过，
# 因此记录 xargs 退出码，并在汇总后断言结果数 == 待跑数。
xargs_rc=0
printf '%s\n' $TESTS | xargs -P "$JOBS" -I{} "$OUTDIR/run-one.sh" {} || xargs_rc=$?

pass=0; fail=0; to=0
for res in "$OUTDIR"/*.result; do
  [ -f "$res" ] || continue
  v=$(cut -f1 "$res")
  rc=$(cut -f2 "$res")
  name=$(basename "$res" .result)
  case "$v" in
    PASS) pass=$((pass+1)) ;;
    TIMEOUT)
      to=$((to+1)); fail=$((fail+1))
      echo "---- $name (TIMEOUT rc=$rc) ----"; tail -15 "$OUTDIR/$name.log"; echo
      ;;
    *)
      fail=$((fail+1))
      echo "---- $name (FAIL rc=$rc) ----"; tail -15 "$OUTDIR/$name.log"; echo
      ;;
  esac
done

total=$((pass + fail))
echo "======== [nocode-tests] 汇总 ========"
echo "通过 ${pass} / ${total}　（超时 ${to}）"
if [ "$total" -ne "$expected" ] || [ "$xargs_rc" -ne 0 ]; then
  echo "[nocode-tests] 错误：应有 ${expected} 个结果、实收 ${total} 个（xargs rc=${xargs_rc}）。" >&2
  echo "  有 worker 可能被信号杀死或未写出 .result，不能判定为全绿。" >&2
  fail=1
fi
if [ "$fail" -ne 0 ]; then
  echo "失败清单："
  for res in "$OUTDIR"/*.result; do
    [ "$(cut -f1 "$res")" = PASS ] || echo "  $(basename "$res" .result)	$(cut -f1 "$res")	$(cut -f2 "$res")s"
  done
  echo "（完整日志在 ${OUTDIR}，退出时不自动删）"
  exit 1
fi
rm -rf "$OUTDIR"
exit 0
