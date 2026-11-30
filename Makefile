NO_LANG_REPO   ?= https://github.com/lizongying/nolang.git
NO_LANG_BRANCH ?= main
AGENTS_DIR     ?= .agents
SYNC_ARGS      ?=

.PHONY: help sync-agents

help:
	@printf '%s\n' \
	  'make sync-agents   refresh .agents/{skills,rules} from $(NO_LANG_REPO) ($(NO_LANG_BRANCH))' \
	  'make help          show this help'

# Fetch skills/rules from the nolang repo and update working-tree files.
# Refuse dirty targets unless --force is passed through SYNC_ARGS; local-only
# files are kept. See scripts/sync-agents-remote.sh.
sync-agents:
	@NO_LANG_REPO="$(NO_LANG_REPO)" NO_LANG_BRANCH="$(NO_LANG_BRANCH)" \
	    AGENTS_DIR="$(AGENTS_DIR)" sh scripts/sync-agents-remote.sh $(SYNC_ARGS)
