#!/usr/bin/env bash
# Permanent regression coverage for durable cgfx-tools selection.
#
# Fabricates three tool identities in an isolated tree: a stale legacy
# (CSV-era) tool first on PATH, a compatible tool elsewhere on PATH, and a
# compatible sibling CreatureGathererTools build. Verifies resolver
# precedence and fail-closed explicit choices, then drives the real
# ensure-generated.sh through a stub Makefile whose gen/gen-if-needed
# recipes mirror the production Makefile shape (recursive make, resolver
# per recipe, manifest + stamp recording) to prove stale-cache
# regeneration uses the resolved tool, records an aligned fingerprint,
# warm reuse skips generation untouched, and failed regeneration records
# no stamp. No Ardens, AVR build, or real cgfx-tools is exercised.
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
tmp_parent=${TMPDIR:-/tmp}
tmp=$(mktemp -d "${tmp_parent%/}/cgfx-resolve-tools.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
tmp=$(CDPATH= cd -- "$tmp" && pwd -P)

project="$tmp/project"
sibling="$tmp/CreatureGathererTools"
sibling_debug="$sibling/target/debug/cgfx-tools"
sibling_release="$sibling/target/release/cgfx-tools"
path_tool="$tmp/pathbin/cgfx-tools"
stale_tool="$tmp/stalebin/cgfx-tools"
tool_log="$tmp/tool-generations.log"
fail_marker="$tmp/tool-fail"
: >"$tool_log"

canonical_path() {
    local p=$1
    CDPATH= cd -- "$(dirname -- "$p")" && printf '%s/%s\n' "$PWD" "$(basename -- "$p")"
}

make_fake_tool() {
    # $1 path, $2 version, $3 stale flag (1 advertises legacy --opponents-*)
    local path=$1 version=$2 stale=$3
    mkdir -p "$(dirname -- "$path")"
    cat >"$path" <<EOF
#!/bin/sh
tool_version='$version'
stale=$stale
log='$tool_log'
fail_marker='$fail_marker'
case "\${1:-}" in
    --help)
        for option in --project --arena-csv --arena-output --type-table-csv \\
            --type-table-output --consumables-csv --consumables-output \\
            --sprite-config --emit-fixtures --pack --layout \\
            --assert-layout-equivalent; do
            printf '  %s\n' "\$option"
        done
        if test "\$stale" = 1; then
            printf '  --opponents-csv\n  --opponents-output\n'
        fi
        ;;
    --version)
        printf '%s\n' "cgfx-tools \$tool_version"
        ;;
    *)
        self=\$(CDPATH= cd -- "\$(dirname -- "\$0")" && pwd -P)/\$(basename -- "\$0")
        printf '%s %s\n' "\$self" "\$*" >>"\$log"
        if test -f "\$fail_marker"; then
            exit 3
        fi
        ;;
esac
exit 0
EOF
    chmod +x "$path"
}

make_fake_tool "$sibling_debug" '0.3.0+g5ibling000d' 0
make_fake_tool "$sibling_release" '0.3.0+g5ibling000r' 0
make_fake_tool "$path_tool" '0.3.0+gpath00000' 0
make_fake_tool "$stale_tool" '0.3.0+g5tale0000' 1

resolver="$root/tools/resolve-cgfx-tools.sh"
sibling_debug=$(canonical_path "$sibling_debug")
sibling_release=$(canonical_path "$sibling_release")
path_tool=$(canonical_path "$path_tool")
stale_tool=$(canonical_path "$stale_tool")
stale_bin=$(dirname -- "$stale_tool")
path_bin=$(dirname -- "$path_tool")

resolve_with() {
    # $1 PATH value, $2 CGFX_TOOLS value (empty = unset semantics)
    PATH="$1" CGFX_TOOLS="$2" "$resolver" "$project"
}

# --- Resolver precedence -------------------------------------------------
mkdir -p "$project/tools"
cp -f "$resolver" "$project/tools/resolve-cgfx-tools.sh"

# Stale legacy tool first on PATH: the compatible sibling build wins and
# the stale tool is never used for generation (fake logs generation only).
selected=$(resolve_with "$stale_bin:$PATH" '')
test "$selected" = "$sibling_debug" || {
    echo "stale PATH tool was not skipped for sibling: $selected" >&2
    exit 1
}

# A compatible PATH tool is preferred over the sibling checkout.
selected=$(resolve_with "$path_bin:$PATH" '')
test "$selected" = "$path_tool" || {
    echo "compatible PATH tool not preferred: $selected" >&2
    exit 1
}

# An explicit compatible choice wins over both PATH and sibling.
selected=$(resolve_with "$stale_bin:$PATH" "$path_tool")
test "$selected" = "$path_tool" || {
    echo "explicit CGFX_TOOLS not honoured: $selected" >&2
    exit 1
}

