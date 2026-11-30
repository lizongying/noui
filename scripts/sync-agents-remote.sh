#!/bin/sh
# Sync .agents/{skills,rules} from the nolang repo.
# Exports the fetched commit with `git archive` instead of checking it out:
# no git checkout/reset/stash. The script updates working-tree files under
# .agents/{skills,rules}; local-only files are preserved unless --prune is
# used for paths recorded in the previous sync manifest. Plans/specs are
# left alone.
#
#   sh scripts/sync-agents-remote.sh [options]
#
# Defaults: NO_LANG_REPO, NO_LANG_BRANCH, AGENTS_DIR (see --help).

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(dirname "$SCRIPT_DIR")

REPO=${NO_LANG_REPO:-https://github.com/lizongying/nolang.git}
BRANCH=${NO_LANG_BRANCH:-main}
AGENTS_DIR=${AGENTS_DIR:-.agents}
FORCE=0
DRY_RUN=0
PRUNE=0
MANIFEST_NAME=.sync-agents-remote-manifest

die() { printf 'sync-agents-remote: %s\n' "$*" >&2; exit 1; }

while [ "$#" -gt 0 ]; do
    case "$1" in
        --repo=*)       REPO=${1#*=}; shift ;;
        --repo)         [ "$#" -ge 2 ] || die '--repo needs a URL'; REPO=$2; shift 2 ;;
        --branch=*)     BRANCH=${1#*=}; shift ;;
        --branch)       [ "$#" -ge 2 ] || die '--branch needs a ref'; BRANCH=$2; shift 2 ;;
        --agents-dir=*) AGENTS_DIR=${1#*=}; shift ;;
        --agents-dir)   [ "$#" -ge 2 ] || die '--agents-dir needs a directory'; AGENTS_DIR=$2; shift 2 ;;
        --force)        FORCE=1; shift ;;
        --dry-run)      DRY_RUN=1; shift ;;
        --prune)        PRUNE=1; shift ;;
        -h|--help)
            cat <<'EOF'
Usage: sh scripts/sync-agents-remote.sh [options]

Fetch .agents/skills and .agents/rules from the nolang repo and copy them
into .agents/{skills,rules}. Local-only files are preserved by default.

Options:
  --repo=URL         git remote (default: https://github.com/lizongying/nolang.git)
  --branch=REF       branch/tag to fetch (default: main)
  --agents-dir=DIR   canonical agents root (default: .agents, relative to repo root)
  --force            overwrite even when the target has uncommitted changes
  --dry-run          show planned changes without modifying the target
  --prune            remove previously synced files that disappeared upstream

Environment: NO_LANG_REPO, NO_LANG_BRANCH, AGENTS_DIR
EOF
            exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done

case "$AGENTS_DIR" in
    /*) ;;
    *)  AGENTS_DIR="$ROOT/$AGENTS_DIR" ;;
esac

for cmd in git tar rsync grep find cp; do
    command -v "$cmd" >/dev/null 2>&1 || die "required command not found: $cmd"
done

if [ "$DRY_RUN" -eq 0 ] && [ "$FORCE" -eq 0 ]; then
    repo_top=$(git -C "$ROOT" rev-parse --show-toplevel 2>/dev/null || true)
    if [ -n "$repo_top" ]; then
        case "$AGENTS_DIR" in
            "$repo_top"/*) agents_rel=${AGENTS_DIR#"$repo_top"/} ;;
            *) agents_rel= ;;
        esac
        if [ -n "$agents_rel" ] && \
           [ -n "$(git -C "$repo_top" status --porcelain -- "$agents_rel/skills" "$agents_rel/rules")" ]; then
            die "target has uncommitted changes; rerun with --force to overwrite"
        fi
    fi
fi

mkdir -p "$ROOT/tmp"
tmp=$(mktemp -d "$ROOT/tmp/sync-agents-remote.XXXXXX")
trap 'rm -rf "$tmp"' 0 1 2 15

printf '==> Fetching .agents/{skills,rules} from %s (%s)...\n' "$REPO" "$BRANCH"
git init -q "$tmp/repo"
git -C "$tmp/repo" remote add origin "$REPO"
git -C "$tmp/repo" fetch -q --depth=1 origin "$BRANCH"
git -C "$tmp/repo" archive FETCH_HEAD .agents/skills .agents/rules > "$tmp/agents.tar"
tar -xf "$tmp/agents.tar" -C "$tmp"

(
    cd "$tmp/.agents"
    find skills rules \( -type f -o -type l \) -print
) > "$tmp/manifest.new"

manifest="$AGENTS_DIR/$MANIFEST_NAME"

prune_stale() {
    [ "$PRUNE" -eq 1 ] || return 0
    if [ ! -f "$manifest" ]; then
        printf '==> No previous manifest; nothing to prune.\n'
        return 0
    fi
    while IFS= read -r rel; do
        case "$rel" in
            skills/*|rules/*) ;;
            *) continue ;;
        esac
        case "$rel" in
            *"/../"*|../*|*/..|..) die "unsafe path in manifest: $rel" ;;
        esac
        if grep -Fqx "$rel" "$tmp/manifest.new"; then
            continue
        fi
        path="$AGENTS_DIR/$rel"
        if [ -f "$path" ] || [ -L "$path" ]; then
            if [ "$DRY_RUN" -eq 1 ]; then
                printf 'would prune %s\n' "$rel"
            else
                rm -f "$path"
                printf 'pruned %s\n' "$rel"
            fi
        fi
    done < "$manifest"
}

if [ "$DRY_RUN" -eq 1 ]; then
    rsync -a --dry-run --itemize-changes "$tmp/.agents/skills/" "$AGENTS_DIR/skills/"
    rsync -a --dry-run --itemize-changes "$tmp/.agents/rules/" "$AGENTS_DIR/rules/"
    prune_stale
    printf '==> Dry run complete; no target files changed.\n'
else
    mkdir -p "$AGENTS_DIR/skills" "$AGENTS_DIR/rules"
    prune_stale
    rsync -a "$tmp/.agents/skills/" "$AGENTS_DIR/skills/"
    rsync -a "$tmp/.agents/rules/" "$AGENTS_DIR/rules/"
    cp "$tmp/manifest.new" "$manifest"
    printf '==> Done. Skills -> %s/skills/, rules -> %s/rules/\n' "$AGENTS_DIR" "$AGENTS_DIR"
fi
