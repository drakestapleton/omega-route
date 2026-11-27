/* SPDX-License-Identifier: Apache-2.0 */
/* ref/route_ref.c: C11 reference engine for omega-route (Market #10)
 * Compiled with: gcc -O3 -mcpu=native -Wall -Wextra ref/route_ref.c -o route_ref_c
 * Must match pure seeded OM-2 omega-route bit-for-bit on every checksum and SHA-256 BoL root.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    RT_HUBS = 512,
    RT_EDGES = 4096,
    RT_DEG = 8,
    RT_TIER1 = 32,
    RT_MAX_CID = 131072,
    RT_INIT_STOCK = 1000000
};

static const uint64_t RT_INF = 4611686018427387903ULL;
static const uint32_t RT_NONE = 4294967295U;
static const uint64_t RT_ALPHA_COST = 1ULL;
static const uint64_t RT_ALPHA_TIME = 10ULL;
static const uint64_t RT_ALPHA_CARB = 5ULL;

enum {
    RT_OK = 0,
    RT_ERR_DUP_CID = 1,
    RT_ERR_ZERO_UNITS = 2,
    RT_ERR_LOW_STOCK = 3,
    RT_ERR_BAD_HUB = 4
};

enum {
    RT_CUST_CLEAR4 = 0,
    RT_CUST_CLEAR3 = 1,
    RT_CUST_HOLD = 2
};

static uint64_t g_rng;
static uint32_t g_head[RT_HUBS + 1];
static uint32_t g_edst[RT_EDGES];
static uint64_t g_ecost[RT_EDGES];
static uint64_t g_etime[RT_EDGES];
static uint64_t g_ecarb[RT_EDGES];
static uint64_t g_ew[RT_EDGES];
static uint64_t g_base_etime[RT_EDGES];
static uint64_t g_base_ew[RT_EDGES];

static uint32_t g_rhead[RT_HUBS + 1];
static uint32_t g_rsrc[RT_EDGES];
static uint32_t g_reid[RT_EDGES];
static uint32_t g_rcnt[RT_HUBS];

static uint64_t g_dist[RT_HUBS];
static uint64_t g_ptm[RT_HUBS];
static uint32_t g_phub[RT_HUBS];
static uint32_t g_peid[RT_HUBS];
static uint32_t g_hp_node[RT_HUBS];
static uint64_t g_hp_key[RT_HUBS];
static uint32_t g_hp_pos[RT_HUBS];
static uint64_t g_hp_sz;

static uint32_t g_spt_head[RT_HUBS];
static uint32_t g_spt_prev[RT_HUBS];
static uint32_t g_spt_next[RT_HUBS];
static uint8_t  g_aff_mark[RT_HUBS];
static uint32_t g_aff_list[RT_HUBS];
static uint32_t g_delay_eids[512];
static uint64_t g_delay_mins[512];

static uint64_t g_trop_a[RT_TIER1 * RT_TIER1];
static uint64_t g_trop_b[RT_TIER1 * RT_TIER1];

static uint64_t g_apsp_w[RT_HUBS * RT_HUBS];
static uint32_t g_apsp_t[RT_HUBS * RT_HUBS];

static uint64_t g_wh[RT_HUBS];
static uint64_t g_total_mfg, g_in_transit, g_customs_held, g_bol_seq;
static uint64_t g_clear4, g_clear3, g_hold, g_refused;
static uint8_t  g_cid_st[RT_MAX_CID];
static uint64_t g_quar_cnt[4];
static uint8_t  g_bol_tip[32];
static uint8_t  g_bol_buf[80];
static uint64_t g_bft_v[16];

static inline uint64_t monons(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static inline uint64_t rng_next(void) {
    g_rng += 0x9e3779b97f4a7c15ULL;
    uint64_t z = g_rng;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/* FIPS 180-4 SHA-256 (exact portable C11) */
static const uint32_t SHA256_K[64] = {
    0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
    0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
    0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
    0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
    0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
    0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
    0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
    0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U
};

static inline uint32_t rotr32(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32U - n));
}

