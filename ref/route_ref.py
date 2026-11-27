#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# ref/route_ref.py: Python 3 baseline (heapq Dijkstra + dict inventory + hashlib SHA-256)
# Must produce bit-exact parity with pure seeded OM-2 omega-route and C gcc -O3 reference.

import hashlib
import heapq
import struct
import time

RT_HUBS = 512
RT_EDGES = 4096
RT_TIER1 = 32
RT_INF = 4611686018427387903
RT_ALPHA_COST = 1
RT_ALPHA_TIME = 10
RT_ALPHA_CARB = 5
RT_INIT_STOCK = 1000000
MASK64 = 0xFFFFFFFFFFFFFFFF

RT_CUST_CLEAR4 = 0
RT_CUST_CLEAR3 = 1
RT_CUST_HOLD = 2


class SplitMix64:
    __slots__ = ("state",)

    def __init__(self, seed: int) -> None:
        self.state = seed & MASK64

    def next(self) -> int:
        self.state = (self.state + 0x9E3779B97F4A7C15) & MASK64
        z = self.state
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK64
        return (z ^ (z >> 31)) & MASK64


def pick_dst(u: int, k: int, rng: SplitMix64) -> int:
    if k == 0:
        return (u + 1) % 512
    if k == 1:
        if u < 32:
            return (u + 7) % 32
        if u < 128:
            return u % 32
        return 32 + (u % 96)
    if k == 2:
        if u < 32:
            return 32 + ((u * 3) % 96)
        if u < 128:
            return 128 + (((u - 32) * 4) % 384)
        return (u + 511) % 512
    rv = rng.next()
    if u < 32 and k < 5:
        d = rv % 32
        return (u + 1) % 32 if d == u else d
    d = rv % 512
    return (u + 1) % 512 if d == u else d


def build_graph():
    rng = SplitMix64(0x524F55544553434D)
    adj = [[] for _ in range(RT_HUBS)]
    rev = [[] for _ in range(RT_HUBS)]
    edst = [0] * RT_EDGES
    etime = [0] * RT_EDGES
    ew = [0] * RT_EDGES
    base_etime = [0] * RT_EDGES
    base_ew = [0] * RT_EDGES

    for u in range(RT_HUBS):
        row = adj[u]
        for k in range(8):
            e = u * 8 + k
            d = pick_dst(u, k, rng)
            cst = 500 + (rng.next() % 9500)
            tm = 30 + (rng.next() % 1410)
            crb = 20 + (rng.next() % 980)
            w = cst * RT_ALPHA_COST + tm * RT_ALPHA_TIME + crb * RT_ALPHA_CARB
            edst[e] = d
            etime[e] = tm
            ew[e] = w
            base_etime[e] = tm
            base_ew[e] = w
            row.append((e, d))
            rev[d].append((e, u))
    return adj, rev, edst, etime, ew, base_etime, base_ew


def dijkstra_full(src, adj, ew, etime):
    dist = [RT_INF] * RT_HUBS
    ptm = [0] * RT_HUBS
    phub = [-1] * RT_HUBS
    peid = [-1] * RT_HUBS
    dist[src] = 0
    hp = [(0, src)]
    heappop = heapq.heappop
    heappush = heapq.heappush
    while hp:
        du, u = heappop(hp)
        if du != dist[u]:
            continue
        tu = ptm[u]
        for e, v in adj[u]:
            cand = du + ew[e]
            if cand < dist[v]:
                dist[v] = cand
                ptm[v] = tu + etime[e]
                phub[v] = u
                peid[v] = e
                heappush(hp, (cand, v))
    return dist, ptm, phub, peid


def trop_apsp32(adj, ew):
    a = [[RT_INF] * 32 for _ in range(32)]
    for i in range(32):
        a[i][i] = 0
    for u in range(32):
        for e, v in adj[u]:
            if v < 32 and ew[e] < a[u][v]:
                a[u][v] = ew[e]
    for _ in range(6):
        b = [[RT_INF] * 32 for _ in range(32)]
        for i in range(32):
            ai = a[i]
            bi = b[i]
            for k in range(32):
                va = ai[k]
                if va == RT_INF:
                    continue
                ak = a[k]
                for j in range(32):
                    vb = ak[j]
                    if vb != RT_INF:
                        s = va + vb
                        if s < bi[j]:
                            bi[j] = s
        a = b
    return sum(v for row in a for v in row if v != RT_INF)


