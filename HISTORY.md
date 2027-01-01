# noui Release History

> **历史说明（2027-01-01）**：C shim（`noui/src/shim/`、`build-shims.sh`）已移除，平台能力全部迁至 `noui/src/plat/*.no`（`#{c}` FFI / `#{cstruct}` / `fn`/`fn!` 回调）。下文涉及 shim 的条目为阶段历史记录，不代表当前实现。

## v0.1.25

- feat(noui): migrate the platform layer to pure Nolang — SDL3 direct FFI (`#{c}`), `#{cstruct}` layout declarations and `fn`/`fn!` C callbacks (`noui/src/plat/{sdl,gpu,native,abi}.no`); remove the C shim (`noui/src/shim/`, `build-shims.sh`) and stop shipping macOS shim static libs in releases
- refactor(noui): adapt to compiler v0.4.92–v0.4.97 — rename `select` components/modules to `selectbox` (`select` is a hard keyword), add `#{native}` module headers for FFI declarations, and prefix module globals to avoid std symbol collisions
- feat(calendar): fetch weather in a `th` background thread inside the `awy` group (`chan[str]` + non-blocking `recv-timeout(0)` polling) instead of a `std/process` + `std/ipc` child process
- feat(nocode): add a standalone Zed-style native code editor package built on noui (buffer / highlight / brackets / fold / search / git / terminal / LSP) and register it in `workspace.noml`
- chore(deps): bump the pinned Nolang compiler to v0.4.97 (`noui` / `calendar` / `nocode` `package.noml`, CI test/release workflows, install docs)
- fix(ci): drop the shim build step from the test/release workflows and release assets
- docs: update installation / intro / usage / wasm docs for the shim-less layout and add `compiler-issues/` minimal compiler repros

## v0.1.24

- feat(calendar): fetch weather in a dedicated Nolang background process via `std/process` + `std/ipc` socketpair, calling `http.get` directly (implicit coroutine coloring, no explicit `awy { co }`) and polling results non-blockingly on the UI thread
- refactor(shim): remove the C background HTTP worker (`noui_http_async_*`, detached pthread + curl) and its FFI declarations from `noui/src/shim`
- fix(calendar): use `noui/src/plat/sdl` for window/cursor/title calls instead of missing C FFI symbols, align `calendar/package.noml` to compiler v0.4.90, and reap the background process on exit

## v0.1.23

- chore(config): local `.workspace.noml` (gitignored) overrides the committed `workspace.noml` for personal source checkouts, while `noui/package.noml` declares `noimg@github.com/lizongying/notools` as an unversioned prebuilt-AST dependency for CI
- chore(deps): bump the pinned Nolang compiler to v0.4.90 (supports unversioned AST dependencies; automatically picks the latest release containing `<tool>-ast.zip`)
- fix(ci): drop the `../notools/noimg` checkout step and keep isolated `workspace.noml` in cross-builds so `noimg` resolves through the AST dependency

## v0.1.22

- fix(release): isolate the temporary no-GPU `package.noml` with its own `workspace.noml` so `no build` no longer picks up `noui-gpu-shim` from the parent workspace (darwin/amd64, Linux and Windows cross-builds)
- chore(deps): bump the pinned Nolang compiler to v0.4.89 (`package.noml`, CI test/release workflows, install docs)
- refactor(core): replace optional value handlers with inline `??` / `?=` coalescing across app, dv-app, core, mui and no-scene modules, and remove trivial zero-arg global-pool getter wrappers
- refactor(shim): simplify GPU shim build and migrate PNG decoding to the `noimg` module
- fix(ci): check out the `../notools/noimg` workspace dependency and expose LLVM tools on PATH for the pure-Go compiler fallback (supersedes v0.1.20/v0.1.21, whose release jobs failed)

## v0.1.21

- chore(deps): bump the pinned Nolang compiler to v0.4.89 (`package.noml`, CI test/release workflows, install docs)
- refactor(core): replace optional value handlers with inline `??` / `?=` coalescing across app, dv-app, core, mui and no-scene modules, and remove trivial zero-arg global-pool getter wrappers
- refactor(shim): simplify GPU shim build and migrate PNG decoding to the `noimg` module
- fix(ci): check out the `../notools/noimg` workspace dependency and expose LLVM tools on PATH for the pure-Go compiler fallback (supersedes v0.1.20, whose release job failed on the missing noimg checkout)

## v0.1.20

- chore(deps): bump the pinned Nolang compiler to v0.4.89 (`package.noml`, CI test/release workflows, install docs)
- refactor(core): replace optional value handlers with inline `??` / `?=` coalescing across app, dv-app, core, mui and no-scene modules, and remove trivial zero-arg global-pool getter wrappers
- refactor(shim): simplify GPU shim build and migrate PNG decoding to the `noimg` module

## v0.1.19

- test(ci): give the full-sweep `mui-tokens.no` smoke test its own 360s wall-clock budget (all other tests stay at 180s), fixing the last Test CI timeout on 3-core macOS runners

## v0.1.18