static inline uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void sha256_compress(uint32_t h[8], uint32_t w[64]) {
    for (int t = 16; t < 64; t++) {
        uint32_t w2 = w[t - 2];
        uint32_t w15 = w[t - 15];
        uint32_t g1 = rotr32(w2, 17) ^ rotr32(w2, 19) ^ (w2 >> 10);
        uint32_t g0 = rotr32(w15, 7) ^ rotr32(w15, 18) ^ (w15 >> 3);
        w[t] = g1 + w[t - 7] + g0 + w[t - 16];
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    uint32_t e = h[4], f = h[5], g = h[6], hv = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = hv + s1 + ch + SHA256_K[i] + w[i];
        uint32_t s0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + mj;
        hv = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hv;
}

static void sha256_80(const uint8_t buf[80], uint8_t dig[32]) {
    uint32_t h[8] = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
    };
    uint32_t w[64];
    for (int t = 0; t < 16; t++) w[t] = be32(buf + t * 4);
    sha256_compress(h, w);
    for (int t = 0; t < 4; t++) w[t] = be32(buf + 64 + t * 4);
    w[4] = 0x80000000U;
    for (int t = 5; t < 15; t++) w[t] = 0;
    w[15] = 640U;
    sha256_compress(h, w);
    for (int j = 0; j < 8; j++) {
        dig[j * 4 + 0] = (uint8_t)(h[j] >> 24);
        dig[j * 4 + 1] = (uint8_t)(h[j] >> 16);
        dig[j * 4 + 2] = (uint8_t)(h[j] >> 8);
        dig[j * 4 + 3] = (uint8_t)(h[j]);
    }
}

static inline void put_u32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xffU);
    p[1] = (uint8_t)((v >> 8) & 0xffU);
    p[2] = (uint8_t)((v >> 16) & 0xffU);
    p[3] = (uint8_t)((v >> 24) & 0xffU);
}

static inline void put_u64le(uint8_t *p, uint64_t v) {
    put_u32le(p, (uint32_t)(v & 0xffffffffULL));
    put_u32le(p + 4, (uint32_t)(v >> 32));
}

static uint64_t pick_dst(uint64_t u, uint64_t k) {
    if (k == 0) return (u + 1) % 512;
    if (k == 1) {
        if (u < 32) return (u + 7) % 32;
        if (u < 128) return u % 32;
        return 32 + (u % 96);
    }
    if (k == 2) {
        if (u < 32) return 32 + ((u * 3) % 96);
        if (u < 128) return 128 + (((u - 32) * 4) % 384);
        return (u + 511) % 512;
    }
    uint64_t rv = rng_next();
    if (u < 32 && k < 5) {
        uint64_t d = rv % 32;
        if (d == u) d = (u + 1) % 32;
        return d;
    }
    uint64_t d = rv % 512;
    if (d == u) d = (u + 1) % 512;
    return d;
}

static void build_graph(void) {
    g_rng = 0x524f55544553434dULL;
    memset(g_rcnt, 0, sizeof(g_rcnt));
    for (uint64_t u = 0; u < RT_HUBS; u++) {
        g_head[u] = (uint32_t)(u * 8);
        for (uint64_t k = 0; k < 8; k++) {
            uint64_t e = u * 8 + k;
            uint64_t d = pick_dst(u, k);
            g_edst[e] = (uint32_t)d;
            g_rcnt[d]++;
            uint64_t cst = 500 + (rng_next() % 9500);
            uint64_t tm  = 30 + (rng_next() % 1410);
            uint64_t crb = 20 + (rng_next() % 980);
            uint64_t w = cst * RT_ALPHA_COST + tm * RT_ALPHA_TIME + crb * RT_ALPHA_CARB;
            g_ecost[e] = cst; g_etime[e] = tm; g_ecarb[e] = crb;
            g_ew[e] = w; g_base_etime[e] = tm; g_base_ew[e] = w;
        }
    }
    g_head[RT_HUBS] = RT_EDGES;
    uint32_t acc = 0;
    for (uint64_t h = 0; h < RT_HUBS; h++) {
        g_rhead[h] = acc;
        acc += g_rcnt[h];
        g_rcnt[h] = 0;
    }
    g_rhead[RT_HUBS] = acc;
    for (uint64_t u = 0; u < RT_HUBS; u++) {
        for (uint64_t k = 0; k < 8; k++) {
            uint64_t e = u * 8 + k;
            uint32_t d = g_edst[e];
            uint32_t pos = g_rhead[d] + g_rcnt[d]++;
            g_rsrc[pos] = (uint32_t)u;
            g_reid[pos] = (uint32_t)e;
        }
    }
}

