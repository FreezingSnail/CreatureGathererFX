#!/usr/bin/env bash
# Print the canonical absolute path of a compatible map-native cgfx-tools.
#
# Selection order:
#   1. Explicit CGFX_TOOLS (environment or make variable): the value is a
#      basename resolved on PATH or a path with a directory component. An
#      explicit choice is validated and never silently replaced; an
#      incompatible explicit tool is a hard error.
#   2. A compatible cgfx-tools already on PATH (documented CI/install use).
#   3. The sibling CreatureGathererTools checkout beside this repository:
#      ../CreatureGathererTools/target/debug/cgfx-tools, then
#      ../CreatureGathererTools/target/release/cgfx-tools.
#
# Compatibility is probed with --help (fast, no project load): every
# generation capability the Makefile needs must be advertised, and the
# legacy CSV-era --opponents-csv/--opponents-output flags must be absent.
# The stale installed tool advertises all current flags plus those legacy
# markers, so the legacy check is what rejects it.
#
# Output is canonicalised (physical directory, symlink chain resolved) so
# the same binary fingerprints identically regardless of how PATH spelled
# it (relative segments, symlinked directories, trailing components).
set -u

required_capabilities='--project --arena-csv --arena-output --type-table-csv --type-table-output --consumables-csv --consumables-output --sprite-config --emit-fixtures --pack --layout --assert-layout-equivalent'

fail() {
    printf 'resolve-cgfx-tools: %s\n' "$1" >&2
    exit 1
}

root_arg=${1:-.}
root=$(CDPATH= cd -- "$root_arg" 2>/dev/null && pwd -P) || fail "cannot resolve project root: $root_arg"

canonical() {
    # $1: path, possibly relative, with a directory component.
    local path=$1 dir base target link hops
    hops=0
    while :; do
        dir=$(dirname -- "$path")
        base=$(basename -- "$path")
        dir=$(CDPATH= cd -- "$dir" 2>/dev/null && pwd -P) || return 1
        target="$dir/$base"
        if test -L "$target"; then
            hops=$((hops + 1))
            test "$hops" -le 40 || return 1
            link=$(readlink "$target") || return 1
            case $link in
                /*) path=$link ;;
                *) path="$dir/$link" ;;
            esac
            continue
        fi
        printf '%s\n' "$target"
        return 0
    done
}

compatible() {
    local tool=$1 help capability
    test -x "$tool" || return 1
    help=$("$tool" --help 2>&1) || return 1
    test -n "$help" || return 1
    for capability in $required_capabilities; do
        printf '%s\n' "$help" | grep -Eq -- "(^|[[:space:]])$capability([[:space:]=]|$)" || return 1
    done
    if printf '%s\n' "$help" | grep -Eq -- '(^|[[:space:]])--opponents-(csv|output)([[:space:]=]|$)'; then
        return 1
    fi
    return 0
}

select_candidate() {
    # $1: candidate path (may be relative). Prints canonical path on success.
    local candidate canon
    candidate=$(canonical "$1") || return 1
    compatible "$candidate" || return 1
    printf '%s\n' "$candidate"
}

# 1. Explicit choice: validate, never fall back silently.
if test -n "${CGFX_TOOLS:-}"; then
    explicit=$CGFX_TOOLS
    case $explicit in
        */*) candidate=$explicit ;;
        *)
            command -v "$explicit" >/dev/null 2>&1 || \
                fail "explicit CGFX_TOOLS=$explicit is not on PATH; refusing to fall back silently"
            candidate=$(command -v "$explicit")
            ;;
    esac
    if resolved=$(select_candidate "$candidate"); then
        printf '%s\n' "$resolved"
        exit 0
    fi
    fail "explicit CGFX_TOOLS=$explicit is missing or is not a compatible map-native cgfx-tools (required generation flags missing or legacy --opponents-* flags present); refusing to fall back silently"
fi

# 2. Compatible tool already on PATH wins over the sibling checkout.
rejected=''
if path_tool=$(command -v cgfx-tools 2>/dev/null); then
    if resolved=$(select_candidate "$path_tool"); then
        printf '%s\n' "$resolved"
        exit 0
    fi
    rejected="PATH cgfx-tools ($path_tool) is incompatible (legacy or incomplete)"
fi

# 3. Sibling checkout beside this repository, debug build first.
for sibling in \
    "$root/../CreatureGathererTools/target/debug/cgfx-tools" \
    "$root/../CreatureGathererTools/target/release/cgfx-tools"; do
    test -f "$sibling" || continue
    if resolved=$(select_candidate "$sibling"); then
        printf '%s\n' "$resolved"
        exit 0
    fi
done

message='no compatible cgfx-tools found'
test -z "$rejected" || message="$message; $rejected"
fail "$message; build the sibling CreatureGathererTools (cargo build --locked -p cgfx-core --bin cgfx-tools), install a compatible cgfx-tools on PATH, or set CGFX_TOOLS=/path/to/cgfx-tools"
