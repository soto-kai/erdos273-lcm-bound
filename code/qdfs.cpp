// Quotient-Torus Exact DFS for Erdos #273 (C++17, exact integer arithmetic).
//
// Mathematical basis:
//   At any DFS node where placed moduli have lcm D (D | L), the uncovered set
//   in Z_L is the exact pullback of U_D subset Z_D.
//   For any unused modulus m | L with g = gcd(D, m):
//     cnt_L(m, a) = (L / lcm(D, m)) * c_D(g, a mod g),
//   where c_D(g, s) = |{u in U_D : u == s (mod g)}|.
//
// Symmetry modes (--sym):
//   nosym : no translation symmetry (matches indep_dfs32)
//   first : first placed modulus gets residue 0 (matches exact_hist / cover_dfs2)
//   stab  : exact translation stabilizer x -> x + t*D fixes all placed classes,
//           so next modulus m only needs r in [0, gcd(D, m)).
//
// Bound modes (--bound):
//   simple: exact sum-of-best-classes bound (identical to exact_hist/indep_dfs32)
//   eo    : simple + exact 2-bin even/odd LP bound (for all-even pools, __int128)
//           + exact slack lookahead (skip/residue pruning without recursing).
//
// Compile: g++ -O3 -march=native -std=c++17 qdfs.cpp -o qdfs

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

using i64 = int64_t;
using i128 = __int128_t;

static i64 gcd64(i64 a, i64 b) {
    while (b) { i64 t = a % b; a = b; b = t; }
    return a;
}

static bool is_prime64(i64 n) {
    if (n < 2) return false;
    if (n % 2 == 0) return n == 2;
    if (n % 3 == 0) return n == 3;
    for (i64 d = 5; d * d <= n; d += 6) {
        if (n % d == 0 || n % (d + 2) == 0) return false;
    }
    return true;
}

static std::vector<i64> get_pool(i64 L, const std::string& mode) {
    std::vector<i64> divs;
    for (i64 d = 1; d * d <= L; ++d) {
        if (L % d == 0) {
            divs.push_back(d);
            if (d * d != L) divs.push_back(L / d);
        }
    }
    std::sort(divs.begin(), divs.end());
    std::vector<i64> pool;
    for (i64 d : divs) {
        if (mode == "direct") {
            if (d >= 4 && is_prime64(d + 1)) pool.push_back(d);
        } else if (mode == "direct3") {
            if (d >= 2 && is_prime64(d + 1)) pool.push_back(d);
        } else if (mode == "Q") {
            if (d >= 3 && is_prime64(2 * d + 1)) pool.push_back(d);
        } else if (mode == "Q2") {
            if (d >= 2 && is_prime64(2 * d + 1)) pool.push_back(d);
        } else {
            std::cerr << "Unknown mode: " << mode << "\n";
            std::exit(2);
        }
    }
    return pool;
}

enum SymMode { SYM_NOSYM = 0, SYM_FIRST = 1, SYM_STAB = 2 };
enum BoundMode { BND_SIMPLE = 0, BND_EO = 1 };

struct GroupInfo {
    int g;
    i64 S_g;          // sum_{j >= i, gcd(D, M[j]) == g} L / lcm(D, M[j])
    int parent_idx;   // index into groups of smallest multiple > g, or -1 for D
    int max_all;
    int max_even;
    int max_odd;
};

struct Solver {
    i64 L;
    std::vector<i64> M;
    int n;
    bool all_even;
    SymMode sym_mode;
    BoundMode bound_mode;
    i64 node_limit;
    double wall_limit;

    i64 nodes = 0;
    std::chrono::steady_clock::time_point t_start;
    std::vector<i64> chosen; // chosen[j] = residue or -1

    // Reusable per-depth scratch buffers to avoid allocations
    std::vector<std::vector<uint8_t>> unc_stack;
    std::vector<std::vector<int>> fold_bufs;

    Solver(i64 L_, const std::vector<i64>& pool_, SymMode sym_, BoundMode bnd_,
           i64 nlim_, double wlim_)
        : L(L_), M(pool_), n((int)pool_.size()), sym_mode(sym_), bound_mode(bnd_),
          node_limit(nlim_), wall_limit(wlim_), chosen(n, -1) {
        all_even = true;
        for (i64 m : M) if (m % 2 != 0) all_even = false;
        unc_stack.resize(n + 2);
        fold_bufs.resize(n + 2);
        t_start = std::chrono::steady_clock::now();
    }