static void restore_base_weights(void) {
    memcpy(g_etime, g_base_etime, sizeof(g_etime));
    memcpy(g_ew, g_base_ew, sizeof(g_ew));
}

static inline bool hp_less(uint64_t a, uint64_t b) {
    if (g_hp_key[a] != g_hp_key[b]) return g_hp_key[a] < g_hp_key[b];
    return g_hp_node[a] < g_hp_node[b];
}

static inline void hp_swap(uint64_t a, uint64_t b) {
    uint32_t na = g_hp_node[a], nb = g_hp_node[b];
    uint64_t ka = g_hp_key[a], kb = g_hp_key[b];
    g_hp_node[a] = nb; g_hp_node[b] = na;
    g_hp_key[a] = kb;  g_hp_key[b] = ka;
    g_hp_pos[nb] = (uint32_t)a;
    g_hp_pos[na] = (uint32_t)b;
}

static inline void hp_sift_up(uint64_t cur) {
    while (cur > 0) {
        uint64_t par = (cur - 1) >> 1;
        if (hp_less(cur, par)) {
            hp_swap(cur, par);
            cur = par;
        } else break;
    }
}

static inline void hp_sift_down(uint64_t cur) {
    for (;;) {
        uint64_t lf = (cur << 1) + 1;
        if (lf >= g_hp_sz) break;
        uint64_t sm = lf;
        uint64_t rg = lf + 1;
        if (rg < g_hp_sz && hp_less(rg, sm)) sm = rg;
        if (hp_less(sm, cur)) {
            hp_swap(cur, sm);
            cur = sm;
        } else break;
    }
}

static inline void hp_push_dec(uint64_t v, uint64_t key) {
    uint32_t p = g_hp_pos[v];
    if (p == RT_NONE) {
        uint64_t sz = g_hp_sz++;
        g_hp_node[sz] = (uint32_t)v;
        g_hp_key[sz] = key;
        g_hp_pos[v] = (uint32_t)sz;
        hp_sift_up(sz);
    } else {
        g_hp_key[p] = key;
        hp_sift_up(p);
    }
}

static inline uint64_t hp_pop(void) {
    uint64_t top = g_hp_node[0];
    g_hp_pos[top] = RT_NONE;
    g_hp_sz--;
    if (g_hp_sz > 0) {
        uint32_t ln = g_hp_node[g_hp_sz];
        g_hp_node[0] = ln;
        g_hp_key[0] = g_hp_key[g_hp_sz];
        g_hp_pos[ln] = 0;
        hp_sift_down(0);
    }
    return top;
}

static void dijkstra_full(uint64_t src) {
    for (int i = 0; i < RT_HUBS; i++) {
        g_dist[i] = RT_INF;
        g_ptm[i] = 0;
        g_phub[i] = RT_NONE;
        g_peid[i] = RT_NONE;
        g_hp_pos[i] = RT_NONE;
    }
    g_hp_sz = 0;
    g_dist[src] = 0;
    hp_push_dec(src, 0);
    while (g_hp_sz > 0) {
        uint64_t u = hp_pop();
        uint64_t du = g_dist[u];
        uint32_t eend = g_head[u + 1];
        for (uint32_t e = g_head[u]; e < eend; e++) {
            uint32_t v = g_edst[e];
            uint64_t cand = du + g_ew[e];
            if (cand < g_dist[v]) {
                g_dist[v] = cand;
                g_ptm[v] = g_ptm[u] + g_etime[e];
                g_phub[v] = (uint32_t)u;
                g_peid[v] = e;
                hp_push_dec(v, cand);
            }
        }
    }
}

static void spt_attach(uint32_t p, uint32_t v) {
    uint32_t oh = g_spt_head[p];
    g_spt_prev[v] = RT_NONE;
    g_spt_next[v] = oh;
    if (oh != RT_NONE) g_spt_prev[oh] = v;
    g_spt_head[p] = v;
}

