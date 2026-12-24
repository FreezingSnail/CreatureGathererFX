#!/bin/sh
# Permanent mock-backed coverage for non-mutating readiness diagnostics.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
doctor="$root/tools/doctor.sh"
valid="$root/tools/tests/fixtures/fxdata-manifest/valid/fxdata"
stale="$root/tools/tests/fixtures/fxdata-manifest/changed-input/fxdata"
mock_bin="$root/tools/tests/fixtures/doctor/bin"
core_data="$root/tools/tests/fixtures/doctor/core-data"

run_doctor() {
    PATH="$mock_bin:$PATH" \
    CGFX_TOOLS="$mock_bin/cgfx-tools" \
    DOCTOR_FXDATA="$1/fxdata.txt" \
    DOCTOR_MANIFEST="$1/generated/manifest.json" \
    CXX="${CXX:-g++}" \
    ARDUINO_CLI="$mock_bin/arduino-cli" \
    ARDENS="${ARDENS:-}" \
    "$doctor" 2>&1
}

output=$(ARDENS= run_doctor "$valid")
printf '%s\n' "$output" | grep -Fq "host: $(uname -s) $(uname -m)"
printf '%s\n' "$output" | grep -Fq 'PASS cgfx-tools: path='
printf '%s\n' "$output" | grep -Fq 'version=0.3.0+gdeadbeef'
printf '%s\n' "$output" | grep -Fq 'PASS cgfx-tools project capabilities'
printf '%s\n' "$output" | grep -Fq 'PASS manifest: fresh (generator=cgfx-tools:0.3.0+gdeadbeef)'
printf '%s\n' "$output" | grep -Fq 'SKIP Ardens: not requested'
printf '%s\n' "$output" | grep -Fq 'doctor: READY'

# A working cgfx-tools whose version differs from the build that recorded
# the fixture manifest must still pass: any working tool on PATH is accepted
# (presence, version, and capabilities), with no generator-identity pin.
output=$(DOCTOR_MOCK_CGFX_VERSION='cgfx-tools 0.3.0+g00000000' run_doctor "$valid")
printf '%s\n' "$output" | grep -Fq 'PASS cgfx-tools: path='
printf '%s\n' "$output" | grep -Fq 'version=0.3.0+g00000000'
printf '%s\n' "$output" | grep -Fq 'PASS cgfx-tools project capabilities'
printf '%s\n' "$output" | grep -Fq 'doctor: READY'

# A stale legacy tool first on PATH must not be reported ready: doctor
# resolves the compatible sibling build beside the (fabricated) root.
doctor_tmp=$(mktemp -d "${TMPDIR:-/tmp}/cgfx-doctor-sibling.XXXXXX")
trap 'rm -rf "$doctor_tmp"' EXIT HUP INT TERM
doctor_tmp=$(CDPATH= cd -- "$doctor_tmp" && pwd -P)
mkdir -p "$doctor_tmp/project/tools" \
    "$doctor_tmp/CreatureGathererTools/target/debug" "$doctor_tmp/stale-bin"
cp -f "$root/tools/resolve-cgfx-tools.sh" "$doctor_tmp/project/tools/resolve-cgfx-tools.sh"
chmod +x "$doctor_tmp/project/tools/resolve-cgfx-tools.sh"
cp -f "$mock_bin/cgfx-tools" "$doctor_tmp/CreatureGathererTools/target/debug/cgfx-tools"
cat >"$doctor_tmp/stale-bin/cgfx-tools" <<'MOCK'
#!/bin/sh
case "${1:-}" in
    --version) printf '%s\n' 'cgfx-tools 0.3.0+gstale0000' ;;
    --help)
        for option in --project --arena-csv --arena-output --type-table-csv \
            --type-table-output --consumables-csv --consumables-output \
            --sprite-config --emit-fixtures --pack --layout \
            --assert-layout-equivalent --opponents-csv --opponents-output; do
            printf '  %s\n' "$option"
        done
        ;;
esac
exit 0
MOCK
chmod +x "$doctor_tmp/CreatureGathererTools/target/debug/cgfx-tools" \
    "$doctor_tmp/stale-bin/cgfx-tools"
output=$(PATH="$doctor_tmp/stale-bin:$mock_bin:$PATH" \
    CGFX_TOOLS= \
    DOCTOR_ROOT="$doctor_tmp/project" \
    DOCTOR_ASSERT="$root/tools/assert-fxdata-manifest.sh" \
    DOCTOR_FXDATA="$valid/fxdata.txt" \
    DOCTOR_MANIFEST="$valid/generated/manifest.json" \
    CXX="${CXX:-g++}" \
    ARDUINO_CLI="$mock_bin/arduino-cli" \
    ARDENS= \
    "$doctor" 2>&1)
