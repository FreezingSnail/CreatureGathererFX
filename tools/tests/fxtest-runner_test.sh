#!/bin/sh
# Fast fail-closed coverage for the device runner and its command ordering.
# No Arduino compile and no real Ardens launch: fixtures supply the runner and
# the recursive-make calls. Run through `make test-contracts` or push CI.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
cd "$ROOT"

fake="$ROOT/build/fxtest-runner-test/fake-ardens.sh"
record="$ROOT/tools/tests/fixtures/record-make.sh"
build=build/fxtest-runner-test
data="$build/fxdata.bin"
suite=tst/fxdatatest/test_dialog.ino
suite_name=test_dialog

rm -rf "$build"
mkdir -p "$build/fxtest/$suite_name" "$build/fxtest/test_readcounter_audio"
: >"$data"
cat >"$fake" <<'FAKE_ARDENS'
#!/bin/sh
# Fake Ardens serial runner for the device-runner contract. Emits a capture
# matching the FxTest summary format for the selected suite name.
set -eu

: <<'CAPTURESERIAL_TOKEN'
captureserial
CAPTURESERIAL_TOKEN

suite=${FAKE_SUITE_NAME:-test_dialog}
mode=${FAKE_ARDENS_MODE:-pass}
case "$mode" in
    pass)
        printf '%s PASSED=1 FAILED=0\nP\n' "$suite"
        ;;
    fail)
        printf '%s PASSED=1 FAILED=1\nF\n' "$suite"
        ;;
    nonzero)
        printf '%s PASSED=1 FAILED=0\nP\n' "$suite"
        exit "${FAKE_ARDENS_EXIT:-7}"
        ;;
    empty)
        :
        ;;
    truncated)
        printf '%s PASSED=1 FAILED=' "$suite"
        ;;
    wrongname)
        printf 'test_other PASSED=1 FAILED=0\nP\n'
        ;;
    zerocount)
        printf '%s PASSED=0 FAILED=0\nP\n' "$suite"
        ;;
    countfail)
        printf '%s PASSED=1 FAILED=1\nP\n' "$suite"
        ;;
    missingcounts)
        printf 'P\n'
        ;;
    duplicate)
        printf '%s PASSED=1 FAILED=0\n%s PASSED=1 FAILED=0\nP\n' "$suite" "$suite"
        ;;
    contradictory)
        printf '%s PASSED=1 FAILED=0\n%s PASSED=0 FAILED=0\nP\n' "$suite" "$suite"
        ;;
    othersummary)
        printf '%s PASSED=1 FAILED=0\ntest_other PASSED=1 FAILED=0\nP\n' "$suite"
        ;;
    malformedduplicate)
        printf '%s PASSED=1 FAILED=0\n%s PASSED=1 FAILED=\nP\n' "$suite" "$suite"
        ;;
    *)
        echo "fake-ardens: unknown FAKE_ARDENS_MODE=$mode" >&2
        exit 2
        ;;
esac
exit "${FAKE_ARDENS_EXIT:-0}"
FAKE_ARDENS
chmod +x "$fake"

expect_failure() {
    label=$1
    pattern=$2
    shift 2
    log="$build/$label.log"
    if "$@" >"$log" 2>&1; then
        echo "runner contract unexpectedly passed: $label" >&2
        exit 1
    fi
    grep -Fq "$pattern" "$log" || {
        echo "runner contract missing expected text for $label: $pattern" >&2
        tail -n 20 "$log" >&2
        exit 1
    }
}

run_suite() {
    mode=$1
    FAKE_ARDENS_MODE="$mode" make --no-print-directory fxtest-run \
        ARDENS="$fake" FXDATA_BIN="$data" BUILD_DIR="$build" \
        FXTEST_INOS="$suite"
}

# Required runner outcomes: a real matched P summary passes; F, a nonzero exit,
# absent serial, a truncated capture, a missing/zero/failing count summary, and
# a mismatched suite name all fail the target.
run_suite pass >"$build/pass.log" 2>&1
grep -Fq "$suite_name: PASS" "$build/pass.log"

# A previous cart remains staged after the passing run. A failed copy must
# stop this suite before the emulator can read that cart.
expect_failure missing-cart 'FAIL (cannot stage FX data image)' \
    make --no-print-directory fxtest-run ARDENS="$fake" FXDATA_BIN="$build/missing.bin" \
    BUILD_DIR="$build" FXTEST_INOS="$suite"