# An explicit incompatible or missing choice fails closed: no PATH output,
# no silent fallback to the sibling build.
if selected=$(resolve_with "$path_bin:$PATH" "$stale_tool" 2>"$tmp/explicit-stale.err"); then
    echo "explicit stale CGFX_TOOLS unexpectedly resolved: $selected" >&2
    exit 1
fi
test -z "$selected"
grep -Fq 'refusing to fall back silently' "$tmp/explicit-stale.err"
if selected=$(resolve_with "$stale_bin:$PATH" "$tmp/no-such-bin/cgfx-tools" 2>"$tmp/explicit-missing.err"); then
    echo "explicit missing CGFX_TOOLS unexpectedly resolved: $selected" >&2
    exit 1
fi
grep -Fq 'refusing to fall back silently' "$tmp/explicit-missing.err"

# Path spelling must not change identity: relative PATH segments and
# symlinked directories canonicalise to the same sibling path the
# fingerprint records.
selected=$(CDPATH= cd -- "$project" && PATH="../CreatureGathererTools/target/debug:$PATH" \
    CGFX_TOOLS= "$resolver" .)
test "$selected" = "$sibling_debug" || {
    echo "relative PATH spelling resolved differently: $selected" >&2
    exit 1
}
ln -s "$sibling/target/debug" "$tmp/debug-link"
selected=$(resolve_with "$tmp/debug-link:$PATH" '')
test "$selected" = "$sibling_debug" || {
    echo "symlinked PATH spelling resolved differently: $selected" >&2
    exit 1
}

# Release-only sibling fallback (separate tree with no debug build).
rel_root="$tmp/rel/CreatureGathererFX"
mkdir -p "$rel_root/tools" "$tmp/rel/CreatureGathererTools/target/release"
cp -f "$resolver" "$rel_root/tools/resolve-cgfx-tools.sh"
cp -f "$sibling_release" "$tmp/rel/CreatureGathererTools/target/release/cgfx-tools"
selected=$(PATH="$stale_bin:/usr/bin:/bin" CGFX_TOOLS= "$resolver" "$rel_root")
test "$selected" = "$(canonical_path "$tmp/rel/CreatureGathererTools/target/release/cgfx-tools")" || {
    echo "release-only sibling fallback failed: $selected" >&2
    exit 1
}

# --- Recursive make + ensure-generated alignment -------------------------
mkdir -p "$project"/build/gen-cache "$project"/data "$project"/maps \
    "$project"/images "$project"/fxdata/generated "$project"/src/vm \
    "$project"/src/flags "$project"/dist "$project"/tools
for path in tools/ensure-generated.sh tools/resolve-cgfx-tools.sh \
    tools/convert-music.c tools/fxdata-manifest-lib.sh \
    tools/record-fxdata-manifest.sh tools/assert-fxdata-manifest.sh \
    tools/emit-rust-teams.sh tools/emit-tool-version-stamp.sh; do
    cp -f "$root/$path" "$project/$path"
done
printf '%s\n' '{}' >"$project/cgfx-project.json"
printf '%s\n' 'layout fixture' >"$project/fxlayout.toml"
printf '%s\n' 'sprite config' >"$project/fxsprites.toml"
printf '%s\n' 'authored input' >"$project/data/source.txt"
printf '%s\n' 'map input' >"$project/maps/zone.txt"
printf '%s\n' 'image input' >"$project/images/sprite.bin"
for path in opcodes.hpp flags.hpp flag_bit_array.hpp flag_bit_array.cpp; do
    printf 'generated %s\n' "$path" >"$project/fxdata/generated/$path"
done
printf '%s\n' '{' '  "generator":{"name":"cgfx-tools","version":"fixture"}' '}' \
    >"$project/fxdata/generated/manifest.json"
cp -f "$project/fxdata/generated/opcodes.hpp" "$project/src/vm/opcodes.hpp"
cp -f "$project/fxdata/generated/flags.hpp" "$project/src/flags/flags.hpp"
cp -f "$project/fxdata/generated/flag_bit_array.hpp" "$project/src/flags/flag_bit_array.hpp"
cp -f "$project/fxdata/generated/flag_bit_array.cpp" "$project/src/flags/flag_bit_array.cpp"
printf '%s\n' 'published header' >"$project/src/fxdata.h"
printf '%s\n' image >"$project/dist/fxdata.bin"
printf '%s\n' data >"$project/dist/fxdata-data.bin"
printf '%s\n' save >"$project/dist/fxdata-save.bin"
(cd "$project" && ./tools/record-fxdata-manifest.sh fxlayout.toml \
    fxdata/generated/manifest.json)

