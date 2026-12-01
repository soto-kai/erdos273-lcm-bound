// Low-memory segmented exact candidate sieve v2 for Erdos #273 (C++17, zero false negatives).
//
// Finds ALL integers L in [X/2, X) (X even) such that
//   S(L) = sum_{m | L, m >= 4, m+1 prime} 1/m >= 1.
//
// Exact K-tail theorem (zero false negatives):
//   Let M_max = floor(X / (K + 1)).
//   For any L in [X/2, X) and any divisor m | L with m > M_max:
//     m >= M_max + 1 > X / (K + 1)  ==>  k = L / m < X / (X / (K + 1)) = K + 1,
//   so k in {1, 2, ..., K}. Since distinct divisors give distinct quotients k:
//     sum_{m | L, m > M_max} 1/m <= sum_{k=1}^K k / L = K(K+1) / (2L) <= K(K+1) / X.
//   Therefore, initializing every acc[j] = ceil(Q * K * (K + 1) / X) (with Q = 2^50)
//   and sieving ONLY primes p <= M_max + 1 with upper-rounded increments ceil(Q / (p - 1))
//   guarantees acc[L] >= Q * S(L) for EVERY L in [X/2, X)!
//   Every L with acc[L] >= Q is then checked with exact __int128 arithmetic:
//     T(L) = sum_{m | L, m >= 4, m+1 prime} (L / m) >= L.
//
// Usage: ./cand_sieve_v2 X OUT_TXT OUT_STATS_TSV [K=100]
// Compile: g++ -O3 -march=native -std=c++17 cand_sieve_v2.cpp -o cand_sieve_v2

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using u32 = uint32_t;
using u64 = uint64_t;
using u128 = __uint128_t;

static u64 mulmod(u64 a, u64 b, u64 mod) {
    return (u64)((u128)a * b % mod);
}

static u64 powmod(u64 a, u64 e, u64 mod) {
    u64 r = 1;
    a %= mod;
    while (e) {
        if (e & 1) r = mulmod(r, a, mod);
        a = mulmod(a, a, mod);
        e >>= 1;
    }
    return r;
}