def main():
    adj, rev, edst, etime, ew, base_etime, base_ew = build_graph()
    print("ENGINE=python3_heapq")

    # Workload 1: 10,000 full multi-hub Dijkstra route optimizations
    apsp_w = [None] * RT_HUBS
    apsp_t = [None] * RT_HUBS
    t0 = time.monotonic_ns()
    w1_chk = 0
    for q in range(10000):
        src = q % RT_HUBS
        dist, ptm, _, _ = dijkstra_full(src, adj, ew, etime)
        if q < RT_HUBS:
            apsp_w[src] = dist
            apsp_t[src] = [x & 0xFFFFFFFF for x in ptm]
        w1_chk = (w1_chk + sum(dist)) & MASK64
    t1 = time.monotonic_ns()
    print(f"FULL_ROUTES_10K_NS={t1 - t0}")
    print(f"FULL_ROUTES_DIST_CHK={w1_chk}")

    # Tropical 32x32 APSP (5 reps for clean average)
    t2 = time.monotonic_ns()
    tchk = 0
    for _ in range(5):
        tchk = trop_apsp32(adj, ew)
    t3 = time.monotonic_ns()
    print(f"TROPICAL_32X32_NS={(t3 - t2) // 5}")
    print(f"TROPICAL_32X32_CHK={tchk}")

    # Workload 2: 10,000 incremental edge-delay re-routes (500 hubs x 20 waves)
    rng = SplitMix64(0x44454C415953434D)
    inc_ns = 0
    inc_chk = 0
    aff_tot = 0
    heappop = heapq.heappop
    heappush = heapq.heappush
    for h in range(500):
        etime[:] = base_etime
        ew[:] = base_ew
        src = h % RT_HUBS
        dist, ptm, phub, peid = dijkstra_full(src, adj, ew, etime)
        children = [set() for _ in range(RT_HUBS)]
        for v in range(RT_HUBS):
            if phub[v] != -1:
                children[phub[v]].add(v)
        aff_mark = [False] * RT_HUBS
        for w in range(20):
            k = ((w % 5) + 1) * 41
            deids = [0] * k
            dmins = [0] * k
            for i in range(k):
                deids[i] = rng.next() % RT_EDGES
                dmins[i] = 60 + (rng.next() % 300)
            a0 = time.monotonic_ns()
            for i in range(k):
                e = deids[i]
                dm = dmins[i]
                etime[e] += dm
                ew[e] += dm * RT_ALPHA_TIME
            aff_list = []
            for i in range(k):
                e = deids[i]
                v = edst[e]
                if peid[v] == e and not aff_mark[v]:
                    aff_mark[v] = True
                    aff_list.append(v)
            if aff_list:
                qi = 0
                while qi < len(aff_list):
                    u = aff_list[qi]
                    qi += 1
                    for ch in children[u]:
                        if not aff_mark[ch]:
                            aff_mark[ch] = True
                            aff_list.append(ch)
                for v in aff_list:
                    p = phub[v]
                    if p != -1:
                        children[p].discard(v)
                    dist[v] = RT_INF
                    ptm[v] = 0
                    phub[v] = -1
                    peid[v] = -1
                hp = []
                for v in aff_list:
                    dv = RT_INF
                    tv = 0
                    pv = -1
                    ev = -1
                    for e, p in rev[v]:
                        if not aff_mark[p] and dist[p] != RT_INF:
                            cand = dist[p] + ew[e]
                            if cand < dv:
                                dv = cand
                                tv = ptm[p] + etime[e]
                                pv = p
                                ev = e
                    if dv != RT_INF:
                        dist[v] = dv
                        ptm[v] = tv
                        phub[v] = pv
                        peid[v] = ev
                        heappush(hp, (dv, v))
                while hp:
                    du, u = heappop(hp)
                    if du != dist[u]:
                        continue
                    tu = ptm[u]
                    for e, y in adj[u]:
                        if aff_mark[y]:
                            cand = du + ew[e]
                            if cand < dist[y]:
                                dist[y] = cand
                                ptm[y] = tu + etime[e]
                                phub[y] = u
                                peid[y] = e
                                heappush(hp, (cand, y))
                for v in aff_list:
                    if phub[v] != -1:
                        children[phub[v]].add(v)
                    aff_mark[v] = False
            a1 = time.monotonic_ns()
            inc_ns += a1 - a0
            aff_tot += len(aff_list)
            inc_chk = (inc_chk + sum(dist)) & MASK64

    # Also time 10,000 full-rebuild Dijkstra re-routes on the exact same delayed graphs
    rng = SplitMix64(0x44454C415953434D)
    full_ns = 0
    full_chk = 0
    for h in range(500):
        etime[:] = base_etime
        ew[:] = base_ew
        src = h % RT_HUBS
        for w in range(20):
            k = ((w % 5) + 1) * 41
            deids = [0] * k
            dmins = [0] * k
            for i in range(k):
                deids[i] = rng.next() % RT_EDGES
                dmins[i] = 60 + (rng.next() % 300)
            a0 = time.monotonic_ns()
            for i in range(k):
                e = deids[i]
                dm = dmins[i]
                etime[e] += dm
                ew[e] += dm * RT_ALPHA_TIME
            dist, _, _, _ = dijkstra_full(src, adj, ew, etime)
            a1 = time.monotonic_ns()
            full_ns += a1 - a0
            full_chk = (full_chk + sum(dist)) & MASK64

    etime[:] = base_etime
    ew[:] = base_ew
    print(f"INC_REROUTES_10K_NS={inc_ns}")
    print(f"INC_REROUTES_DIST_CHK={inc_chk}")
    print(f"INC_AFFECTED_HUBS_TOTAL={aff_tot}")
    print(f"FULL_REROUTES_10K_NS={full_ns}")
    print(f"FULL_REROUTES_DIST_CHK={full_chk}")
    if inc_chk != full_chk:
        raise RuntimeError("incremental vs full checksum mismatch")

    # Workload 3: 100,000 dict-inventory + 3-of-4 BFT customs + hashlib SHA-256 BoL chain
    t4 = time.monotonic_ns()
    wh = {h: RT_INIT_STOCK for h in range(RT_HUBS)}
    total_mfg = RT_HUBS * RT_INIT_STOCK
    in_transit = 0
    customs_held = 0
    bol_seq = 0
    clear4 = clear3 = hold = 0
    cid_st = {}
    quar_cnt = [0, 0, 0, 0]
    bol_tip = b"\x00" * 32
    rng = SplitMix64(0x424F4C434841494E)
    pack_bol = struct.Struct("<32sQIIQQIIQ").pack
    sha256 = hashlib.sha256

    for s in range(100000):
        cid = s + 1
        src = rng.next() % RT_HUBS
        dst = rng.next() % RT_HUBS
        if dst == src:
            dst = (src + 1) % RT_HUBS
        units = 10 + (rng.next() % 490)
        r4 = rng.next()
        md = r4 % 100
        fm = 5 if md >= 98 else (((r4 % 4) + 1) if md >= 90 else 0)

        if cid in cid_st or units == 0 or units > wh[src]:
            raise RuntimeError("shipment guard failed")
        wh[src] -= units
        in_transit += units
        cid_st[cid] = 1

        b0 = ((cid + src * 0x9E3779B97F4A7C15) & MASK64) ^ bol_tip[0]
        b1 = ((dst + units * 0xBF58476D1CE4E5B9) & MASK64) ^ bol_tip[8]
        b2 = ((cid * 17 + dst) & MASK64) ^ bol_tip[16]
        b3 = ((src * 31 + units) & MASK64) ^ bol_tip[24]
        v0 = (b0, b1, b2, b3)
        votes = [v0, v0, v0, v0]
        if fm > 0:
            if fm <= 4:
                rog = fm - 1
                votes[rog] = (b0 ^ 1, b1, b2, b3)
            else:
                votes[2] = (b0 ^ 2, b1, b2, b3)
                votes[3] = (b0 ^ 4, b1, b2, b3)

        best_cnt = 0
        best_idx = 0
        for i in range(4):
            vi = votes[i]
            cnt = (vi == votes[0]) + (vi == votes[1]) + (vi == votes[2]) + (vi == votes[3])
            if cnt > best_cnt:
                best_cnt = cnt
                best_idx = i
        if best_cnt == 4:
            dec = RT_CUST_CLEAR4
        elif best_cnt == 3:
            dec = RT_CUST_CLEAR3
            win_v = votes[best_idx]
            for i in range(4):
                if votes[i] != win_v:
                    quar_cnt[i] += 1
        else:
            dec = RT_CUST_HOLD

        in_transit -= units
        if dec == RT_CUST_HOLD:
            customs_held += units
            cid_st[cid] = 3
            hold += 1
        else:
            wh[dst] += units
            cid_st[cid] = 2
            if dec == RT_CUST_CLEAR4:
                clear4 += 1
            else:
                clear3 += 1

        frame = pack_bol(bol_tip, cid, src, dst, units, apsp_w[src][dst], apsp_t[src][dst], dec, bol_seq)
        bol_tip = sha256(frame).digest()
        bol_seq += 1

    ichk = sum((h + 1) * wh[h] for h in range(RT_HUBS)) & MASK64
    t5 = time.monotonic_ns()
    cok = 1 if (sum(wh.values()) + in_transit + customs_held == total_mfg) else 0
    print(f"SHIPMENTS_100K_NS={t5 - t4}")
    print(f"INVENTORY_CHK={ichk}")
    print(f"CONSERVATION_OK={cok}")
    print(f"CUSTOMS_CLEAR_4_4={clear4}")
    print(f"CUSTOMS_CLEAR_3_4={clear3}")
    print(f"CUSTOMS_HOLD_2_4={hold}")
    print(f"QUARANTINE_COUNTS={quar_cnt[0]} {quar_cnt[1]} {quar_cnt[2]} {quar_cnt[3]}")
    print(f"BOL_SHA256_ROOT={bol_tip.hex()}")


if __name__ == "__main__":
    main()