# Stub Makefile mirroring the production gen/gen-if-needed recipe shape:
# resolution inside each recipe, exported explicit CGFX_TOOLS, recursive
# make through ensure-generated.
cat >"$project/Makefile" <<'MOCKMAKE'
CGFX_TOOLS ?=
export CGFX_TOOLS
CGFX_TOOL_RESOLVER = ./tools/resolve-cgfx-tools.sh
GEN_CACHE_STAMP ?= build/gen-cache/fingerprint
FX_LAYOUT ?= fxlayout.toml
FXDATA_MANIFEST ?= fxdata/generated/manifest.json
DIST_DIR ?= dist
FXDATA_BIN ?= $(DIST_DIR)/fxdata.bin
FXDATA_DATA_BIN ?= $(DIST_DIR)/fxdata-data.bin
FXDATA_SAVE_BIN ?= $(DIST_DIR)/fxdata-save.bin

.PHONY: gen gen-if-needed
gen:
	@set -e; \
	tool="$$($(CGFX_TOOL_RESOLVER) .)"; \
	printf '%s\n' "$$tool" >gen-tool.txt; \
	"$$tool" --project cgfx-project.json; \
	cp -f fxdata/generated/opcodes.hpp src/vm/opcodes.hpp; \
	cp -f fxdata/generated/flags.hpp src/flags/flags.hpp; \
	cp -f fxdata/generated/flag_bit_array.hpp src/flags/flag_bit_array.hpp; \
	cp -f fxdata/generated/flag_bit_array.cpp src/flags/flag_bit_array.cpp; \
	printf '%s\n' 'published header' >src/fxdata.h; \
	printf '%s\n' image >dist/fxdata.bin; \
	printf '%s\n' data >dist/fxdata-data.bin; \
	printf '%s\n' save >dist/fxdata-save.bin; \
	./tools/record-fxdata-manifest.sh fxlayout.toml fxdata/generated/manifest.json; \
	./tools/ensure-generated.sh --record . "$(GEN_CACHE_STAMP)" \
	    "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)" dist \
	    "$(DIST_DIR)" "$(FXDATA_BIN)" "$(FXDATA_DATA_BIN)" "$(FXDATA_SAVE_BIN)"

gen-if-needed:
	@./tools/ensure-generated.sh --ensure . "$(GEN_CACHE_STAMP)" \
	    "$(FX_LAYOUT)" "$(FXDATA_MANIFEST)" dist \
	    "$(DIST_DIR)" "$(FXDATA_BIN)" "$(FXDATA_DATA_BIN)" "$(FXDATA_SAVE_BIN)" \
	    -- $(MAKE) --no-print-directory -j1 gen
MOCKMAKE

sha256_file() {
    if command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk '{print $1}'
    else
        sha256sum "$1" | awk '{print $1}'
    fi
}

expected_fingerprint() {
    # Recompute the ensure-generated fingerprint for $1 independently.
    local tool=$1 file
    {
        printf 'schema=1\n'
        printf 'tool-path=%s\n' "$tool"
        printf 'tool-sha256=%s\n' "$(sha256_file "$tool")"
        for file in Makefile tools/ensure-generated.sh \
            tools/resolve-cgfx-tools.sh tools/convert-music.c \
            tools/emit-rust-teams.sh tools/emit-tool-version-stamp.sh \
            tools/record-fxdata-manifest.sh tools/assert-fxdata-manifest.sh \
            tools/fxdata-manifest-lib.sh; do
            printf '%s\t%s\n' "$file" "$(sha256_file "$project/$file")"
        done
    } | shasum -a 256 2>/dev/null | awk '{print $1}' || \
    {
        printf 'schema=1\n'
        printf 'tool-path=%s\n' "$tool"
        printf 'tool-sha256=%s\n' "$(sha256_file "$tool")"
        for file in Makefile tools/ensure-generated.sh \
            tools/resolve-cgfx-tools.sh tools/convert-music.c \
            tools/emit-rust-teams.sh tools/emit-tool-version-stamp.sh \
            tools/record-fxdata-manifest.sh tools/assert-fxdata-manifest.sh \
            tools/fxdata-manifest-lib.sh; do
            printf '%s\t%s\n' "$file" "$(sha256_file "$project/$file")"
        done
    } | sha256sum | awk '{print $1}'
}

generation_count() {
    if test -f "$tool_log"; then wc -l <"$tool_log" | tr -d ' '; else printf '0'; fi
}

stamp="$project/build/gen-cache/fingerprint"
stale_path="$stale_bin:$PATH"
wanted_fingerprint=$(expected_fingerprint "$sibling_debug")

