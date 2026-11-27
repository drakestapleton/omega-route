#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# scripts/run_spark_bench.sh: Build, verify (including negative controls), and run
# 5 paired interleaved trials on DGX Spark Cortex-X925 CPU 19 (taskset -c 19).
set -euo pipefail

OMC="${OMC:-$HOME/canon/omega-mv/seed/out/omc}"
PINNED_OMC_SHA="28fca13d44054e26f78c33d1753fd5c005d08e9144d95985c90bd75b60885072"
PINNED_SHA256_OM="d1493267d0c2e5f574c0a5634e81e122b17322ac05f67b3b3a8034bc39097c5e"
CPU="${CPU:-19}"
TRIALS="${TRIALS:-5}"

ACTUAL_OMC_SHA=$(sha256sum "$OMC" | awk '{print $1}')
if [ "$ACTUAL_OMC_SHA" != "$PINNED_OMC_SHA" ]; then
    echo "ERROR: omc sha256 mismatch: got $ACTUAL_OMC_SHA expected $PINNED_OMC_SHA" >&2
    exit 2
fi

ACTUAL_SHA_OM=$(sha256sum om/sha256.om | awk '{print $1}')
if [ "$ACTUAL_SHA_OM" != "$PINNED_SHA256_OM" ]; then
    echo "ERROR: om/sha256.om sha256 mismatch: got $ACTUAL_SHA_OM expected $PINNED_SHA256_OM" >&2
    exit 2
fi

mkdir -p out

# 1. Build pure seeded OM-2 gate & bench binaries (atomic ELF replacement)
{ printf "om2\n"; cat om/sha256.om om/route_core.om om/route_gate.om; } > out/build_gate.om
"$OMC" < out/build_gate.om > out/omega-route-gate.tmp
chmod +x out/omega-route-gate.tmp && mv -f out/omega-route-gate.tmp out/omega-route-gate

{ printf "om2\n"; cat om/sha256.om om/route_core.om om/route_bench.om; } > out/build_bench.om
"$OMC" < out/build_bench.om > out/omega-route-bench.tmp
chmod +x out/omega-route-bench.tmp && mv -f out/omega-route-bench.tmp out/omega-route-bench

# 2. Build C reference (dynamic -O3 -mcpu=native and optional static size comparison)
gcc -O3 -mcpu=native -Wall -Wextra ref/route_ref.c -o out/route_ref_c.tmp
mv -f out/route_ref_c.tmp out/route_ref_c

cp out/route_ref_c out/route_ref_c_stripped
strip out/route_ref_c_stripped

if gcc -O3 -mcpu=native -static ref/route_ref.c -o out/route_ref_c_static.tmp 2>/dev/null; then
    mv -f out/route_ref_c_static.tmp out/route_ref_c_static
    cp out/route_ref_c_static out/route_ref_c_static_stripped
    strip out/route_ref_c_static_stripped
fi

# 3. Run OM-2 positive + negative/refusal verification gate on CPU 19
echo "=== RUNNING OM-2 GATE ON CPU $CPU ==="
taskset -c "$CPU" ./out/omega-route-gate | tee out/gate_run.txt

# 4. Negative control on gate: mutate 1 byte in NIST SHA-256 KAT expected hex and confirm GATE FAIL
sed 's/ba7816bf/ba7816be/' out/build_gate.om > out/build_gate_mutant.om
"$OMC" < out/build_gate_mutant.om > out/omega-route-gate-mutant.tmp
chmod +x out/omega-route-gate-mutant.tmp && mv -f out/omega-route-gate-mutant.tmp out/omega-route-gate-mutant
set +e
taskset -c "$CPU" ./out/omega-route-gate-mutant > out/gate_mutant.txt 2>&1
MUT_RC=$?
set -e
if [ "$MUT_RC" -eq 0 ]; then
    echo "ERROR: mutant negative control unexpectedly exited 0!" >&2
    exit 3
fi
echo "MUTANT_CONTROL_PASS exit=$MUT_RC output=$(cat out/gate_mutant.txt)" | tee out/gate_mutant_verdict.txt

# 5. Record binary sizes and hashes
{
    echo "OMC_SHA256=$ACTUAL_OMC_SHA"
    echo "SHA256_OM_SHA256=$ACTUAL_SHA_OM"
    echo "OM2_BENCH_BYTES=$(stat -c%s out/omega-route-bench)"
    echo "OM2_BENCH_SHA256=$(sha256sum out/omega-route-bench | awk '{print $1}')"
    echo "OM2_GATE_BYTES=$(stat -c%s out/omega-route-gate)"
    echo "OM2_GATE_SHA256=$(sha256sum out/omega-route-gate | awk '{print $1}')"
    echo "C_DYN_BYTES=$(stat -c%s out/route_ref_c)"
    echo "C_DYN_STRIPPED_BYTES=$(stat -c%s out/route_ref_c_stripped)"
    echo "C_DYN_SHA256=$(sha256sum out/route_ref_c | awk '{print $1}')"
    if [ -f out/route_ref_c_static ]; then
        echo "C_STATIC_BYTES=$(stat -c%s out/route_ref_c_static)"
        echo "C_STATIC_STRIPPED_BYTES=$(stat -c%s out/route_ref_c_static_stripped)"
    fi
    echo "PY_SCRIPT_BYTES=$(stat -c%s ref/route_ref.py)"
    echo "GCC_VERSION=$(gcc --version | head -n 1)"
    echo "PYTHON_VERSION=$(python3 --version)"
    echo "UNAME=$(uname -a)"
    echo "CPU_PIN=$CPU"
    echo "TRIALS=$TRIALS"
} | tee out/meta.txt

# 6. Warmup (untimed) on CPU 19
taskset -c "$CPU" ./out/omega-route-bench > /dev/null
taskset -c "$CPU" ./out/route_ref_c > /dev/null

# 7. Paired interleaved trials (OM-2, C, Python 3) strictly pinned to CPU 19
for t in $(seq 1 "$TRIALS"); do
    echo "=== TRIAL $t/$TRIALS (CPU $CPU) ==="
    taskset -c "$CPU" ./out/omega-route-bench > "out/trial_${t}_om2.txt"
    taskset -c "$CPU" ./out/route_ref_c > "out/trial_${t}_c.txt"
    taskset -c "$CPU" python3 ref/route_ref.py > "out/trial_${t}_py.txt"
done

echo "=== ALL $TRIALS PAIRED TRIALS COMPLETE ==="