- test(mui): replace the `mui/widgets` aggregate facade import with on-demand module imports in mui-events/methods/props/tokens, cutting per-test compile time from ~78s to ~21-26s so the headless suite no longer hits the 180s wall-clock timeout on 3-core CI runners

## v0.1.17

- fix(release): guard POSIX-only `fork/waitpid/execl` async-HTTP code with `#ifndef _WIN32` so Windows cross-build no longer fails on missing `sys/wait.h`; Windows weather falls back to default data (state=3 → `w-fallback`)
- feat(calendar): title bar shows 日曆, remove oversized right-side day number, reformat selected date to `YYYY年MM月DD日 星期` (native implementation + HTML spec kept in sync)

## v0.1.15

- chore(deps): bump the pinned Nolang compiler to v0.4.70 in package.noml and CI test/release workflows
- docs(downstream): update the AST package Nolang requirement note to v0.4.70

## v0.1.13

- chore(deps): bump pinned Nolang compiler to v0.4.60 (package.noml, CI test/release, install docs)
- feat(window-ext): add maximized state (WE-F-MAX=16) via SDL_MaximizeWindow/RestoreWindow; status panel 8 to 9 rows
- fix(window-ext): dispatch window properties to GPU backend (app-window-push-gpu / -sdl) — GPU window lives in g_win, not g_window, so the SDL_Render setters were no-ops
- test: extend no-window-ext to 100 assertions, add maximized key `x` to main-window-ext demo
- docs: sync README / ARCHITECTURE-NOTES / components-catalog for maximized flag and GPU dispatch

## v0.1.10

- feat(app): add `app-img-free`, `app-img-pixel`, `app-text-cache-count`, `app-handle-close`
- feat(entity): add `entity-unobserve` / `entity-destroy`, destroy-aware `entity-valid`
- fix(shim): decode PNG as ABGR8888 so software readback matches RGBA byte order
- fix(shim): stop swallowing `SDL_EVENT_WINDOW_CLOSE_REQUESTED` (multi-window close)
- fix(shim): guard Uint32 texture sizes and release LRU textures at frame end
- fix(shim): clear GPU op queue on early-return paths (no duplicate draw next frame)
- fix(scene): closed dialogs no longer swallow clicks; flow grow clamps negative space
- fix(editor): slice text by code point so CJK / emoji survive `set-text`
- fix(dv): route Enter to the focused editor, floor window-range start index
- perf(shim): cache software text textures per window/color/string (LRU 256)
- perf(scene): memoize `cs-measure` within each layout pass
- perf(dv): reuse palette / command hit-table regions instead of appending per sync
- feat(ci): pin Nolang to v0.4.51, allow ccwrap prefix overrides, preflight toolchain
- fix(ci): run tests on branches only so tag pushes don't starve the release runner
- fix(ci): write release notes to `release-notes.md`; `history.md` collided with
  `HISTORY.md` on case-insensitive macOS runners and truncated the body to empty
- fix(ci): apply release notes with `gh release edit` — action-gh-release skips
  `body_path` when it reuses an existing release for the tag
- test: add 8 regression suites covering the fixes above (151 total)

## v0.1.9

- chore(package): bump pinned Nolang compiler to v0.4.49

## v0.1.8

- feat(ci): expand demo matrix to 6 platforms (darwin/linux/windows × amd64/arm64)
- feat(build): cross-build darwin/amd64 via Apple clang and windows/arm64 via SDL3 VC.zip
- docs(readme): update release assets to 6-platform matrix with per-arch runtime DLLs

## v0.1.7

- fix(ci): copy SDL3 runtime DLLs with correct mingw path for Windows demo

## v0.1.6

- fix(ci): resolve Windows cross-build SDL3/zlib library paths, publish runtime DLLs

## v0.1.5

- fix(ci): build only zlibstatic on Windows to avoid missing windres

## v0.1.4

- feat(ci): cross-build darwin/linux/windows demos via zig, publish 6 assets
- feat(build): add build-cross.sh for SDL3/ttf/zlib source cross-compilation
- docs(readme): document 3-platform demo assets and backend limitations

## v0.1.3

- feat(release): publish platform-independent noui-ast.zip for `no add` consumers
- docs(readme): document importing noui as a Nolang dependency via `no add`
- chore(package): fill in repository metadata and pin compiler to v0.4.44
- feat(sync-agents): add Makefile target and remote sync script for agents
- docs(skills): refresh nolang app/core skills with std and syntax notes
- chore(gitignore): ignore dist-release, tmp and sync manifest files

## v0.1.2

- fix(release): repair PATH override that broke macOS asset build step

## v0.1.1

- feat(release): attach darwin/arm64 shim static libs and demo binary as release assets
- ci(release): build shim + demo on macOS runner with sha256 checksums

## v0.1.0

- feat(noui): migrate 88-stage GPUI-style UI kernel from nolang into standalone repo
- feat(ui): add component library, declarative view layer and SDL3 shim backends
- test(noui): add ~150 headless tests with frame-gate runner
- ci: add setup-nolang action and macOS headless test workflow