# Cold cache: recursive make regenerates with the sibling tool despite the
# stale PATH entry, and the recorded fingerprint names that same tool.
PATH="$stale_path" CGFX_TOOLS= make --no-print-directory -C "$project" -j1 gen-if-needed
test "$(generation_count)" -eq 1
grep -Fq "$sibling_debug --project cgfx-project.json" "$tool_log"
test "$(cat "$project/gen-tool.txt")" = "$sibling_debug"
test -f "$stamp"
test "$(cat "$stamp")" = "$wanted_fingerprint" || {
    echo 'recorded fingerprint does not match the resolved sibling tool' >&2
    exit 1
}
if grep -Fq "$stale_tool" "$tool_log"; then
    echo 'stale PATH tool was invoked for generation' >&2
    exit 1
fi

# Warm reuse: an explicit compatible choice naming the same canonical
# binary (and the default stale-PATH resolution) both skip regeneration
# without touching the stamp or generated outputs.
mtime_of() {
    stat -f %m "$1" 2>/dev/null || stat -c %Y "$1"
}
touch -t 200001010000 "$stamp" "$project/src/fxdata.h" \
    "$project/dist/fxdata.bin" "$project/dist/fxdata-data.bin" \
    "$project/dist/fxdata-save.bin"
before_stamp_mtime=$(mtime_of "$stamp")
before_header_mtime=$(mtime_of "$project/src/fxdata.h")
before_image_mtime=$(mtime_of "$project/dist/fxdata.bin")
PATH="$stale_path" CGFX_TOOLS= make --no-print-directory -C "$project" -j1 gen-if-needed
PATH="$PATH" CGFX_TOOLS="$sibling_debug" make --no-print-directory -C "$project" -j1 gen-if-needed
test "$(generation_count)" -eq 1
test "$(mtime_of "$stamp")" = "$before_stamp_mtime"
test "$(mtime_of "$project/src/fxdata.h")" = "$before_header_mtime"
test "$(mtime_of "$project/dist/fxdata.bin")" = "$before_image_mtime"
test "$(cat "$stamp")" = "$wanted_fingerprint"

# An explicit incompatible choice through make fails closed and records
# no new stamp.
if PATH="$stale_path" CGFX_TOOLS="$stale_tool" \
    make --no-print-directory -C "$project" -j1 gen-if-needed >"$tmp/explicit-make.out" 2>&1; then
    echo 'explicit stale CGFX_TOOLS through make unexpectedly succeeded' >&2
    exit 1
fi
test "$(cat "$stamp")" = "$wanted_fingerprint"

# Stale cache (corrupted stamp): regeneration through recursive make uses
# the sibling again and re-records the aligned fingerprint.
printf '%s\n' 'corrupted' >"$stamp"
PATH="$stale_path" CGFX_TOOLS= make --no-print-directory -C "$project" -j1 gen-if-needed
test "$(generation_count)" -eq 2
test "$(cat "$stamp")" = "$wanted_fingerprint"
if grep -Fq "$stale_tool" "$tool_log"; then
    echo 'stale PATH tool was invoked for generation' >&2
    exit 1
fi

# Failed regeneration must not record a stamp: the previous stamp bytes
# survive a generation attempt whose tool exits nonzero.
good_stamp=$(cat "$stamp")
printf '%s\n' 'stale-again' >"$stamp"
: >"$fail_marker"
if PATH="$stale_path" CGFX_TOOLS= make --no-print-directory -C "$project" -j1 gen-if-needed >"$tmp/failed-gen.out" 2>&1; then
    echo 'failed generation unexpectedly succeeded' >&2
    exit 1
fi
rm -f "$fail_marker"
test "$(cat "$stamp")" = 'stale-again'
test "$(generation_count)" -eq 3
PATH="$stale_path" CGFX_TOOLS= make --no-print-directory -C "$project" -j1 gen-if-needed
test "$(cat "$stamp")" = "$good_stamp"

# --- Production Makefile wiring (dry run, no execution) ------------------
dry_gen=$(CDPATH= cd -- "$root" && make --no-print-directory -n gen)
printf '%s\n' "$dry_gen" | grep -Fq './tools/resolve-cgfx-tools.sh .'
printf '%s\n' "$dry_gen" | grep -Fq '"$tool" --project cgfx-project.json'
printf '%s\n' "$dry_gen" | grep -Fq '"$tool" --pack --layout' || \
    printf '%s\n' "$dry_gen" | grep -Fq -- '--pack --layout "$stage/fxlayout.toml"'
printf '%s\n' "$dry_gen" | grep -Fq 'ensure-generated.sh --record'
dry_ensure=$(CDPATH= cd -- "$root" && make --no-print-directory -n gen-if-needed)
printf '%s\n' "$dry_ensure" | grep -Fq 'ensure-generated.sh --ensure'

echo 'resolve-cgfx-tools: PASS'