static void spt_detach(uint32_t v) {
    uint32_t p = g_phub[v];
    if (p == RT_NONE) return;
    uint32_t pv = g_spt_prev[v];
    uint32_t nx = g_spt_next[v];
    if (pv == RT_NONE) g_spt_head[p] = nx;
    else g_spt_next[pv] = nx;
    if (nx != RT_NONE) g_spt_prev[nx] = pv;
    g_spt_prev[v] = RT_NONE;
    g_spt_next[v] = RT_NONE;
}

static void spt_build(void) {
    for (int i = 0; i < RT_HUBS; i++) {
        g_spt_head[i] = RT_NONE;
        g_spt_prev[i] = RT_NONE;
        g_spt_next[i] = RT_NONE;
        g_aff_mark[i] = 0;
    }
    for (uint32_t v = 0; v < RT_HUBS; v++) {
        if (g_phub[v] != RT_NONE) spt_attach(g_phub[v], v);
    }
}

static uint64_t inc_reroute(uint64_t k) {
    for (uint64_t i = 0; i < k; i++) {
        uint32_t e = g_delay_eids[i];
        uint64_t dm = g_delay_mins[i];
        g_etime[e] += dm;
        g_ew[e] += dm * RT_ALPHA_TIME;
    }
    uint64_t acnt = 0;
    for (uint64_t i = 0; i < k; i++) {
        uint32_t e = g_delay_eids[i];
        uint32_t v = g_edst[e];
        if (g_peid[v] == e && !g_aff_mark[v]) {
            g_aff_mark[v] = 1;
            g_aff_list[acnt++] = v;
        }
    }
    if (acnt == 0) return 0;
    for (uint64_t qi = 0; qi < acnt; qi++) {
        uint32_t u = g_aff_list[qi];
        for (uint32_t ch = g_spt_head[u]; ch != RT_NONE; ch = g_spt_next[ch]) {
            if (!g_aff_mark[ch]) {
                g_aff_mark[ch] = 1;
                g_aff_list[acnt++] = ch;
            }
        }
    }
    for (uint64_t i = 0; i < acnt; i++) {
        uint32_t v = g_aff_list[i];
        spt_detach(v);
        g_dist[v] = RT_INF;
        g_ptm[v] = 0;
        g_phub[v] = RT_NONE;
        g_peid[v] = RT_NONE;
        g_hp_pos[v] = RT_NONE;
    }
    g_hp_sz = 0;
    for (uint64_t i = 0; i < acnt; i++) {
        uint32_t v = g_aff_list[i];
        uint32_t rend = g_rhead[v + 1];
        for (uint32_t r = g_rhead[v]; r < rend; r++) {
            uint32_t p = g_rsrc[r];
            if (!g_aff_mark[p] && g_dist[p] != RT_INF) {
                uint32_t e = g_reid[r];
                uint64_t cand = g_dist[p] + g_ew[e];
                if (cand < g_dist[v]) {
                    g_dist[v] = cand;
                    g_ptm[v] = g_ptm[p] + g_etime[e];
                    g_phub[v] = p;
                    g_peid[v] = e;
                }
            }
        }
        if (g_dist[v] != RT_INF) hp_push_dec(v, g_dist[v]);
    }
    while (g_hp_sz > 0) {
        uint64_t u = hp_pop();
        uint64_t du = g_dist[u];
        uint32_t eend = g_head[u + 1];
        for (uint32_t e = g_head[u]; e < eend; e++) {
            uint32_t y = g_edst[e];
            if (g_aff_mark[y]) {
                uint64_t cand = du + g_ew[e];
                if (cand < g_dist[y]) {
                    g_dist[y] = cand;
                    g_ptm[y] = g_ptm[u] + g_etime[e];
                    g_phub[y] = (uint32_t)u;
                    g_peid[y] = e;
                    hp_push_dec(y, cand);
                }
            }
        }
    }
    for (uint64_t i = 0; i < acnt; i++) {
        uint32_t v = g_aff_list[i];
        if (g_phub[v] != RT_NONE) spt_attach(g_phub[v], v);
        g_aff_mark[v] = 0;
    }
    return acnt;
}

