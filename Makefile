NO_LANG_REPO   ?= https://github.com/lizongying/nolang.git
NO_LANG_BRANCH ?= main
AGENTS_DIR     ?= .agents
SYNC_ARGS      ?=

# calendar（独立 package）启动配置
# NO 可用环境变量覆盖：make calendar-run NO=/path/to/no
NO             ?= no
CCWRAP         := noui/ccwrap.sh
CAL_BIN        := calendar/dist/calendar
SDL_LIB_PATH   := /opt/homebrew/opt/sdl3/lib:/opt/homebrew/opt/sdl3_ttf/lib
export DYLD_LIBRARY_PATH := $(SDL_LIB_PATH):$(DYLD_LIBRARY_PATH)
NOCODE_BIN     := dist/nocode

.PHONY: help sync-agents calendar-build calendar-run calendar-headless calendar-test \
        nocode-build nocode-run nocode-headless nocode-test nocode-package

help:
	@printf '%s\n' \
	  'make sync-agents        refresh .agents/{skills,rules} from $(NO_LANG_REPO) ($(NO_LANG_BRANCH))' \
	  'make nocode-build       build the nocode editor (dist/nocode)' \
	  'make nocode-run         build and run the nocode window' \
	  'make nocode-headless    build + run nocode headless (auto-exit after 120 frames)' \
	  'make nocode-test        run the nocode headless test suite (scripts/run-nocode-tests.sh)' \
	  'make nocode-package     cross-build nocode binaries for 6 platforms (dist/nocode-*, includes Windows exe + SDL3 DLLs, VER=vX.Y.Z)' \
	  'make calendar-build     build the standalone calendar package' \
	  'make calendar-run       build and run the calendar window (runs until ESC/q/window close)' \
	  'make calendar-headless  build + run with dummy SDL drivers (auto-exit after 900 frames)' \
	  'make calendar-test      run calendar/tests/calendar.no' \
	  'make help               show this help'

# Fetch skills/rules from the nolang repo and update working-tree files.
# Refuse dirty targets unless --force is passed through SYNC_ARGS; local-only
# files are kept. See scripts/sync-agents-remote.sh.
sync-agents:
	@NO_LANG_REPO="$(NO_LANG_REPO)" NO_LANG_BRANCH="$(NO_LANG_BRANCH)" \
	    AGENTS_DIR="$(AGENTS_DIR)" sh scripts/sync-agents-remote.sh $(SYNC_ARGS)

# ---- nocode package（基于 noui 的编辑器）----

nocode-build:
	$(NO) build -cc $(CCWRAP) -o $(NOCODE_BIN) nocode

nocode-run: nocode-build
	$(NOCODE_BIN)

nocode-headless: nocode-build
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy NOUI_MAX_FRAMES=120 $(NOCODE_BIN)

nocode-test:
	NO="$(NO)" sh nocode/scripts/run-nocode-tests.sh

# 交叉打包（darwin/linux/windows × arm64/amd64）：需要 clang/cmake/zig 与 noterm 源码（NOTERM_DIR）
nocode-package:
	NO="$(NO)" sh nocode/scripts/build-cross.sh $(or $(VER),dev) all

# ---- calendar package ----

calendar-build:
	@mkdir -p calendar/dist
	$(NO) build -cc $(CCWRAP) -o $(CAL_BIN) calendar

calendar-run: calendar-build
	$(CAL_BIN)

calendar-headless: calendar-build
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy NOUI_WEATHER=1 NOUI_MAX_FRAMES=900 $(CAL_BIN)

calendar-test:
	$(NO) run -cc $(CCWRAP) calendar/tests/calendar.no
