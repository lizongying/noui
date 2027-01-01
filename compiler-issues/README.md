# 编译器问题最小复现（Nolang v0.4.95）

本目录记录在 `noui` / `nocode` 开发中遇到的 Nolang 编译器问题，每个 `.no` 文件都是可直接运行的最小复现。

- 验证编译器：`/Users/lizongying/IdeaProjects/no/bin/no`（`v0.4.95-dirty`，2027-01-01 19:26 构建，macOS arm64）；`bin/no-v0.4.95` 同样复现。
- 运行方式：在仓库根执行 `no run compiler-issues/<文件>.no`（或进入本目录 `no run <文件>.no`）。
- 每个文件只放**单一**最小场景，不要往坏例文件里追加对照代码——新增语句可能改变栈槽/生命周期布局，复现会变得不稳定（调试时已遇到）。

## 已确认缺陷

### 01. `str.bytes()` 借用视图悬空：源字符串在视图元素读取前被 `str_free`

- 文件：`01-str-bytes-view-dangling.no`
- 期望：`len=5 v=104`；实际：`len=5 v=0`
- 现象：局部 `s = 'hello'`，`bs = s.bytes()`；`bs.len()` 为 5（正常），但 `bs[0]` 读出 `0`（不是回退默认值 99，说明索引返回了 `ok(0)`）。
- 根因：`s.bytes()` 是零拷贝借用视图（`%vec{len, cap=0, data=s.data}`，codegen 内建构造）。用 `no build -v` 查看生成的 `.ll`，编译器在 `bs[i]` 的 bounds check / `load i8` **之前**就插入了 `call void @str_free(%str-long s)`——因为 `s` 的最后一次直接使用是 `s.bytes()`，作用域结束 drop 就放在了那里；随后视图经已释放的 data 指针读取（释放后内存为 0）。优化后整个 `@probe` 甚至被折叠成 `store i64 0`。
- 对照：`01b-str-bytes-view-control.no`（`to-bytes()` 拷贝副本、以及作为函数参数传入的字符串均正常——参数是借用、不拥有所有权、不会被释放）。
- 影响与规避：`nocode/src/brackets.no` 的全量扫描曾因此读到全 0，改用 `s.to-bytes()` 后正常。当前 `nocode` 里仍用 `bytes()` 的两处（`util.no` 的 `byte-at`、`frame.no` 的 `mix-str`）都是参数传入，暂安全。
- 规避：需要按下标反复读字节时用 `s.to-bytes()` 拷贝副本。

### 02. 顶层全局字符串拼接初始化，在函数内读回空串

- 文件：`02-global-string-concat-empty.no`
- 期望：`top=[/tmp/x/c1]` 且 `R1=[/tmp/x/c1]`；实际：`top=[/tmp/x/c1]`、`R1=[]`
- 现象：`BASE = '/tmp/x'`、`R1 = BASE - '/c1'` 顶层直接打印正常，但另一函数 `show()` 内读取 `R1` 得到空串。
- 规避：常量直接写完整字符串字面量（不要用全局拼接初始化后在函数内引用）。
- 该现象在 `nocode/tests/` 中曾以 `R1 = BASE - '/c1'` 出现，当时改用完整字面量绕过。

## 已确认不是缺陷（语言规则 / 有意诊断），仅备查

以下情况开发中曾被误当编译器 bug，最小验证后确认是语言语义或明确的诊断规则，列此避免重复踩坑：

1. **同级箭头分支不是 else-if**：`x == 0 -> { x = 1 }` 后面紧跟 `x == 1 -> { ... }`，同一轮第二轮条件就会命中（各分支是独立的 `if`，按顺序求值）。
   ```no
   x = 0
   x == 0 -> {
       x = 1
   }
   x == 1 -> {
       print('hit') ; 会打印
   }
   ```
2. **禁止嵌套 `??`**：`(f[1] ?? '0').to-i64() ?? 0` 报 `'??' / '??' cannot be nested ... [c0nlc001]`；需拆两步。
3. **`i = i + 1` 是 `?i64`**：`+` 带溢出检查返回 option，不能直接赋给 `i64` 局部，报 `cannot assign ?i64 value to i64 variable`；需 place-match 解包或走 `util.add`。
4. **局部变量名与 std 短名表冲突**（`raw`/`line`/`word`/`list`/`path`/`txt`/`num`/`arr`/`os`/`err` 等约 170 个）、**`?T` 不能隐式传 `T` 形参**：均为 2027-01-01 起的更严格诊断（见 `nocode/README.md` 第 11 条），属预期行为。

## 未复测的历史记录

`nocode/README.md`「已知限制 / 编译器问题记录」第 2、3、4、9 条（字符串 `?str` 解包、局部拼接串 split、`util.div` 与 std 重名、标量全局在箭头分支内赋值）在本次最小用例中只抽测了第 9 条（未复现）；其余未复测，原记录保留。如再遇到可在此目录补最小文件。
