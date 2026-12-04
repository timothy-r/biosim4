#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 || ! -x $1 ]]; then
    printf 'Usage: bash tests/smoke.sh <path-to-biosim4-executable>\n' >&2
    exit 2
fi

simulator="$(cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")"
profile="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)/configs/testapp.ini"
run_root="$(mktemp -d)"
trap 'rm -rf -- "$run_root"' EXIT

for threads in 1 4; do
    run_dir="$run_root/threads-$threads"
    mkdir -p "$run_dir/logs" "$run_dir/images"

    # Reuse the repository's quick simulation parameters.
    awk '
        /^\[microtest\]$/ { in_profile = 1; next }
        in_profile && /^\[/ { exit }
        in_profile && /^param-/ && !/^param-numthreads[[:space:]]*=/ {
            sub(/^param-/, "")
            print
        }
    ' "$profile" > "$run_dir/smoke.ini"
    {
        printf '\nnumThreads = %s\n' "$threads"
        printf '%s\n' 'deterministic = true' 'RNGSeed = 12345' 'saveVideo = false' 'updateGraphLog = false'
    } >> "$run_dir/smoke.ini"

    if ! (
        cd -- "$run_dir" &&
            OMP_DYNAMIC=FALSE OMP_THREAD_LIMIT="$threads" timeout 60s "$simulator" smoke.ini
    ) > "$run_dir/simulation.log" 2>&1; then
        printf 'Simulator failed with %s thread(s).\n' "$threads" >&2
        cat "$run_dir/simulation.log" >&2
        exit 1
    fi

    if ! grep -Fxq 'Simulator exit.' "$run_dir/simulation.log" ||
       ! awk 'NF != 5 || $1 != NR - 1 { exit 1 } END { if (NR != 11) exit 1 }' "$run_dir/logs/epoch-log.txt"; then
        printf 'Expected a normal exit and 11 generations with %s thread(s).\n' "$threads" >&2
        cat "$run_dir/simulation.log" >&2
        exit 1
    fi

    printf 'Smoke test passed with %s thread(s): 11 generations.\n' "$threads"
done
