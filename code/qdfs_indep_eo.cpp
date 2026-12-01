// Independent Engine 2 (C++17) for dual-engine cross-verification up to 10^9.
//
// Deliberately completely different implementation from qdfs.cpp:
//   - Direct stride-g slice summing (NO divisor folding)
//   - NO slack lookahead / NO skip pruning
//   - Dual-multiplier even/odd infeasibility check: for any non-negative integers (a, b),
//     every covering must satisfy:
//       a * T_E + b * T_O <= sum_h S_h * max(a * e_h, b * o_h).
//     We test (a, b) in {(1,0), (0,1), (1,1)} union {(o_g, e_g)} in exact __int128!
//     (Self-evident 1-line inequality: each modulus j goes to even or odd, never both.)
//
// Usage: ./qdfs_indep_eo MODE NODE_LIMIT {first|stab} L [L ...]
// Compile: g++ -O3 -std=c++17 qdfs_indep_eo.cpp -o qdfs_indep_eo

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

using i64 = int64_t;
using i128 = __int128_t;

static i64 gcd_u(i64 a, i64 b) {
    while (b) { i64 t = a % b; a = b; b = t; }
    return a;
}

static bool prime_trial(i64 n) {
    if (n < 2) return false;
    if (n % 2 == 0) return n == 2;
    for (i64 d = 3; d * d <= n; d += 2) if (n % d == 0) return false;
    return true;
}

static std::vector<i64> make_pool(i64 L, const std::string& mode) {
    std::vector<i64> p;
    for (i64 d = 1; d * d <= L; ++d) {
        if (L % d == 0) {
            auto chk = [&](i64 x) {
                if (mode == "direct" && x >= 4 && prime_trial(x + 1)) p.push_back(x);
                else if (mode == "direct3" && x >= 2 && prime_trial(x + 1)) p.push_back(x);
                else if (mode == "Q" && x >= 3 && prime_trial(2 * x + 1)) p.push_back(x);
            };
            chk(d);
            if (d * d != L) chk(L / d);
        }
    }
    std::sort(p.begin(), p.end());
    return p;
}

struct DualSolver {
    i64 L;
    std::vector<i64> M;
    bool all_even;
    bool use_stab;
    i64 node_limit;
    i64 nodes = 0;

    struct Grp {
        i64 g;
        i128 S;
        int mx, me, mo;
    };

    bool dual_eo_ok(const std::vector<Grp>& grps, i128 T_E, i128 T_O) const {
        auto check_ab = [&](i128 a, i128 b) -> bool {
            i128 lhs = a * T_E + b * T_O;
            i128 rhs = 0;
            for (const auto& h : grps) {
                i128 ve = a * (i128)h.me;
                i128 vo = b * (i128)h.mo;
                rhs += h.S * (ve > vo ? ve : vo);
            }
            return lhs <= rhs;
        };
        if (!check_ab(1, 0)) return false;
        if (!check_ab(0, 1)) return false;
        if (!check_ab(1, 1)) return false;
        for (const auto& gr : grps) {
            if (gr.me > 0 && gr.mo > 0) {
                if (!check_ab((i128)gr.mo, (i128)gr.me)) return false;
            }
        }
        return true;
    }

