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

.PHONY: help sync-agents calendar-shims calendar-build calendar-run calendar-headless calendar-test

help:
	@printf '%s\n' \
	  'make sync-agents        refresh .agents/{skills,rules} from $(NO_LANG_REPO) ($(NO_LANG_BRANCH))' \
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

# ---- calendar package ----

# 仅在 shim 静态库缺失时构建（幂等）。
calendar-shims:
	@if [ ! -f noui/dist/libnoui-shim.a ]; then \
	    echo '[1/2] build C shims'; \
	    sh noui/build-shims.sh; \
	fi

calendar-build: calendar-shims
	@mkdir -p calendar/dist
	$(NO) build -cc $(CCWRAP) -o $(CAL_BIN) calendar

calendar-run: calendar-build
	$(CAL_BIN)

calendar-headless: calendar-build
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy NOUI_WEATHER=1 NOUI_MAX_FRAMES=900 $(CAL_BIN)

calendar-test: calendar-shims
	$(NO) run -cc $(CCWRAP) calendar/tests/calendar.no