static bool is_prime_u64(u64 n) {
    if (n < 2) return false;
    static const u64 small[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    for (u64 p : small) {
        if (n == p) return true;
        if (n % p == 0) return false;
    }
    u64 d = n - 1;
    int s = 0;
    while ((d & 1) == 0) { d >>= 1; ++s; }
    static const u64 bases[] = {2, 325, 9375, 28178, 450775, 9780504, 1795265022};
    for (u64 a : bases) {
        if (a % n == 0) continue;
        u64 x = powmod(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool comp = true;
        for (int r = 1; r < s; ++r) {
            x = mulmod(x, x, n);
            if (x == n - 1) { comp = false; break; }
        }
        if (comp) return false;
    }
    return true;
}

static std::vector<u64> sieve_primes(u64 limit) {
    if (limit < 2) return {};
    u64 sq = (u64)std::sqrt((double)limit) + 2;
    std::vector<uint8_t> is_comp(sq + 1, 0);
    std::vector<u64> base_primes;
    for (u64 i = 2; i <= sq; ++i) {
        if (!is_comp[i]) {
            base_primes.push_back(i);
            for (u64 j = i * i; j <= sq; j += i) is_comp[j] = 1;
        }
    }
    std::vector<u64> primes;
    primes.reserve((size_t)(limit / std::max(1.0, std::log((double)limit) - 1.2)));
    const u64 SEG = 1ULL << 18;
    std::vector<uint8_t> seg(SEG);
    for (u64 low = 2; low <= limit; low += SEG) {
        u64 high = std::min(limit + 1, low + SEG);
        u64 len = high - low;
        std::fill(seg.begin(), seg.begin() + len, 0);
        for (u64 p : base_primes) {
            u64 start = std::max(p * p, ((low + p - 1) / p) * p);
            for (u64 j = start; j < high; j += p) seg[j - low] = 1;
        }
        for (u64 i = 0; i < len; ++i) {
            if (!seg[i]) primes.push_back(low + i);
        }
    }
    return primes;
}

static bool exact_check(u64 L, const std::vector<u64>& fac_primes,
                        int& pool_sz, double& S_val, u64& sum_moduli) {
    u64 tmp = L;
    std::vector<std::pair<u64, int>> fac;
    for (u64 p : fac_primes) {
        if (p * p > tmp) break;
        if (tmp % p == 0) {
            int e = 0;
            while (tmp % p == 0) { tmp /= p; ++e; }
            fac.push_back({p, e});
        }
    }
    if (tmp > 1) fac.push_back({tmp, 1});

    std::vector<u64> divs = {1};
    for (auto [p, e] : fac) {
        size_t sz = divs.size();
        u64 pw = 1;
        for (int k = 1; k <= e; ++k) {
            pw *= p;
            for (size_t i = 0; i < sz; ++i) divs.push_back(divs[i] * pw);
        }
    }

    u128 T = 0;
    pool_sz = 0;
    sum_moduli = 0;
    for (u64 d : divs) {
        if (d >= 4 && is_prime_u64(d + 1)) {
            T += L / d;
            ++pool_sz;
            sum_moduli += d;
        }
    }
    S_val = (double)T / (double)L;
    return T >= (u128)L;
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0] << " X OUT_TXT OUT_STATS_TSV [K=100]\n";
        return 2;
    }
    u64 X = std::stoull(argv[1]);
    if (X < 8 || (X % 2 != 0)) {
        std::cerr << "X must be even and >= 8\n";
        return 2;
    }
    std::string out_txt = argv[2];
    std::string out_tsv = argv[3];
    u64 K = (argc >= 5) ? std::stoull(argv[4]) : 100ULL;

    auto t0 = std::chrono::steady_clock::now();
    u64 L_lo = X / 2;
    u64 K_lo = (L_lo + 1) / 2;
    u64 K_hi = (X + 1) / 2;
    u64 K_len = K_hi - K_lo;

    u64 M_max = X / (K + 1);
    u64 sqX = (u64)std::sqrt((double)X) + 2;
    u64 prime_lim = std::max(M_max + 1, sqX);
    auto primes = sieve_primes(prime_lim);
    std::vector<u64> fac_primes;
    for (u64 p : primes) {
        if (p <= sqX) fac_primes.push_back(p);
        else break;
    }

    const u64 Q = 1ULL << 50;
    // Exact upper bound on sum_{m | L, m > M_max} Q / m:
    // ceil(Q * K * (K + 1) / X)
    u64 tail_init = (u64)(((u128)Q * (u128)K * (u128)(K + 1) + (u128)X - 1) / (u128)X);

    const u64 SEG_K = 1ULL << 20; // 1M even numbers = 8 MB acc array
    u64 num_segs = (K_len + SEG_K - 1) / SEG_K;

    struct SmallQ { u64 q; u64 add; };
    std::vector<SmallQ> small_qs;
    struct LargeHit { u64 k; u32 q; };
    std::vector<std::vector<LargeHit>> buckets(num_segs);

    for (u64 p : primes) {
        if (p < 5) continue;
        u64 m = p - 1;
        if (m > M_max) break;
        u64 q = m / 2;
        u64 add = (Q + m - 1) / m;
        if (q <= SEG_K) {
            small_qs.push_back({q, add});
        } else {
            u64 k_first = ((K_lo + q - 1) / q) * q;
            if (k_first < K_hi) {
                u64 sidx = (k_first - K_lo) / SEG_K;
                buckets[sidx].push_back({k_first, (u32)q});
            }
        }
    }
    // Free primes vector to minimize peak RSS
    std::vector<u64>().swap(primes);

    std::vector<u64> acc(SEG_K);
    struct Row { u64 L; int pool; double S; u64 sum_mod; };
    std::vector<Row> rows;
    u64 raw_hits = 0;

    for (u64 s = 0; s < num_segs; ++s) {
        u64 k0 = K_lo + s * SEG_K;
        u64 k1 = std::min(K_hi, k0 + SEG_K);
        u64 len = k1 - k0;
        std::fill(acc.begin(), acc.begin() + len, tail_init);

        for (const auto& sq_item : small_qs) {
            u64 q = sq_item.q;
            u64 add = sq_item.add;
            u64 rem = k0 % q;
            u64 off = (rem == 0) ? 0 : (q - rem);
            for (u64 j = off; j < len; j += q) {
                acc[j] += add;
            }
        }
        for (const auto& lh : buckets[s]) {
            u64 m = 2ULL * lh.q;
            u64 add = (Q + m - 1) / m;
            acc[lh.k - k0] += add;
            u64 k_next = lh.k + (u64)lh.q;
            if (k_next < K_hi) {
                u64 ns = (k_next - K_lo) / SEG_K;
                buckets[ns].push_back({k_next, lh.q});
            }
        }
        std::vector<LargeHit>().swap(buckets[s]);

        for (u64 j = 0; j < len; ++j) {
            if (acc[j] >= Q) {
                ++raw_hits;
                u64 L = 2 * (k0 + j);
                int psz = 0;
                double sval = 0.0;
                u64 smod = 0;
                if (exact_check(L, fac_primes, psz, sval, smod)) {
                    rows.push_back({L, psz, sval, smod});
                }
            }
        }
    }

    double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::ofstream ftxt(out_txt);
    std::ofstream ftsv(out_tsv);
    ftsv << "L\tpool\tS\tsum_moduli\n";
    double max_S = 0.0;
    u64 max_L = 0;
    for (const auto& r : rows) {
        ftxt << r.L << "\n";
        char buf[128];
        std::snprintf(buf, sizeof(buf), "%llu\t%d\t%.6f\t%llu\n",
                      (unsigned long long)r.L, r.pool, r.S, (unsigned long long)r.sum_mod);
        ftsv << buf;
        if (r.S > max_S) { max_S = r.S; max_L = r.L; }
    }
    ftxt.close();
    ftsv.close();

    std::printf("SIEVE_V2 X=%llu K=%llu M_max=%llu tail=%.6e: %zu candidates in [%llu, %llu) (raw_hits=%llu, max_S=%.6f at L=%llu) %.2fs\n",
                (unsigned long long)X, (unsigned long long)K, (unsigned long long)M_max,
                (double)tail_init / (double)Q,
                rows.size(), (unsigned long long)(X / 2), (unsigned long long)X,
                (unsigned long long)raw_hits, max_S, (unsigned long long)max_L, dt);
    return 0;
}
