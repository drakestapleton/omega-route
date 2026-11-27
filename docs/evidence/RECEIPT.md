# Hardware Verification & Benchmark Receipt — `omega-route` (Market #10)

- **Classification:** `MEASURED_DGX_SPARK_GRACE_A64` (Claim-ladder status: **`VERIFIED`**)
- **Date:** `2026-11-26` (UTC `2026-11-27T00:34Z`)
- **Host:** DGX Spark Grace AArch64 (`Linux spark-b87b 7.0.0-1019-nvidia #19~24.04.2-Ubuntu SMP PREEMPT_DYNAMIC aarch64`)
- **Dedicated CPU Pin:** `taskset -c 19` (Cortex-X925 @ 3.9 GHz; isolated single core; GPU untouched)
- **Compilers & Toolchains:**
  - Seeded Omega compiler: `omega-mv` commit `f80e211e25f3b496b431ec079934acf7d8b7105a`, `seed/out/omc` SHA-256 `28fca13d44054e26f78c33d1753fd5c005d08e9144d95985c90bd75b60885072`
  - Pinned SHA-256 module: `seed/ng/sha256.om` (copied verbatim to `om/sha256.om`) SHA-256 `d1493267d0c2e5f574c0a5634e81e122b17322ac05f67b3b3a8034bc39097c5e`
  - C reference compiler: `gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0` (`-O3 -mcpu=native -Wall -Wextra`)
  - Python baseline: `Python 3.12.3` (`heapq` + `dict` + `hashlib.sha256`)

---

## 1. Compiled Artifact Digests & Binary Sizes

| Artifact | Size (Bytes) | Size (KB) | SHA-256 | Notes |
|---|---:|---:|---|---|
| `omega-route-bench` (Pure OM-2 static ELF) | `30,828` | `30.11 KB` | `a328568d20420bda5e72a25f3ea7d474e72450944778f4617e91fb2123e65ab2` | Zero libc, zero dynamic linker, static AArch64 ELF |
| `omega-route-gate` (Pure OM-2 static ELF) | `32,140` | `31.39 KB` | `f4761fb216ab05d38941daf8dbecf40f1bd1a5093c385b8980a235771633b303` | 8-gate positive + negative/refusal verification binary |
| `route_ref_c` (C `-O3 -mcpu=native`, dynamic ELF) | `72,312` | `70.62 KB` | `600e25c7adc96f0b87b96a6ada7058541ebb75ddb768f0757c8571c267f6645c` | Links `libc.so.6` (`67,496 B` / `65.91 KB` stripped) |
| `route_ref_c_static` (C `-O3 -mcpu=native -static`) | `707,208` | `690.63 KB` | — (size reference) | `603,200 B` (`589.06 KB`) stripped — `22.9×` / `19.6×` larger than OM-2 |
| `ref/route_ref.py` (Python script only) | `12,914` | `12.61 KB` | see `SHA256SUMS.txt` | Requires full CPython 3.12 + OpenSSL runtime |

---

## 2. Gate Verification & Mutant Negative Control

Command: `OMC=~/canon/omega-mv/seed/out/omc CPU=19 TRIALS=5 bash scripts/run_spark_bench.sh`

### Positive & Negative/Refusal Gate Output (`gate_run.txt`)

```text
PASS G1_SHA256_KAT_AND_OM2_PARITY
PASS G2_TROPICAL_MINPLUS_VS_DIJKSTRA_512_AND_32
PASS G3_INCREMENTAL_DELAY_REROUTE_1_2_5_PCT_AND_CHAINED
PASS G4_INVENTORY_CONSERVATION_INVARIANT
PASS G5_REFUSED_NEGATIVE_STOCK_AND_ZERO_QTY
PASS G6_REFUSED_DOUBLE_SPEND_CONTAINER_ID
PASS G7_DETECTED_1BYTE_COUNTERFEIT_BOL_TAMPER
PASS G8_BFT_CUSTOMS_4_4_CLEAR_3_4_QUARANTINE_2_4_HOLD
GATE PASS gates=8 pass=8 fail=0
```

### Independent Mutant Control (`gate_mutant_verdict.txt`)

Flipping 1 hex character in `G1`'s expected NIST SHA-256 digest (`ba7816bf` -> `ba7816be`) and rebuilding/executing on CPU `19`:

```text
MUTANT_CONTROL_PASS exit=11 output=GATE FAIL code=11
```

---

## 3. 3-Way Bit-Exact Parity Proof (All 15 Paired Runs)

Verified programmatically by `scripts/parse_results.py` across all `5 × 3 = 15` executions (`omega_om2`, `c_gcc_o3`, `python3_heapq`):

| Checksum / Provenance Key | Pure-OM-2 (5/5) | C `gcc -O3` (5/5) | Python 3 (5/5) | Verdict |
|---|---|---|---|---|
| `FULL_ROUTES_DIST_CHK` | `214541905455` | `214541905455` | `214541905455` | **BIT-EXACT** |
| `TROPICAL_32X32_CHK` | `33604415` | `33604415` | `33604415` | **BIT-EXACT** |
| `INC_REROUTES_DIST_CHK` | `224194853571` | `224194853571` | `224194853571` | **BIT-EXACT** |
| `FULL_REROUTES_DIST_CHK` | `224194853571` | `224194853571` | `224194853571` | **BIT-EXACT** |
| `INC_AFFECTED_HUBS_TOTAL` | `517193` | `517193` | `517193` | **BIT-EXACT** |
| `INVENTORY_CHK` | `131210626773` | `131210626773` | `131210626773` | **BIT-EXACT** |
| `CONSERVATION_OK` | `1` | `1` | `1` | **BIT-EXACT** |
| `CUSTOMS_CLEAR_4_4` | `90137` | `90137` | `90137` | **BIT-EXACT** |
| `CUSTOMS_CLEAR_3_4` | `7921` | `7921` | `7921` | **BIT-EXACT** |
| `CUSTOMS_HOLD_2_4` | `1942` | `1942` | `1942` | **BIT-EXACT** |
| `QUARANTINE_COUNTS` | `2009 1988 1943 1981` | `2009 1988 1943 1981` | `2009 1988 1943 1981` | **BIT-EXACT** |
| `BOL_SHA256_ROOT` | `8a60fdb086b898213bbd763e17652005afa424b55b78c0c2cb8e69bc683217ae` | `8a60fdb086b898213bbd763e17652005afa424b55b78c0c2cb8e69bc683217ae` | `8a60fdb086b898213bbd763e17652005afa424b55b78c0c2cb8e69bc683217ae` | **BIT-EXACT** |

---

## 4. Raw Paired Interleaved Timings (`taskset -c 19`, 5 Trials)

### Pure-OM-2 `omega-route` (`om2`, runtime bounds checks ACTIVE)

| Workload | Median | Min | Max | Throughput / Unit Latency |
|---|---:|---:|---:|---|
| 10,000 Full Multi-Hub Routes (`512` hubs, `4,096` lanes) | `271,463,553 ns` (`271.46 ms`) | `271,142,083 ns` | `272,201,250 ns` | `36,837.36 routes/s` (`27.146 µs/route`) |
| Tropical `(min,+)` 32×32 APSP (avg of 100 reps) | `197,584 ns` (`197.58 µs`) | `196,575 ns` | `198,253 ns` | `197.584 µs/APSP` |
| 10,000 Incremental Delay Re-Routes (`1–5%` lanes) | `60,778,424 ns` (`60.78 ms`) | `60,530,910 ns` | `60,917,126 ns` | `164,532.07 reroutes/s` (`6.078 µs/reroute`) |
| 10,000 Full-Rebuild Re-Routes (same delayed graphs) | `254,700,695 ns` (`254.70 ms`) | `254,026,262 ns` | `254,945,684 ns` | `39,261.77 reroutes/s` (`25.470 µs/reroute`; **`4.191×`** inc speedup) |
| 100,000 Shipments + BFT Customs + SHA-256 BoL Chain | `76,574,213 ns` (`76.57 ms`) | `75,188,076 ns` | `76,835,124 ns` | `1,305,922.66 shipments/s` (`0.7657 µs/shipment`) |

### C Reference (`gcc -O3 -mcpu=native`)