    bool timed_out() const {
        if ((nodes & 4095) != 0) return false;
        double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_start).count();
        return dt >= wall_limit;
    }

    // Exact 2-bin (even/odd) LP feasibility test in __int128.
    // Returns true if feasible, false if provably infeasible.
    bool eo_lp_feasible(const std::vector<GroupInfo>& groups, i64 T_E, i64 T_O) const {
        if (T_E <= 0 && T_O <= 0) return true;
        struct Item {
            i64 E, O;
            int e, o;
        };
        std::vector<Item> both;
        both.reserve(groups.size());
        i64 rem_E = T_E;
        i64 rem_O = T_O;
        for (const auto& gr : groups) {
            i64 E = gr.S_g * (i64)gr.max_even;
            i64 O = gr.S_g * (i64)gr.max_odd;
            if (E == 0 && O == 0) continue;
            if (O == 0) { rem_E -= E; continue; }
            if (E == 0) { rem_O -= O; continue; }
            both.push_back({E, O, gr.max_even, gr.max_odd});
        }
        if (rem_E <= 0) {
            i64 sumO = 0;
            for (const auto& it : both) sumO += it.O;
            return sumO >= rem_O;
        }
        if (rem_O <= 0) {
            i64 sumE = 0;
            for (const auto& it : both) sumE += it.E;
            return sumE >= rem_E;
        }
        // Sort decreasing by e/o (exact cross-multiplication)
        std::sort(both.begin(), both.end(), [](const Item& a, const Item& b) {
            return (i64)a.e * b.o > (i64)b.e * a.o;
        });
        size_t k = 0;
        while (k < both.size() && both[k].E < rem_E) {
            rem_E -= both[k].E;
            ++k;
        }
        if (k == both.size()) return false; // even sum of all E < T_E
        // Pivot item k covers remaining rem_E in (0, both[k].E]
        i64 O_rest = 0;
        for (size_t j = k + 1; j < both.size(); ++j) O_rest += both[j].O;
        // Need: (both[k].E - rem_E) * both[k].O + O_rest * both[k].E >= rem_O * both[k].E
        i128 lhs = (i128)(both[k].E - rem_E) * (i128)both[k].O + (i128)O_rest * (i128)both[k].E;
        i128 rhs = (i128)rem_O * (i128)both[k].E;
        return lhs >= rhs;
    }

    // Returns: 0 = NO_COVERING, 1 = COVERING, 2 = UNDECIDED_NODES, 3 = UNDECIDED_WALL
    int dfs(int i, i64 D, const uint8_t* unc, i64 tot_D, bool first_used) {
        ++nodes;
        if (nodes > node_limit) return 2;
        if (timed_out()) return 3;
        if (tot_D == 0) return 1;
        if (i == n) return 0;

        i64 scale = L / D;
        i64 tot_L = tot_D * scale;

        // Collect distinct g = gcd(D, M[j]) for j >= i, along with S_g = sum L/lcm(D, M[j])
        // Since n <= 200, simple sorted vector is very fast.
        std::vector<GroupInfo> groups;
        groups.reserve(std::min(n - i, 128));
        int gi_of_i = -1;
        int g_i = (int)gcd64(D, M[i]);
        i64 K_i = (L / D) * g_i / M[i]; // == L / lcm(D, M[i])

        for (int j = i; j < n; ++j) {
            int g = (int)gcd64(D, M[j]);
            i64 K = (L / D) * g / M[j];
            bool found = false;
            for (auto& gr : groups) {
                if (gr.g == g) {
                    gr.S_g += K;
                    found = true;
                    break;
                }
            }
            if (!found) {
                groups.push_back({g, K, -1, 0, 0, 0});
            }
        }
        // Sort groups descending by g so top-down divisor folding always finds smaller multiples
        std::sort(groups.begin(), groups.end(), [](const GroupInfo& a, const GroupInfo& b) {
            return a.g > b.g;
        });

        // For each group, find smallest already-available multiple > g (or D if none)
        // Store counts for each group in a flat buffer
        size_t total_counts = 0;
        std::vector<size_t> g_off(groups.size());
        for (size_t idx = 0; idx < groups.size(); ++idx) {
            g_off[idx] = total_counts;
            total_counts += (size_t)groups[idx].g;
            if (groups[idx].g == g_i) gi_of_i = (int)idx;
            int best_p = -1;
            int best_pg = (int)D;
            for (size_t p = 0; p < idx; ++p) {
                if (groups[p].g % groups[idx].g == 0 && groups[p].g < best_pg) {
                    best_pg = groups[p].g;
                    best_p = (int)p;
                }
            }
            groups[idx].parent_idx = best_p;
        }

        std::vector<int>& counts = fold_bufs[i];
        counts.assign(total_counts, 0);

        i64 simple_bound = 0;
        bool use_eo = (bound_mode == BND_EO && all_even && (D % 2 == 0));

        for (size_t idx = 0; idx < groups.size(); ++idx) {
            int g = groups[idx].g;
            int* dst = counts.data() + g_off[idx];
            int p = groups[idx].parent_idx;
            if (p < 0) {
                if (g == (int)D) {
                    for (int u = 0; u < g; ++u) dst[u] = unc[u];
                } else {
                    for (int base = 0; base < (int)D; base += g) {
                        const uint8_t* src = unc + base;
                        for (int r = 0; r < g; ++r) dst[r] += src[r];
                    }
                }
            } else {
                int pg = groups[p].g;
                const int* src_base = counts.data() + g_off[p];
                for (int base = 0; base < pg; base += g) {
                    const int* src = src_base + base;
                    for (int r = 0; r < g; ++r) dst[r] += src[r];
                }
            }
            int mx = 0, mx_e = 0, mx_o = 0;
            if (use_eo) {
                // g is guaranteed even since D is even and all M[j] are even
                for (int r = 0; r < g; r += 2) {
                    if (dst[r] > mx_e) mx_e = dst[r];
                    if (dst[r + 1] > mx_o) mx_o = dst[r + 1];
                }
                mx = (mx_e > mx_o) ? mx_e : mx_o;
            } else {
                for (int r = 0; r < g; ++r) {
                    if (dst[r] > mx) mx = dst[r];
                }
            }
            groups[idx].max_all = mx;
            groups[idx].max_even = mx_e;
            groups[idx].max_odd = mx_o;
            simple_bound += groups[idx].S_g * (i64)mx;
        }

        if (simple_bound < tot_L) return 0;

        if (use_eo) {
            i64 tot_E_D = 0, tot_O_D = 0;
            for (int u = 0; u < (int)D; u += 2) {
                tot_E_D += unc[u];
                tot_O_D += unc[u + 1];
            }
            if (!eo_lp_feasible(groups, tot_E_D * scale, tot_O_D * scale)) {
                return 0;
            }
        }

        // Branch on modulus m = M[i]
        i64 m = M[i];
        const int* cnt_gi = counts.data() + g_off[gi_of_i];
        int max_ci = groups[gi_of_i].max_all;
        i64 b_i = K_i * (i64)max_ci;
        i64 slack = simple_bound - tot_L;

        // Build candidate residues for M[i]
        // In SYM_STAB, only r in [0, g_i) need to be tried!
        // In SYM_FIRST, if first_used only r=0, else r in [0, m).
        // In SYM_NOSYM, all r in [0, m).
        int r_limit = (sym_mode == SYM_STAB) ? g_i : (int)m;
        std::vector<std::pair<int, int>> cands; // (-cnt_D, r)
        cands.reserve(r_limit);
        for (int r = 0; r < r_limit; ++r) {
            if (sym_mode == SYM_FIRST && first_used && r != 0) continue;
            int c = cnt_gi[r % g_i];
            if (c == 0) continue;
            if (bound_mode == BND_EO) {
                // Exact slack lookahead: if placing r loses more than slack, prune immediately!
                i64 c_L = K_i * (i64)c;
                if (b_i - c_L > slack) continue;
            }
            cands.push_back({-c, r});
        }
        std::stable_sort(cands.begin(), cands.end());

        i64 f = m / g_i;
        i64 D_next = D * f;

        // Prepare next unc buffer
        std::vector<uint8_t>& next_unc = unc_stack[i + 1];

        for (const auto& pr : cands) {
            int r = pr.second;
            int c_g = -pr.first;
            // New tot in Z_{D_next}:
            // Tiling unc f times gives tot_D * f uncovered points;
            // removing x == r (mod m) removes exact count c_g!
            // Verify: each u in U_D with u == r (mod g_i) has EXACTLY 1 lift in [0, D_next)
            // satisfying x == r (mod m) (by CRT, since lcm(D, m) = D_next!).
            i64 tot_next = tot_D * f - c_g;

            next_unc.resize((size_t)D_next);
            for (i64 t = 0; t < f; ++t) {
                std::memcpy(next_unc.data() + t * D, unc, (size_t)D);
            }
            for (i64 x = r; x < D_next; x += m) {
                next_unc[(size_t)x] = 0;
            }

            chosen[i] = r;
            int res = dfs(i + 1, D_next, next_unc.data(), tot_next, false);
            if (res == 1) return 1;
            chosen[i] = -1;
            if (res == 2 || res == 3) return res;
        }

        // Skip modulus M[i]
        if (bound_mode == BND_EO && b_i > slack) {
            // Skipping M[i] drops simple_bound below tot_L -> provably infeasible
            return 0;
        }
        return dfs(i + 1, D, unc, tot_D, first_used);
    }

    // Independent verification over full Z_L if COVERING is returned
    bool verify_solution(const std::string& mode) const {
        std::vector<uint8_t> cov((size_t)L, 0);
        for (int j = 0; j < n; ++j) {
            if (chosen[j] >= 0) {
                i64 m = M[j];
                i64 a = chosen[j];
                if (mode == "direct" && !(m >= 4 && is_prime64(m + 1))) return false;
                if (mode == "direct3" && !(m >= 2 && is_prime64(m + 1))) return false;
                for (i64 x = a; x < L; x += m) cov[(size_t)x] = 1;
            }
        }
        for (i64 x = 0; x < L; ++x) if (!cov[(size_t)x]) return false;
        return true;
    }
};

