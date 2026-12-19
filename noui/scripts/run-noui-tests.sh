#!/bin/sh
# run-noui-tests.sh — noui 无头全量测试运行器
#
# 为什么需要它：noui 的测试分两类，两类都要真编真跑（语言没有解释器）：
#   1. 纯逻辑测试（tests/no-*.no / app-*.no / dv-*.no …）
#      —— 直接跑，靠自己的断言 + exit(1) 报错；
#   2. 窗口 demo（tests/main-*.no）
#      —— 要 SDL，且主循环是「等到退出事件」；dummy 视频驱动不投递
#      SDL_EVENT_QUIT，所以必须靠 shim 的帧闸（NOUI_MAX_FRAMES）收尾。
#
# 判定：退出码 + 日志双通道。退出码覆盖编译错误 / 信号死亡（SIGSEGV / SIGTRAP）；
# 但 Nolang 的 match 分支内 `exit(1)` 实测不终止进程（rc 仍为 0），所以只要日志
# 出现 FAILED 标记也判失败——否则「断言全过但 rc=0」的假通过会被吞掉。
#
# 用法：
#   ./scripts/run-noui-tests.sh                       # 跑 tests/*.no
#   JOBS=8 ./scripts/run-noui-tests.sh                # 并行度（默认 = CPU 核数）
#   NOUI_MAX_FRAMES=120 ./scripts/run-noui-tests.sh
#   ./scripts/run-noui-tests.sh tests/no-popover.no  # 只跑指定文件
#
# 环境：SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy（脚本自带，无需 export）
set -u

W=$(cd "$(dirname "$0")/.." && pwd)
CCWRAP="$W/ccwrap.sh"

# 编译器定位（优先级）：NO 环境变量 > PATH 中的 no > 工作区父目录 bin/no。
# 独立仓库用 setup-nolang 把 no 放到 PATH；仍兼容旧的「no 仓库根/bin/no」布局。
NO=${NO:-$(command -v no 2>/dev/null || true)}
if [ -z "$NO" ] && [ -x "$(cd "$W/../.." 2>/dev/null && pwd)/bin/no" ]; then
  NO=$(cd "$W/../.." && pwd)/bin/no
fi

if [ -z "$NO" ] || [ ! -x "$NO" ]; then
  echo "找不到编译器 no：请安装到 PATH（curl -fsSL https://raw.githubusercontent.com/lizongying/nolang/main/install.sh | sh）或设置 NO=<no 可执行文件路径>" >&2
  exit 2
fi
if [ ! -f "$W/dist/libnoui-shim.a" ]; then
  echo "[shim] dist/libnoui-shim.a 不存在，先构建 shim" >&2
  "$W/build-shims.sh" || exit 2
fi

export PATH="/opt/homebrew/bin:/opt/homebrew/opt/llvm/bin:$PATH"
export SDL_VIDEODRIVER=dummy
export SDL_AUDIODRIVER=dummy
# 窗口 demo 的帧闸：>0 时第 N 帧置 g_quit（src/shim/shim.c）。0 = 不限。
export NOUI_MAX_FRAMES="${NOUI_MAX_FRAMES:-120}"

RUN_TIMEOUT="${RUN_TIMEOUT:-180}"       # 单个测试的墙钟上限（秒）
# mui-tokens.no 是全量组件 smoke（129 import 全被正文使用，不可按需裁剪），本地编译
# 91-114s，CI macos-latest 3 核下约 2x 会撞 180s（v0.1.18 Test run 50486013941）。
# 仅对它放宽墙钟；其余测试仍用 RUN_TIMEOUT，job 45min 硬上限继续兜底。
TOKENS_TIMEOUT="${TOKENS_TIMEOUT:-360}"
# -k 10：TERM 后 10 秒仍未退出就 KILL。编译器/子进程可能不响应 TERM，
# 没有 -k 时 timeout 自己会一直等，表现为「整个 suite 静默挂住」。
if [ "$(uname -s)" = "Darwin" ]; then
  if command -v gtimeout >/dev/null 2>&1; then
    TIMEOUT_CMD="gtimeout -k 10"
  else
    TIMEOUT_CMD=""   # 没有 coreutils 就退化为不封顶（依赖测试自身退出）
  fi
else
  TIMEOUT_CMD="timeout -k 10"
fi
export RUN_TIMEOUT TOKENS_TIMEOUT TIMEOUT_CMD

