#!/bin/sh
# Fake recursive make used to prove device prerequisite ordering.
set -eu
printf '%s\n' "$*" >>"${RECORD_MAKE_LOG:?RECORD_MAKE_LOG is required}"
exit "${RECORD_MAKE_EXIT:-0}"
