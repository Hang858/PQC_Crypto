#!/bin/sh
# Run from the host with OpenOCD listening and its previous GDB client closed.
set -eu
cd "$(dirname "$0")/.."
rounds=${1:-1000}
case "$rounds" in
    ''|0*|*[!0-9]*) echo "Usage: $0 [positive round count]" >&2; exit 2 ;;
esac

if [ -n "${GDB:-}" ]; then
    debugger=$GDB
elif command -v riscv-none-elf-gdb >/dev/null 2>&1; then
    debugger=riscv-none-elf-gdb
else
    debugger=../../../toolchain-macos/xpack-riscv-none-elf-gcc-14.2.0-3/bin/riscv-none-elf-gdb
fi

for profile in legacy fixed; do
    build=build-compare-$profile-$rounds
    make PROFILE="$profile" HW_SHA3=1 HW_NTT=0 PERFTIMES="$rounds" BUILD_DIR="$build" all
    printf '\nRunning %s on TS300V (%s rounds, hardware SHAKE, software NTT)\n' "$profile" "$rounds"
    "$debugger" -nx -q -batch "$build/PQC_BIT.elf" -ex "set \$rounds = $rounds" -x /dev/stdin > "$build/board.log" 2>&1 <<'GDB' || {
set mem inaccessible-by-default off
set remotetimeout 250
set tcp connect-timeout 5
set arch riscv:rv32
target extended-remote 127.0.0.1:3333
monitor halt
load
thbreak bit_bench_done
continue
print bit_bench_results
if $pc < (unsigned long)bit_bench_done || $pc >= (unsigned long)bit_bench_done + 32 || bit_bench_results.status != 0 || bit_bench_results.iterations != $rounds
  quit 1
end
printf "cycles/op KeyGen=%.3f Sign=%.3f Verify=%.3f\n", (double)bit_bench_results.keygen_total / $rounds, (double)bit_bench_results.sign_total / $rounds, (double)bit_bench_results.verify_total / $rounds
detach
GDB
        cat "$build/board.log"
        exit 1
    }
    cat "$build/board.log"
done

awk '
    /^cycles\/op / {
        split($2, keygen, "=")
        split($3, sign, "=")
        split($4, verify, "=")
        if (FNR == NR) {
            old_keygen = keygen[2]
            old_sign = sign[2]
            old_verify = verify[2]
        } else {
            printf "\nFixed vs legacy change in cycles/op\n"
            printf "KeyGen %+.2f%% | Sign %+.2f%% | Verify %+.2f%%\n", \
                100 * (keygen[2] / old_keygen - 1), \
                100 * (sign[2] / old_sign - 1), \
                100 * (verify[2] / old_verify - 1)
        }
    }
' "build-compare-legacy-$rounds/board.log" "build-compare-fixed-$rounds/board.log"
