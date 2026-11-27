# omega-route

**Sovereign, Exact-Integer Supply-Chain Routing, Conservation-Checked Inventory & Counterfeit-Proof Customs Provenance in Pure Seeded Omega (OM-2)**

`omega-route` is a standalone, zero-dependency, static AArch64 logistics routing and verifiable supply-chain provenance engine compiled directly from pure seeded Omega (`om2`) via the pinned 408-byte-bootstrapped `omc` compiler — **zero libc, zero heap allocation, zero floating-point drift, and a `30.11 KB` (`30,828 B`) static ELF binary**.

> **Status (Claim Ladder):** `VERIFIED` on DGX Spark Grace AArch64 (`MEASURED_DGX_SPARK_GRACE_A64`, Cortex-X925 CPU `19`, 8/8 positive & negative/refusal gates PASS + 1 mutant negative control PASS + 15-run 3-way bit-exact parity PASS across Pure-OM-2, C `gcc -O3 -mcpu=native`, and Python 3.12). Research-grade deterministic core; not a deployed production ERP/EDI network stack (see [Honest Caveats](#honest-caveats)).

---

## Architecture

1. **Exact Integer Multi-Hub Freight Router (`512` hubs, `4,096` directed lanes):**
   - Realistic 3-tier topology: `32` Tier-1 intercontinental mega-ports/gateways, `96` Tier-2 national distribution hubs, and `384` Tier-3 regional spokes/warehouses in forward + reverse CSR.
   - Exact integer multi-objective edge weights: `w(e) = 1*cost + 10*transit_minutes + 5*carbon_kg_co2e` (`ulong`, zero floating-point rounding drift).
   - **In-Place Binary-Heap Dijkstra (`O((V+E) log V)`)** with zero dynamic heap allocation and deterministic lexicographic `(dist, node)` ordering.
   - **Exact Integer Tropical `(min, +)` Algebra:**
     - Dense `32 × 32` Tier-1 Gateway All-Pairs Tropical matrix squaring (`M <- M ⊗ M` under `(min, +)`).
     - Sparse `512`-hub / `4,096`-lane Tropical `(min, +)` Bellman-Ford independent algebraic verifier proving bit-exact distance equality with Dijkstra across all `512` hubs.
2. **Exact Incremental Edge-Delay Re-Routing (`1–5%` corridor delays):**
   - Maintains a doubly-linked shortest-path tree (`O(1)` attach/detach) and reverse CSR.
   - When `1–5%` (`41..205`) of directed freight lanes incur port congestion or weather delays, marks and repairs **only the affected SPT subtree** (`10.1%` of hubs on average = `51.72 / 512`), achieving a **`4.19×` speedup over OM-2 full rebuild** and **`2.34×` over C `gcc -O3` full rebuild** with **bit-exact distance parity (`224194853571 == 224194853571`)**.
3. **Conservation-Checked Multi-Warehouse Inventory + Counterfeit-Proof FIPS 180-4 SHA-256 Bill-of-Lading Chain:**
   - Enforces strict exact-integer unit conservation across all `512` warehouses at every transition:
     `sum(warehouse_qty[0..511]) + in_transit + customs_held == total_manufactured (512,000,000)`.
   - Refuses negative stock overdrafts, zero-unit shipments, and double-spent container IDs without mutating state.
   - Serializes every shipment into a canonical **80-byte little-endian Bill-of-Lading frame** (`prev_tip[32] || cid[8] || src[4] || dst[4] || units[8] || route_weight[8] || route_time[4] || customs_code[4] || seq[8]`) and chains it through **FIPS 180-4 SHA-256** (`om2` native `rotr` over `sh_k` from pinned `seed/ng/sha256.om`, verified bit-exact against NIST vectors and `sh_all(80)`).
4. **3-of-4 BFT Multi-Carrier Customs Clearance Quorum (`N = 3f + 1 = 4`):**
   - Evaluates 4 independent carrier/customs inspector 256-bit manifest votes:
     - **`4/4` agreement:** `CUSTOMS_CLEAR_4_OF_4` (`0` faults) — cargo released to destination warehouse.
     - **`3/4` agreement (`f = 1`):** `CUSTOMS_CLEAR_3_OF_4` — single spoofed/Byzantine inspector identified, quarantined (`mask = 1 << rogue_id`), and logged; cargo safely released.
     - **`<= 2/4` agreement (`f >= 2`):** **fail-closed `CUSTOMS_HOLD`** — cargo quarantined (`customs_held += units`), destination warehouse NOT credited, unit conservation preserved.

---

## Head-to-Head Benchmark (`MEASURED_DGX_SPARK_GRACE_A64`)

Measured on **DGX Spark Grace AArch64**, pinned strictly to **Cortex-X925 CPU `19`** (`taskset -c 19`, 3.9 GHz), across **5 paired interleaved trials** (`om2` -> `c` -> `py` per trial, medians reported; full raw trial arrays in [`docs/evidence/results.json`](docs/evidence/results.json)):

| Metric (Median of 5 Paired Trials, `taskset -c 19`) | Pure-OM-2 `omega-route` | C `gcc -O3 -mcpu=native` | Python 3.12 (`heapq` + `dict` + `hashlib`) | OM-2 vs Python | C vs OM-2 |
|---|---:|---:|---:|---:|---:|
| **Binary / Artifact Size** | **`30.11 KB`** (`30,828 B` static ELF, zero libc) | `70.62 KB` dyn (`65.91 KB` stripped) / `690.63 KB` static (`589.06 KB` stripped) | `12.61 KB` script + CPython/OpenSSL runtime | — | **`22.9×` smaller static ELF** (`2.35×` vs dyn) |
| **10,000 Full Multi-Hub Routes (`512` hubs, `4,096` lanes)** | `271.46 ms` (**`36,837 routes/s`**, `27.15 µs/route`) | `154.10 ms` (`64,893 routes/s`, `15.41 µs/route`) | `3,282.61 ms` (`3,046 routes/s`, `328.26 µs/route`) | **`12.09×` faster** | `1.76×` faster (C) |
| **Tropical `(min, +)` 32×32 Tier-1 Gateway APSP** | `197.58 µs` | `120.08 µs` | `5,264.48 µs` | **`26.64×` faster** | `1.65×` faster (C) |
| **10,000 Incremental Delay Re-Routes (`1–5%` lanes)** | **`60.78 ms`** (**`164,532 reroutes/s`**, **`6.08 µs/reroute`**) | `40.19 ms` (`248,841 reroutes/s`, `4.02 µs/reroute`) | `793.53 ms` (`12,602 reroutes/s`, `79.35 µs/reroute`) | **`13.06×` faster** | `1.51×` faster (C) |
| **10,000 Full-Rebuild Re-Routes (same delayed graphs)** | `254.70 ms` (`39,262 reroutes/s`, `25.47 µs/reroute`) | `142.27 ms` (`70,290 reroutes/s`, `14.23 µs/reroute`) | `3,360.05 ms` (`2,976 reroutes/s`, `336.01 µs/reroute`) | **`13.19×` faster** | `1.79×` faster (C) |
| **Incremental vs Full-Rebuild Speedup (within engine)** | **`4.19×`** (`10.1%` avg hubs touched) | `3.54×` (`10.1%` avg hubs touched) | `4.23×` (`10.1%` avg hubs touched) | **OM-2 Inc vs C Full: `2.34×` faster** | — |
| **100,000 Inventory + BFT Customs + SHA-256 BoL Shipments** | **`76.57 ms`** (**`1,305,923 shipments/s`**, **`0.766 µs/shipment`**) | `72.60 ms` (`1,377,467 shipments/s`, `0.726 µs/shipment`) | `286.66 ms` (`348,841 shipments/s`, `2.867 µs/shipment`) | **`3.74×` faster** | **`1.05×`** (within 5.5%) |

### Bit-Exact 3-Way Parity Proof (All 15 Runs Identical)

Every single checksum and the final 256-bit Bill-of-Lading chain digest matched **bit-for-bit across all 5 Pure-OM-2 runs, all 5 C `-O3` runs, and all 5 Python 3 runs**:

| Field | Exact Verified Value (OM-2 == C == Python 3) |
|---|---|
| `FULL_ROUTES_DIST_CHK` (10,000 full SSSP runs) | `214541905455` |
| `TROPICAL_32X32_CHK` (32×32 Tier-1 APSP) | `33604415` |
| `INC_REROUTES_DIST_CHK == FULL_REROUTES_DIST_CHK` | `224194853571` |
| `INC_AFFECTED_HUBS_TOTAL` (across 10,000 waves) | `517193` (`51.72` hubs/wave = `10.10%`) |
| `INVENTORY_CHK` (weighted 512-warehouse sum) | `131210626773` |
| `CONSERVATION_OK` (`sum(wh) + transit + held == 512,000,000`) | `1` |
| `CUSTOMS_CLEAR_4_4` / `CUSTOMS_CLEAR_3_4` / `CUSTOMS_HOLD_2_4` | `90137` / `7921` / `1942` (sum `= 100,000`) |
| `QUARANTINE_COUNTS` (inspectors 0..3) | `2009 1988 1943 1981` (sum `= 7,921`) |
| `BOL_SHA256_ROOT` (after 100,000 chained 80-byte BoL frames) | `8a60fdb086b898213bbd763e17652005afa424b55b78c0c2cb8e69bc683217ae` |

---

## Verification Gate & Negative/Refusal Controls (`om/route_gate.om`)

Running `taskset -c 19 ./out/omega-route-gate` (`32,140 B` static ELF) produces `GATE PASS gates=8 pass=8 fail=0`:

- **`G1_SHA256_KAT_AND_OM2_PARITY`**: Verifies NIST FIPS 180-4 SHA-256 vectors (`""`, `"abc"`) via pinned `seed/ng/sha256.om` AND proves `rt_hash_bol80` (`om2` native `rotr`) produces bit-identical 32-byte digests to `sh_all(80)`.
- **`G2_TROPICAL_MINPLUS_VS_DIJKSTRA_512_AND_32`**: Verifies Sparse Tropical `(min, +)` Bellman-Ford matches Binary-Heap Dijkstra on all `512` hubs across 4 distinct origins AND Dense `32×32` Tropical APSP satisfies zero diagonal & triangle inequality.
- **`G3_INCREMENTAL_DELAY_REROUTE_1_2_5_PCT_AND_CHAINED`**: Applies chained `1%` (`41`), `2%` (`82`), and `5%` (`205`) corridor delay waves and proves bit-exact distance parity across all `512` hubs vs fresh full-rebuild Dijkstra while skipping untouched hubs (`affected < 512`).
- **`G4_INVENTORY_CONSERVATION_INVARIANT`**: Proves `sum(wh) + in_transit + customs_held == 512,000,000` after every dispatch, delivery, and customs hold.
- **`G5_REFUSED_NEGATIVE_STOCK_AND_ZERO_QTY`**: Refuses overdraft (`wh[src] + 1`), zero-unit shipments, and post-drain negative-stock attempts (`RT_ERR_LOW_STOCK` / `RT_ERR_ZERO_UNITS`) with zero state mutation.
- **`G6_REFUSED_DOUBLE_SPEND_CONTAINER_ID`**: Refuses duplicate container IDs both after delivery and after `CUSTOMS_HOLD` (`RT_ERR_DUP_CID`) with zero state mutation.
- **`G7_DETECTED_1BYTE_COUNTERFEIT_BOL_TAMPER`**: Records a 16-shipment BoL chain, flips 1 bit (`XOR 0x01`) in shipment #7 `units` and shipment #15 `dst_hub`, and proves replay verification detects the counterfeit mismatch and recovers once restored.
- **`G8_BFT_CUSTOMS_4_4_CLEAR_3_4_QUARANTINE_2_4_HOLD`**: Proves `4/4` clears (`mask=0`), all four single-rogue `3/4` cases quarantine the exact Byzantine inspector (`mask = 1 << rogue`) and clear, and both `2/4` (`f=2`) and `1/4` all-divergent votes halt **fail-closed (`CUSTOMS_HOLD`)** without crediting the destination warehouse.
- **Mutant Negative Control**: Flipping 1 hex digit in `G1`'s expected NIST SHA-256 digest causes the gate binary to fail cleanly with `exit=11` (`GATE FAIL code=11`).

---

## Reproducing on DGX Spark AArch64

```bash
# Requires pinned omega-mv seed/out/omc (sha256: 28fca13d44054e26f78c33d1753fd5c005d08e9144d95985c90bd75b60885072)
OMC=~/canon/omega-mv/seed/out/omc CPU=19 TRIALS=5 bash scripts/run_spark_bench.sh
python3 scripts/parse_results.py out docs/evidence/results.json
shasum -a 256 -c docs/evidence/SHA256SUMS.txt
```

### Repository Layout

- `om/sha256.om` — Verbatim copy of pinned `omega-mv/seed/ng/sha256.om` (`sha256: d1493267...97c5e`)
- `om/route_core.om` — Pure OM-2 multi-hub router, Tropical `(min,+)` engine, incremental re-router, conservation inventory, 3-of-4 BFT customs quorum, and FIPS 180-4 SHA-256 BoL chain
- `om/route_gate.om` — Pure OM-2 positive & negative/refusal verification suite (`G1..G8`)
- `om/route_bench.om` — Pure OM-2 head-to-head benchmark binary
- `ref/route_ref.c` — C11 `gcc -O3 -mcpu=native` bit-exact reference engine
- `ref/route_ref.py` — Python 3 (`heapq` + `dict` + `hashlib`) bit-exact baseline
- `scripts/run_spark_bench.sh` & `scripts/parse_results.py` — Reproducible build, gate, mutant control, and 5-trial interleaved benchmark harness
- `docs/evidence/` — Hardware receipt (`RECEIPT.md`), raw trial data (`results.json`), gate outputs (`gate_run.txt`, `gate_mutant_verdict.txt`), and verified checksums (`SHA256SUMS.txt`)

---

## Honest Caveats

1. **C `gcc -O3 -mcpu=native` Speed Advantage on Compute-Bound Loops (`1.05×–1.76×`):** `gcc -O3` outperforms Pure-OM-2 by `1.76×` on full Dijkstra, `1.65×` on dense Tropical `32×32`, `1.51×` on incremental re-routing, and `1.05×` on 100K SHA-256/BFT shipments. `omc` is a single-pass 674 KB seeded compiler that keeps runtime array-bounds and loop-bound checks active without cross-function register allocation or auto-vectorization.
2. **Heap Key Representation Difference:** Pure-OM-2 packs `(dist << 10) | node` into a single 64-bit `ulong` key with hole-sifting (exact for `V <= 1024`, `dist < 2^54`), whereas the C reference stores separate `g_hp_key` and `g_hp_node` arrays with `static inline` swaps. Both implement identical `O(log V)` decrease-key lexicographic `(dist, node)` ordering and match bit-for-bit across all 15 runs.
3. **Python OpenSSL `hashlib.sha256`:** Python's shipment baseline (`348.8K/s`) executes OpenSSL's native C/ARMv8-SHA2 code inside `hashlib.sha256`; Pure-OM-2 (`1.306M/s`) still runs `3.74×` faster using pure scalar OM-2 `rotr` instructions with zero crypto extensions or C libraries.
4. **Shared Host & Scope Limits:** Benchmarks were pinned to isolated Cortex-X925 CPU `19` (`taskset -c 19`) while other Grace cores ran normal OS/sibling workloads (`< 1%` trial-to-trial variance). The engine uses fixed static capacities (`512` hubs, `4,096` lanes, `131,072` container IDs) on synthetic SplitMix64 multi-tier freight graphs and in-process simulated BFT inspector votes; production multi-carrier deployment requires authenticated network transport (mTLS/Ed25519), durable disk persistence, and real EDI/AIS ingestion. Linux AArch64 native only.
