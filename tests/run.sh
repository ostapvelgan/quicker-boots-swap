#!/bin/sh
# Host test of the input state machine (hsml/qbs_input.c): builds tests/test_input.c with gcc and runs it. Exit 0 = every check passed.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
exe=$(mktemp "${TMPDIR:-/tmp}/qbs-test-input.XXXXXX")
trap 'rm -f "$exe"' EXIT
gcc -O1 -std=gnu11 -Wall -Wno-unused-function -I "$here/../hsml" "$here/test_input.c" -o "$exe"
"$exe"
