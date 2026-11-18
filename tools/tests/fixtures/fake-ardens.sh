#!/bin/sh
# Fake Ardens serial runner for fast Make contract tests. It accepts the same
# key=value arguments as the real runner and emits one scripted capture.
# FAKE_ARDENS_MODE selects the outcome; FAKE_ARDENS_EXIT overrides the exit code.
set -eu

# The preflight uses `strings "$ARDENS" | grep -Fxq captureserial`; keep this
# token on its own line so fixture runs exercise the real preflight.
: <<'CAPTURESERIAL_TOKEN'
captureserial
CAPTURESERIAL_TOKEN

mode=${FAKE_ARDENS_MODE:-pass}
case "$mode" in
    pass)
        printf 'fixture PASSED=1 FAILED=0\nP\n'
        ;;
    fail)
        printf 'fixture PASSED=1 FAILED=1\nF\n'
        ;;
    nonzero)
        printf 'fixture PASSED=1 FAILED=0\nP\n'
        exit "${FAKE_ARDENS_EXIT:-7}"
        ;;
    empty)
        :
        ;;
    truncated)
        printf 'fixture PASSED=1 FAILED='
        ;;
    *)
        echo "fake-ardens: unknown FAKE_ARDENS_MODE=$mode" >&2
        exit 2
        ;;
esac
exit "${FAKE_ARDENS_EXIT:-0}"