static uint64_t trop_apsp32(void) {
    for (int i = 0; i < 1024; i++) g_trop_a[i] = RT_INF;
    for (int i = 0; i < 32; i++) g_trop_a[i * 32 + i] = 0;
    for (int u = 0; u < 32; u++) {
        for (uint32_t e = g_head[u]; e < g_head[u + 1]; e++) {
            uint32_t v = g_edst[e];
            if (v < 32 && g_ew[e] < g_trop_a[u * 32 + v]) {
                g_trop_a[u * 32 + v] = g_ew[e];
            }
        }
    }
    for (int sq = 0; sq < 6; sq++) {
        const uint64_t *src = (sq & 1) ? g_trop_b : g_trop_a;
        uint64_t *dst = (sq & 1) ? g_trop_a : g_trop_b;
        for (int i = 0; i < 32; i++) {
            for (int j = 0; j < 32; j++) {
                uint64_t best = RT_INF;
                for (int k = 0; k < 32; k++) {
                    uint64_t va = src[i * 32 + k];
                    uint64_t vb = src[k * 32 + j];
                    if (va != RT_INF && vb != RT_INF) {
                        uint64_t s = va + vb;
                        if (s < best) best = s;
                    }
                }
                dst[i * 32 + j] = best;
            }
        }
    }
    uint64_t chk = 0;
    for (int i = 0; i < 1024; i++) {
        if (g_trop_a[i] != RT_INF) chk += g_trop_a[i];
    }
    return chk;
}

static void inv_reset(void) {
    for (int h = 0; h < RT_HUBS; h++) g_wh[h] = RT_INIT_STOCK;
    g_total_mfg = (uint64_t)RT_HUBS * (uint64_t)RT_INIT_STOCK;
    g_in_transit = 0; g_customs_held = 0; g_bol_seq = 0;
    g_clear4 = 0; g_clear3 = 0; g_hold = 0; g_refused = 0;
    memset(g_cid_st, 0, sizeof(g_cid_st));
    memset(g_quar_cnt, 0, sizeof(g_quar_cnt));
    memset(g_bol_tip, 0, sizeof(g_bol_tip));
}

static bool check_conservation(void) {
    uint64_t tot = g_in_transit + g_customs_held;
    for (int h = 0; h < RT_HUBS; h++) tot += g_wh[h];
    return tot == g_total_mfg;
}

static bool bft_eq(int a, int b) {
    return g_bft_v[a*4+0] == g_bft_v[b*4+0] &&
           g_bft_v[a*4+1] == g_bft_v[b*4+1] &&
           g_bft_v[a*4+2] == g_bft_v[b*4+2] &&
           g_bft_v[a*4+3] == g_bft_v[b*4+3];
}

static uint32_t bft_eval(void) {
    if (bft_eq(0, 1) && bft_eq(0, 2) && bft_eq(0, 3)) return RT_CUST_CLEAR4;
    uint32_t best_cnt = 0, best_idx = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t cnt = 0;
        for (int j = 0; j < 4; j++) if (bft_eq(i, j)) cnt++;
        if (cnt > best_cnt) { best_cnt = cnt; best_idx = (uint32_t)i; }
    }
    if (best_cnt == 4) return RT_CUST_CLEAR4;
    if (best_cnt == 3) {
        for (int i = 0; i < 4; i++) {
            if (!bft_eq(i, (int)best_idx)) g_quar_cnt[i]++;
        }
        return RT_CUST_CLEAR3;
    }
    return RT_CUST_HOLD;
}