printf '%s\n' "$output" | grep -Fq "PASS cgfx-tools: path=$doctor_tmp/CreatureGathererTools/target/debug/cgfx-tools"
printf '%s\n' "$output" | grep -Fq 'version=0.3.0+gdeadbeef'
printf '%s\n' "$output" | grep -Fq 'doctor: READY'
if printf '%s\n' "$output" | grep -Fq "path=$doctor_tmp/stale-bin/cgfx-tools"; then
    printf 'stale PATH cgfx-tools reported as the resolved tool\n' >&2
    exit 1
fi

# Same advertised version as the compatible fixture, but each missing
# required generation mode must independently reject the binary. The
# harness pins the mock via explicit CGFX_TOOLS, so rejection is
# fail-closed with no sibling fallback.
for capability in --consumables-csv --sprite-config --emit-fixtures --pack; do
    if output=$(DOCTOR_MOCK_CGFX_MISSING="$capability" run_doctor "$valid"); then
        printf 'missing cgfx-tools capability %s unexpectedly passed\n' "$capability" >&2
        exit 1
    fi
    printf '%s\n' "$output" | grep -Fq 'FAIL cgfx-tools: resolve-cgfx-tools: explicit CGFX_TOOLS='
    printf '%s\n' "$output" | grep -Fq 'remedy: build/install a compatible map-native cgfx-tools from current CreatureGathererTools source'
done

for failure in bad-version bad-help; do
    if output=$(DOCTOR_MOCK_CGFX="$failure" run_doctor "$valid"); then
        printf 'cgfx-tools %s unexpectedly passed\n' "$failure" >&2
        exit 1
    fi
    printf '%s\n' "$output" | grep -Fq 'FAIL cgfx-tools'
done

if output=$(CXX=missing-cxx run_doctor "$valid"); then
    printf '%s\n' 'missing compiler unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL g++: missing-cxx not found'
printf '%s\n' "$output" | grep -Fq 'remedy: install a C++17 compiler and put g++ on PATH'

if output=$(DOCTOR_MOCK_ARDUINO=missing run_doctor "$valid"); then
    printf '%s\n' 'missing Arduino dependencies unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL Arduboy cores and libraries'
printf '%s\n' "$output" | grep -Fq 'remedy: run SETUP_APPLY=1 tools/setup.sh, or install the listed cores/libraries manually'

# Bundled success: no standalone libraries, but the FQBN's selected installed
# core supplies Arduboy2/ArdBitmap under its bundled libraries directory.
if ! output=$(DOCTOR_MOCK_ARDUINO_LIBS=missing DOCTOR_MOCK_ARDUINO_DATA="$core_data/bundled" run_doctor "$valid"); then
    printf '%s\n' 'selected-core bundled libraries unexpectedly failed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'PASS Arduboy cores and libraries'
printf '%s\n' "$output" | grep -Fq 'doctor: READY'

# Unrelated core only: a different installed core bundles the libraries, so the
# selected core still lacks them and the required-library remedy must remain.
if output=$(DOCTOR_MOCK_ARDUINO_LIBS=missing DOCTOR_MOCK_ARDUINO_DATA="$core_data/unrelated" run_doctor "$valid"); then
    printf '%s\n' 'unrelated-core bundled libraries unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL Arduboy cores and libraries (missing libraries: Arduboy2 ArdBitmap)'
printf '%s\n' "$output" | grep -Fq 'remedy: run SETUP_APPLY=1 tools/setup.sh, or install the listed cores/libraries manually'

# Genuine missing dependency: neither standalone nor bundled in the selected core.
if output=$(DOCTOR_MOCK_ARDUINO_LIBS=missing DOCTOR_MOCK_ARDUINO_DATA="$core_data/absent" run_doctor "$valid"); then
    printf '%s\n' 'genuinely missing libraries unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL Arduboy cores and libraries (missing libraries: Arduboy2 ArdBitmap)'
printf '%s\n' "$output" | grep -Fq 'remedy: run SETUP_APPLY=1 tools/setup.sh, or install the listed cores/libraries manually'

if output=$(run_doctor "$stale"); then
    printf '%s\n' 'stale manifest unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL manifest: stale or invalid generated artifacts'
printf '%s\n' "$output" | grep -Fq 'remedy: run make gen'

if output=$(ARDENS="$root/tools/tests/fixtures/doctor/missing-Ardens" run_doctor "$valid"); then
    printf '%s\n' 'requested missing Ardens unexpectedly passed' >&2
    exit 1
fi
printf '%s\n' "$output" | grep -Fq 'FAIL Ardens requested but executable not found:'
printf '%s\n' "$output" | grep -Fq 'remedy: build Ardens and set ARDENS=/absolute/path/to/Ardens'

printf '%s\n' 'doctor: PASS'
