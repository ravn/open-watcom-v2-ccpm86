#!/bin/bash
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
OW="${OW:-$(cd "$HERE/../../.." && pwd)}"
WORKSPACE="$(cd "$OW/.." && pwd)"
OW_TOOLBIN="${OW_TOOLBIN:-$OW/rel/armo64}"
OWCC="${OWCC:-$OW_TOOLBIN/owcc}"
EMU2="${EMU2:-$WORKSPACE/emu2-cpm86/emu2}"

if [ ! -x "$OWCC" ]; then
    echo "Missing owcc: $OWCC" >&2
    exit 2
fi
if [ ! -x "$EMU2" ]; then
    echo "Missing emu2: $EMU2" >&2
    exit 2
fi

mkdir -p "$WORKSPACE/scratch/tmp"
WORK="$(mktemp -d "$WORKSPACE/scratch/tmp/cpm86-auxlib-tests.XXXXXX")"
export WATCOM="$OW/rel"
export INCLUDE="$OW/rel/h"
export PATH="$OW_TOOLBIN:$PATH"

status=0
for model in s m c l h; do
    for test_name in hfree freeseg textio o_trunc; do
        dir="$WORK/$model-$test_name"
        mkdir -p "$dir"
        source="$HERE/$test_name.c"

        if ! (cd "$dir" && "$OWCC" -bcpm86 -mcmodel="$model" -O2 \
            "$source" -o "$test_name.cmd" >cc.stdout 2>cc.stderr); then
            printf '%s %-7s COMPILE/LINK-FAIL\n' "$model" "$test_name"
            cat "$dir/cc.stdout" "$dir/cc.stderr"
            status=1
            continue
        fi

        run_status=0
        (cd "$dir" && "$EMU2" "$test_name.cmd" \
            >run.stdout 2>run.stderr) || run_status=$?
        actual="$(tr -d '\r\000' < "$dir/run.stdout")"
        case "$test_name" in
            hfree)   expected='rounds=20 zeroed=1' ;;
            freeseg) expected='rounds=12 allocated=1 shrink=0' ;;
            textio)  expected='text_write=1 binary_write=1 text_read=1 binary_read=1 stdio=1 boundary_write=1 boundary_read=1' ;;
            o_trunc) expected='missing=1 existing=1 created=1' ;;
        esac

        if [ "$run_status" -eq 0 ] && [ "$actual" = "$expected" ]; then
            printf '%s %-7s PASS\n' "$model" "$test_name"
        else
            printf '%s %-7s FAIL rc=%d expected=[%s] got=[%s]\n' \
                "$model" "$test_name" "$run_status" "$expected" "$actual"
            if [ "$run_status" -ne 0 ]; then
                cat "$dir/run.stderr"
            fi
            status=1
        fi
    done
done

printf 'Artifacts: %s\n' "$WORK"
exit "$status"