    int dfs(int i, i64 D, const std::vector<uint8_t>& is_unc, i64 tot_D, bool first_used) {
        ++nodes;
        if (nodes > node_limit) return 2;
        if (tot_D == 0) return 1;
        if (i == (int)M.size()) return 0;

        i128 scale = (i128)(L / D);
        i128 tot_L = (i128)tot_D * scale;

        std::vector<Grp> grps;
        grps.reserve(64);
        for (int j = i; j < (int)M.size(); ++j) {
            i64 g = gcd_u(D, M[j]);
            i128 K = (i128)((L / D) * g / M[j]);
            bool found = false;
            for (auto& gr : grps) {
                if (gr.g == g) { gr.S += K; found = true; break; }
            }
            if (!found) grps.push_back({g, K, 0, 0, 0});
        }

        i64 g_i = gcd_u(D, M[i]);
        std::vector<int> cnt_gi((size_t)g_i, 0);
        i128 simple_bound = 0;
        const uint8_t* ptr = is_unc.data();
        bool do_eo = all_even && (D % 2 == 0);

        std::vector<int> tmp_cnt;
        for (auto& gr : grps) {
            i64 g = gr.g;
            tmp_cnt.assign((size_t)g, 0);
            int* dst = tmp_cnt.data();
            // Unit-stride sequential sum over blocks of length g (no divisor folding, no %)
            for (i64 base = 0; base < D; base += g) {
                const uint8_t* src = ptr + base;
                for (i64 r = 0; r < g; ++r) dst[r] += src[r];
            }
            if (g == g_i) {
                for (i64 r = 0; r < g; ++r) cnt_gi[(size_t)r] = dst[r];
            }
            int mx = 0, me = 0, mo = 0;
            if (do_eo) {
                for (i64 r = 0; r < g; r += 2) {
                    if (dst[r] > me) me = dst[r];
                    if (dst[r + 1] > mo) mo = dst[r + 1];
                }
                mx = (me > mo) ? me : mo;
            } else {
                for (i64 r = 0; r < g; ++r) {
                    if (dst[r] > mx) mx = dst[r];
                }
            }
            gr.mx = mx; gr.me = me; gr.mo = mo;
            simple_bound += gr.S * (i128)mx;
        }
        if (simple_bound < tot_L) return 0;

        if (do_eo) {
            i64 te = 0, to = 0;
            for (i64 u = 0; u < D; u += 2) {
                te += ptr[u];
                to += ptr[u + 1];
            }
            if (!dual_eo_ok(grps, (i128)te * scale, (i128)to * scale)) return 0;
        }

        i64 m = M[i];
        i64 r_lim = use_stab ? g_i : m;
        std::vector<std::pair<int, i64>> cands;
        cands.reserve((size_t)r_lim);
        for (i64 r = 0; r < r_lim; ++r) {
            if (!use_stab && first_used && r != 0) continue;
            int c = cnt_gi[(size_t)(r % g_i)];
            if (c > 0) cands.push_back({-c, r});
        }
        std::stable_sort(cands.begin(), cands.end());

        i64 f = m / g_i;
        i64 D_next = D * f;
        for (auto [neg_c, r] : cands) {
            std::vector<uint8_t> nxt((size_t)D_next);
            for (i64 t = 0; t < f; ++t) {
                std::copy(is_unc.begin(), is_unc.end(), nxt.begin() + (size_t)(t * D));
            }
            i64 tot_next = tot_D * f;
            for (i64 x = r; x < D_next; x += m) {
                if (nxt[(size_t)x]) { nxt[(size_t)x] = 0; --tot_next; }
            }
            int res = dfs(i + 1, D_next, nxt, tot_next, false);
            if (res != 0) return res;
        }
        return dfs(i + 1, D, is_unc, tot_D, first_used);
    }
};

int main(int argc, char** argv) {
    if (argc < 5) {
        std::cerr << "Usage: " << argv[0] << " MODE NODE_LIMIT {first|stab} L [L ...]\n";
        return 2;
    }
    std::string mode = argv[1];
    i64 limit = std::stoll(argv[2]);
    bool use_stab = (std::string(argv[3]) == "stab");
    for (int k = 4; k < argc; ++k) {
        i64 L = std::stoll(argv[k]);
        auto pool = make_pool(L, mode);
        bool all_even = true;
        for (i64 m : pool) if (m % 2 != 0) all_even = false;
        auto t0 = std::chrono::steady_clock::now();
        DualSolver s{L, pool, all_even, use_stab, limit, 0};
        std::vector<uint8_t> root(1, 1);
        int res = s.dfs(0, 1, root, 1, true);
        double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const char* vs = (res == 0) ? "NO_COVERING" : (res == 1) ? "COVERING" : "UNDECIDED_NODES";
        std::printf("INDEP_EO %s %lld pool=%zu %s %s nodes=%lld %.6fs\n",
                    mode.c_str(), (long long)L, pool.size(),
                    use_stab ? "stab" : "first", vs, (long long)s.nodes, dt);
        std::fflush(stdout);
    }
    return 0;
}
