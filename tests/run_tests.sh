#!/usr/bin/env bash
# Runs every .mera file in tests/cases against the built interpreter and
# diffs stdout+stderr against the matching file in tests/expected.
#
# Usage: tests/run_tests.sh [path/to/interpreter]
# Defaults to ./mera.exe on Windows and ./mera everywhere else.
set -uo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) DEFAULT_MERA="$DIR/../mera.exe" ;;
    *) DEFAULT_MERA="$DIR/../mera" ;;
esac
MERA="${1:-$DEFAULT_MERA}"

if [ ! -f "$MERA" ]; then
    echo "error: interpreter not found at $MERA (build it first, or pass its path)" >&2
    exit 1
fi

pass=0
fail=0

for src in "$DIR"/cases/*.mera; do
    name="$(basename "$src" .mera)"
    expected_file="$DIR/expected/$name.txt"

    if [ ! -f "$expected_file" ]; then
        echo "SKIP: $name (no expected output file)"
        continue
    fi

    # Normalize CRLF to LF: mera.exe writes stdout in Windows text mode,
    # which translates \n to \r\n regardless of platform intent.
    actual="$("$MERA" "$src" 2>&1 | tr -d '\r')"
    expected="$(cat "$expected_file" | tr -d '\r')"

    if [ "$actual" == "$expected" ]; then
        echo "PASS: $name"
        pass=$((pass + 1))
    else
        echo "FAIL: $name"
        diff <(echo "$expected") <(echo "$actual") | sed 's/^/    /'
        fail=$((fail + 1))
    fi
done

echo ""
echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
