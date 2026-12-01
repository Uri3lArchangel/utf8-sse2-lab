#!/bin/sh
set -eu

bin=$1
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
check() {
    expected=$1
    shift
    status=0
    "$bin" "$@" >"$dir/result" || status=$?
    [ "$status" -eq "$expected" ] || {
        echo "expected CLI status $expected, got $status" >&2
        exit 1
    }
}

# The split follows 1, 2 and 3 bytes of a four-byte scalar.
for lead_bytes in 1 2 3; do
    prefix=$((16384 - lead_bytes))
    head -c "$prefix" /dev/zero | tr '\000' 'a' >"$dir/prefix"
    cat "$dir/prefix" >"$dir/input"
    printf '\360\237\230\200Z' >>"$dir/input"
    check 0 "$dir/input"
    check 0 - <"$dir/input"
    cat "$dir/prefix" >"$dir/input"
    printf '\360\237\230' >>"$dir/input"
    check 1 "$dir/input"
    cat "$dir/prefix" >"$dir/input"
    printf '\360\237\230Z' >>"$dir/input"
    check 1 "$dir/input"
done

# Exactly one buffer with an incomplete scalar requires an EOF flush.
head -c 16383 /dev/zero >"$dir/input"
printf '\302' >>"$dir/input"
check 1 "$dir/input"
check 0 - </dev/null
check 2 "$dir/missing" 2>"$dir/error"
check 2 "$dir" 2>"$dir/error"
status=0
"$bin" - </dev/null >/dev/full 2>"$dir/error" || status=$?
[ "$status" -eq 2 ]
echo 'streaming CLI checks passed'