static uint32_t ship_exec(uint64_t cid, uint64_t src, uint64_t dst, uint64_t units, uint64_t fmode) {
    if (cid >= RT_MAX_CID || g_cid_st[cid] != 0) { g_refused++; return RT_ERR_DUP_CID; }
    if (src >= RT_HUBS || dst >= RT_HUBS) { g_refused++; return RT_ERR_BAD_HUB; }
    if (units == 0) { g_refused++; return RT_ERR_ZERO_UNITS; }
    if (units > g_wh[src]) { g_refused++; return RT_ERR_LOW_STOCK; }

    g_wh[src] -= units;
    g_in_transit += units;
    g_cid_st[cid] = 1;

    uint64_t b0 = (cid + src * 0x9e3779b97f4a7c15ULL) ^ (uint64_t)g_bol_tip[0];
    uint64_t b1 = (dst + units * 0xbf58476d1ce4e5b9ULL) ^ (uint64_t)g_bol_tip[8];
    uint64_t b2 = (cid * 17ULL + dst) ^ (uint64_t)g_bol_tip[16];
    uint64_t b3 = (src * 31ULL + units) ^ (uint64_t)g_bol_tip[24];
    for (int i = 0; i < 4; i++) {
        g_bft_v[i*4+0] = b0; g_bft_v[i*4+1] = b1;
        g_bft_v[i*4+2] = b2; g_bft_v[i*4+3] = b3;
    }
    if (fmode > 0) {
        if (fmode <= 4) g_bft_v[(fmode - 1) * 4] ^= 1ULL;
        else { g_bft_v[8] ^= 2ULL; g_bft_v[12] ^= 4ULL; }
    }
    uint32_t dec = bft_eval();

    g_in_transit -= units;
    if (dec == RT_CUST_HOLD) {
        g_customs_held += units;
        g_cid_st[cid] = 3;
        g_hold++;
    } else {
        g_wh[dst] += units;
        g_cid_st[cid] = 2;
        if (dec == RT_CUST_CLEAR4) g_clear4++;
        else g_clear3++;
    }

    memcpy(g_bol_buf, g_bol_tip, 32);
    put_u64le(g_bol_buf + 32, cid);
    put_u32le(g_bol_buf + 40, (uint32_t)src);
    put_u32le(g_bol_buf + 44, (uint32_t)dst);
    put_u64le(g_bol_buf + 48, units);
    put_u64le(g_bol_buf + 56, g_apsp_w[src * RT_HUBS + dst]);
    put_u32le(g_bol_buf + 64, g_apsp_t[src * RT_HUBS + dst]);
    put_u32le(g_bol_buf + 68, dec);
    put_u64le(g_bol_buf + 72, g_bol_seq);
    sha256_80(g_bol_buf, g_bol_tip);
    g_bol_seq++;
    return RT_OK;
}

static uint64_t dist_sum(void) {
    uint64_t s = 0;
    for (int i = 0; i < RT_HUBS; i++) s += g_dist[i];
    return s;
}