int main(int argc, char** argv) {
    if (argc < 6) {
        std::cerr << "Usage: " << argv[0]
                  << " MODE NODE_LIMIT WALL_S {nosym|first|stab} {simple|eo} L [L ...]\n";
        return 2;
    }
    std::string mode = argv[1];
    i64 node_limit = std::stoll(argv[2]);
    double wall_limit = std::stod(argv[3]);
    std::string sym_s = argv[4];
    std::string bnd_s = argv[5];

    SymMode sym = SYM_STAB;
    if (sym_s == "nosym") sym = SYM_NOSYM;
    else if (sym_s == "first") sym = SYM_FIRST;
    else if (sym_s == "stab") sym = SYM_STAB;
    else { std::cerr << "Bad sym: " << sym_s << "\n"; return 2; }

    BoundMode bnd = BND_EO;
    if (bnd_s == "simple") bnd = BND_SIMPLE;
    else if (bnd_s == "eo") bnd = BND_EO;
    else { std::cerr << "Bad bound: " << bnd_s << "\n"; return 2; }

    for (int argi = 6; argi < argc; ++argi) {
        i64 L = std::stoll(argv[argi]);
        auto pool = get_pool(L, mode);
        auto t0 = std::chrono::steady_clock::now();
        Solver solver(L, pool, sym, bnd, node_limit, wall_limit);
        uint8_t root_unc[1] = {1};
        int res = solver.dfs(0, 1, root_unc, 1, true);
        double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const char* vstr = (res == 0) ? "NO_COVERING"
                         : (res == 1) ? "COVERING"
                         : (res == 2) ? "UNDECIDED_NODES"
                                      : "UNDECIDED_WALL";
        if (res == 1) {
            if (!solver.verify_solution(mode)) {
                std::cerr << "INTERNAL ERROR: invalid covering reported for L=" << L << "\n";
                return 3;
            }
        }
        std::printf("QDFS %s %lld pool=%zu %s %s %s nodes=%lld %.6fs",
                    mode.c_str(), (long long)L, pool.size(),
                    sym_s.c_str(), bnd_s.c_str(), vstr,
                    (long long)solver.nodes, dt);
        if (res == 1) {
            std::printf(" [");
            bool first = true;
            for (int j = 0; j < solver.n; ++j) {
                if (solver.chosen[j] >= 0) {
                    if (!first) std::printf(", ");
                    std::printf("(%lld, %lld)", (long long)solver.chosen[j], (long long)solver.M[j]);
                    first = false;
                }
            }
            std::printf("]");
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