if grep -Fq 'test_dialog PASSED=' "$build/missing-cart.log"; then
    echo 'runner launched after an FX cart copy failed' >&2
    exit 1
fi

expect_failure fail "$suite_name: FAIL" run_suite fail
grep -Fq "$suite_name: FAIL" "$build/fail.log"
expect_failure nonzero 'FAIL (Ardens exited 7)' run_suite nonzero
expect_failure no-serial 'FAIL (no serial' run_suite empty
expect_failure truncated 'FAIL (missing P/F marker' run_suite truncated
expect_failure wrong-name 'FAIL (missing matched suite result' run_suite wrongname
expect_failure zero-count 'FAIL (zero executed checks)' run_suite zerocount
expect_failure count-fail 'FAIL (1 failed checks)' run_suite countfail
expect_failure missing-counts 'FAIL (missing matched suite result' run_suite missingcounts
expect_failure duplicate-summary 'FAIL (missing matched suite result' run_suite duplicate
expect_failure contradictory-summary 'FAIL (missing matched suite result' run_suite contradictory
expect_failure other-summary 'FAIL (missing matched suite result' run_suite othersummary
expect_failure malformed-duplicate 'FAIL (missing matched suite result' run_suite malformedduplicate

# Required entry points reject missing/unusable runners and empty or invalid
# selections instead of succeeding with nothing exercised.
expect_failure missing-ardens 'ARDENS is unset' \
    make --no-print-directory fxtest-run ARDENS= FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS="$suite"
expect_failure bad-ardens 'Ardens executable not found' \
    make --no-print-directory fxtest-run ARDENS="$build/no-ardens" \
    FXDATA_BIN="$data" BUILD_DIR="$build" FXTEST_INOS="$suite"
expect_failure empty-selection 'FXTEST_INOS is empty' \
    make --no-print-directory fxtest-run ARDENS="$fake" FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS=
expect_failure invalid-selection 'suite not found' \
    make --no-print-directory fxtest-run ARDENS="$fake" FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS=tst/fxdatatest/missing.ino
cp "$suite" "$build/$suite_name.ino"
expect_failure unrelated-sketch 'suite is outside tst/fxdatatest/*.ino' \
    make --no-print-directory fxtest-run ARDENS="$fake" FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS="$build/$suite_name.ino"
make --no-print-directory fxtest-selection FXTEST_INOS="$ROOT/$suite"
expect_failure empty-build-selection 'FXTEST_INOS is empty' \
    make --no-print-directory fxtest-build ARDUINO_CLI=fixture-arduino \
    BUILD_DIR="$build" FXTEST_INOS=
expect_failure audio-silent 'test_readcounter_audio requires AUDIO=1' \
    make --no-print-directory fxtest-run ARDENS="$fake" FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS=tst/fxdatatest/test_readcounter_audio.ino
FAKE_ARDENS_MODE=pass FAKE_SUITE_NAME=test_readcounter_audio \
    make --no-print-directory fxtest-run AUDIO=1 ARDENS="$fake" FXDATA_BIN="$data" \
    BUILD_DIR="$build" FXTEST_INOS=tst/fxdatatest/test_readcounter_audio.ino \
    >"$build/audio-pass.log" 2>&1
grep -Fq 'test_readcounter_audio: PASS' "$build/audio-pass.log"

# Only the optional `make check` path may skip; a direct required invocation
# with no runner must fail.
make --no-print-directory fxtest-headless FXTEST_OPTIONAL=1 ARDENS= \
    >"$build/optional-skip.log" 2>&1
grep -Fq 'SKIPPED' "$build/optional-skip.log"
expect_failure headless-required 'ARDENS is unset' \
    make --no-print-directory fxtest-headless ARDENS=

# Inherited parallelism must not reorder preflight -> build -> run, and each
# recursive make stays single-job.
record_log="$build/order.log"
: >"$record_log"
RECORD_MAKE_LOG="$record_log" make -j8 --no-print-directory fxtest-headless \
    ARDENS="$fake" FXDATA_BIN="$data" BUILD_DIR="$build" MAKE="$record" \
    >"$build/headless-order.log" 2>&1
printf '%s\n' \
    '--no-print-directory -j1 fxtest-headless-preflight' \
    '--no-print-directory -j1 fxtest-build' \
    '--no-print-directory -j1 fxtest-run' >"$build/expected-order.log"
if ! diff -u "$build/expected-order.log" "$record_log"; then
    echo 'device prerequisite ordering changed' >&2
    exit 1
fi

echo 'fxtest runner contract: PASS'