int main(void) {
    build_graph();
    printf("ENGINE=c_gcc_o3\n");

    uint64_t t0 = monons();
    uint64_t w1_chk = 0;
    for (uint64_t q = 0; q < 10000; q++) {
        uint64_t src = q % RT_HUBS;
        dijkstra_full(src);
        if (q < RT_HUBS) {
            for (int v = 0; v < RT_HUBS; v++) {
                g_apsp_w[src * RT_HUBS + v] = g_dist[v];
                g_apsp_t[src * RT_HUBS + v] = (uint32_t)(g_ptm[v] & 0xffffffffULL);
            }
        }
        w1_chk += dist_sum();
    }
    uint64_t t1 = monons();
    printf("FULL_ROUTES_10K_NS=%llu\n", (unsigned long long)(t1 - t0));
    printf("FULL_ROUTES_DIST_CHK=%llu\n", (unsigned long long)w1_chk);

    uint64_t t2 = monons();
    uint64_t tchk = 0;
    for (int rep = 0; rep < 100; rep++) tchk = trop_apsp32();
    uint64_t t3 = monons();
    printf("TROPICAL_32X32_NS=%llu\n", (unsigned long long)((t3 - t2) / 100ULL));
    printf("TROPICAL_32X32_CHK=%llu\n", (unsigned long long)tchk);

    /* Workload 2: Incremental vs Full Rebuild */
    g_rng = 0x44454c415953434dULL;
    uint64_t inc_ns = 0, inc_chk = 0, aff_tot = 0;
    for (uint64_t h = 0; h < 500; h++) {
        restore_base_weights();
        uint64_t src = h % RT_HUBS;
        dijkstra_full(src);
        spt_build();
        for (uint64_t w = 0; w < 20; w++) {
            uint64_t k = ((w % 5) + 1) * 41;
            for (uint64_t i = 0; i < k; i++) {
                g_delay_eids[i] = (uint32_t)(rng_next() % RT_EDGES);
                g_delay_mins[i] = 60 + (rng_next() % 300);
            }
            uint64_t a0 = monons();
            uint64_t aff = inc_reroute(k);
            uint64_t a1 = monons();
            inc_ns += (a1 - a0);
            aff_tot += aff;
            inc_chk += dist_sum();
        }
    }
    g_rng = 0x44454c415953434dULL;
    uint64_t full_ns = 0, full_chk = 0;
    for (uint64_t h = 0; h < 500; h++) {
        restore_base_weights();
        uint64_t src = h % RT_HUBS;
        for (uint64_t w = 0; w < 20; w++) {
            uint64_t k = ((w % 5) + 1) * 41;
            for (uint64_t i = 0; i < k; i++) {
                g_delay_eids[i] = (uint32_t)(rng_next() % RT_EDGES);
                g_delay_mins[i] = 60 + (rng_next() % 300);
            }
            uint64_t a0 = monons();
            for (uint64_t i = 0; i < k; i++) {
                uint32_t e = g_delay_eids[i];
                uint64_t dm = g_delay_mins[i];
                g_etime[e] += dm;
                g_ew[e] += dm * RT_ALPHA_TIME;
            }
            dijkstra_full(src);
            uint64_t a1 = monons();
            full_ns += (a1 - a0);
            full_chk += dist_sum();
        }
    }
    restore_base_weights();
    printf("INC_REROUTES_10K_NS=%llu\n", (unsigned long long)inc_ns);
    printf("INC_REROUTES_DIST_CHK=%llu\n", (unsigned long long)inc_chk);
    printf("INC_AFFECTED_HUBS_TOTAL=%llu\n", (unsigned long long)aff_tot);
    printf("FULL_REROUTES_10K_NS=%llu\n", (unsigned long long)full_ns);
    printf("FULL_REROUTES_DIST_CHK=%llu\n", (unsigned long long)full_chk);
    if (inc_chk != full_chk) return 12;

    /* Workload 3: 100,000 Shipments */
    uint64_t t4 = monons();
    inv_reset();
    g_rng = 0x424f4c434841494eULL;
    for (uint64_t s = 0; s < 100000; s++) {
        uint64_t src = rng_next() % RT_HUBS;
        uint64_t dst = rng_next() % RT_HUBS;
        if (dst == src) dst = (src + 1) % RT_HUBS;
        uint64_t units = 10 + (rng_next() % 490);
        uint64_t r4 = rng_next();
        uint64_t md = r4 % 100;
        uint64_t fm = (md >= 98) ? 5 : ((md >= 90) ? ((r4 % 4) + 1) : 0);
        if (ship_exec(s + 1, src, dst, units, fm) != RT_OK) return 11;
    }
    uint64_t ichk = 0;
    for (uint64_t h = 0; h < RT_HUBS; h++) ichk += (h + 1) * g_wh[h];
    uint64_t t5 = monons();
    printf("SHIPMENTS_100K_NS=%llu\n", (unsigned long long)(t5 - t4));
    printf("INVENTORY_CHK=%llu\n", (unsigned long long)ichk);
    int cok = check_conservation() ? 1 : 0;
    printf("CONSERVATION_OK=%d\n", cok);
    if (!cok) return 13;
    printf("CUSTOMS_CLEAR_4_4=%llu\n", (unsigned long long)g_clear4);
    printf("CUSTOMS_CLEAR_3_4=%llu\n", (unsigned long long)g_clear3);
    printf("CUSTOMS_HOLD_2_4=%llu\n", (unsigned long long)g_hold);
    printf("QUARANTINE_COUNTS=%llu %llu %llu %llu\n",
           (unsigned long long)g_quar_cnt[0], (unsigned long long)g_quar_cnt[1],
           (unsigned long long)g_quar_cnt[2], (unsigned long long)g_quar_cnt[3]);
    printf("BOL_SHA256_ROOT=");
    for (int i = 0; i < 32; i++) printf("%02x", g_bol_tip[i]);
    printf("\n");
    return 0;
}