| Workload | Median | Min | Max | Throughput / Unit Latency |
|---|---:|---:|---:|---|
| 10,000 Full Multi-Hub Routes | `154,100,004 ns` (`154.10 ms`) | `154,016,063 ns` | `154,414,537 ns` | `64,892.92 routes/s` (`15.410 µs/route`) |
| Tropical `(min,+)` 32×32 APSP (avg of 100 reps) | `120,077 ns` (`120.08 µs`) | `119,007 ns` | `120,553 ns` | `120.077 µs/APSP` |
| 10,000 Incremental Delay Re-Routes | `40,186,259 ns` (`40.19 ms`) | `40,171,032 ns` | `40,245,405 ns` | `248,841.28 reroutes/s` (`4.019 µs/reroute`) |
| 10,000 Full-Rebuild Re-Routes | `142,266,832 ns` (`142.27 ms`) | `141,941,380 ns` | `142,363,501 ns` | `70,290.45 reroutes/s` (`14.227 µs/reroute`; `3.540×` inc speedup) |
| 100,000 Shipments + BFT Customs + SHA-256 BoL Chain | `72,597,000 ns` (`72.60 ms`) | `72,088,197 ns` | `73,069,806 ns` | `1,377,467.39 shipments/s` (`0.7260 µs/shipment`) |

### Python 3.12 (`heapq` + `dict` + OpenSSL `hashlib.sha256`)

| Workload | Median | Min | Max | Throughput / Unit Latency |
|---|---:|---:|---:|---|
| 10,000 Full Multi-Hub Routes | `3,282,611,647 ns` (`3,282.61 ms`) | `3,268,748,946 ns` | `3,294,968,907 ns` | `3,046.35 routes/s` (`328.261 µs/route`) |
| Tropical `(min,+)` 32×32 APSP (avg of 5 reps) | `5,264,483 ns` (`5,264.48 µs`) | `5,258,237 ns` | `5,315,271 ns` | `5,264.483 µs/APSP` |
| 10,000 Incremental Delay Re-Routes | `793,531,237 ns` (`793.53 ms`) | `782,109,449 ns` | `796,833,803 ns` | `12,601.90 reroutes/s` (`79.353 µs/reroute`) |
| 10,000 Full-Rebuild Re-Routes | `3,360,046,944 ns` (`3,360.05 ms`) | `3,333,090,658 ns` | `3,365,714,995 ns` | `2,976.15 reroutes/s` (`336.005 µs/reroute`; `4.234×` inc speedup) |
| 100,000 Shipments + BFT Customs + SHA-256 BoL Chain | `286,663,515 ns` (`286.66 ms`) | `285,015,051 ns` | `287,473,063 ns` | `348,841.04 shipments/s` (`2.8666 µs/shipment`) |

---

## 5. Honest Caveats & Limits

1. **C `-O3 -mcpu=native` beats Pure-OM-2 by `1.05×`–`1.76×` on equal-algorithm kernels:** Pure-OM-2 keeps mandatory array-bounds and loop-bound traps active and compiles through a single-pass 674 KB bootstrapped compiler without GCC's interprocedural register allocation or auto-vectorization. On the 100K SHA-256 BoL + BFT + inventory workload, OM-2 closes to within `5.5%` (`1.05×`) of GCC `-O3`.
2. **Heap Key Packing Difference:** OM-2 packs `(dist << 10) | node` into a single 64-bit key with hole-sifting (valid for `V <= 1024`, `dist < 2^54`), whereas C stores separate `g_hp_key` and `g_hp_node` arrays with `static inline` swaps. Both preserve exact lexicographic `(dist, node)` ordering and bit-exact outputs.
3. **Python OpenSSL `hashlib.sha256`:** Python delegates SHA-256 to OpenSSL's native C/ARMv8-SHA2 assembly, yet Pure-OM-2 scalar `rotr` SHA-256 + inventory + BFT still outperforms Python by `3.74×`.
4. **Shared Multi-Core Host:** Runs were pinned exclusively to Cortex-X925 CPU `19` (`taskset -c 19`); sibling Grace cores remained active with OS/benchmark processes (`< 1%` spread across all 5 interleaved trials).
5. **Fixed Capacities & In-Process Simulation Scope:** Static capacities (`512` hubs, `4,096` directed lanes, `131,072` container IDs) ensure zero heap allocation; synthetic SplitMix64 freight graphs and in-process BFT votes verify algorithmic/cryptographic correctness rather than live carrier EDI/TLS/disk-WAL networking. Linux AArch64 only (`x86` NOT_RUN).