if [ $# -gt 0 ]; then
  TESTS="$*"
else
  TESTS=""
  for f in "$W"/tests/*.no; do
    [ -f "$f" ] || continue
    case "$(basename "$f")" in
      _*) continue ;;   # 下划线开头 = 临时/禁用
    esac
    TESTS="$TESTS $f"
  done
fi

JOBS="${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)}"
OUTDIR=$(mktemp -d "${TMPDIR:-/tmp}/noui-tests.XXXXXX") || exit 2

# ---- 工具链预检 -------------------------------------------------------------
# 编译器与 std 源码不匹配时（典型：NOLANG_STD_SRC 指向正在改动的 nolang 开发树），
# 所有测试都会在编译阶段失败，整片全红且极易误判为代码回归。先跑最小程序探针，
# 失败即退出并给出修复方向，避免浪费整轮墙钟（本套件墙钟以十分钟计）。
printf "g []str = with-len(0)\ng.push('ok')\nprint(g[0])\n" > "$OUTDIR/preflight.no"
echo "[noui-tests] 工具链预检：$NO -> $("$NO" version 2>&1 | head -1)"
if [ -n "$TIMEOUT_CMD" ]; then
  # TIMEOUT_CMD 故意不引号：形如 "gtimeout -k 10"，需要按词拆开。
  $TIMEOUT_CMD "$RUN_TIMEOUT" "$NO" run -cc "$CCWRAP" "$OUTDIR/preflight.no" >/dev/null 2>&1
else
  "$NO" run -cc "$CCWRAP" "$OUTDIR/preflight.no" >/dev/null 2>&1
fi
rc=$?
if [ "$rc" -ne 0 ]; then
  echo "[noui-tests] 工具链预检失败：编译器无法编译运行最小程序（rc=${rc}）。" >&2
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
# 单个测试墙钟上限：默认 RUN_TIMEOUT；全量 smoke 的 mui-tokens.no 需加载 129 个
# 组件模块（本地编译 91-114s），CI macos-latest 3 核下 ~2x 会撞 180s，单独放宽。
test_timeout="$RUN_TIMEOUT"
[ "$name" = "mui-tokens.no" ] && test_timeout="$TOKENS_TIMEOUT"
if [ -n "$TIMEOUT_CMD" ]; then
  # TIMEOUT_CMD 故意不引号：形如 "gtimeout -k 10"，需要按词拆开。
  $TIMEOUT_CMD "$test_timeout" "$NO" run -cc "$CCWRAP" "$t" >"$log" 2>&1
else
  "$NO" run -cc "$CCWRAP" "$t" >"$log" 2>&1
fi
rc=$?
secs=$(( $(date +%s) - start ))
# nolang 里 (!ok) -> { ...; exit(1) } 分支中的 exit(1) 不会终止进程（实测：
# 分支内 exit(1) 后仍继续执行、退出码 0），所以只看退出码会吞掉失败；
# 日志中出现 "FAILED" 一律按 FAIL 处理。
if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
  verdict=TIMEOUT
elif [ "$rc" -eq 0 ] && grep -q "FAILED" "$log"; then
  rc=1
  verdict=FAIL
elif [ "$rc" -eq 0 ]; then
  verdict=PASS
else
  verdict=FAIL
fi
printf '%s\t%s\t%s\n' "$verdict" "$rc" "$secs" >"$res"
# 逐条打到 stdout：CI 日志此前只在最后汇总，19 分钟静默无法定位卡点。
printf '[noui-tests] %-30s %s (%ss)\n' "$name" "$verdict" "$secs"
EOS
chmod +x "$OUTDIR/run-one.sh"
export OUTDIR NO CCWRAP

echo "[noui-tests] 测试数：$(echo $TESTS | wc -w | tr -d ' ')　并行度：${JOBS}　帧闸：${NOUI_MAX_FRAMES}"
echo "[noui-tests] 日志目录：$OUTDIR"

expected=0
for t in $TESTS; do expected=$((expected + 1)); done
if [ "$expected" -eq 0 ]; then
  echo "[noui-tests] 错误：没有可运行的测试（tests/*.no 为空或全被跳过）" >&2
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
echo "======== [noui-tests] 汇总 ========"
echo "通过 ${pass} / ${total}　（超时 ${to}）"
if [ "$total" -ne "$expected" ] || [ "$xargs_rc" -ne 0 ]; then
  echo "[noui-tests] 错误：应有 ${expected} 个结果、实收 ${total} 个（xargs rc=${xargs_rc}）。" >&2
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
