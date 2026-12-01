# Erdős Problem #273: No Covering System with lcm < 10^10

## The problem

Erdős Problem #273 (Erdős–Graham, 1980; see
[erdosproblems.com/273](https://www.erdosproblems.com/273)) asks:

> Does there exist a covering system with **distinct** moduli, every modulus
> of the form p − 1 for a prime p ≥ 5?

A *covering system* is a finite set of residue classes a_i (mod m_i), with
distinct moduli m_i, whose union is all of ℤ. The problem is open: no such
covering system is known, and none is proved impossible in general.

If a covering system exists, its moduli all divide its least common multiple
L, and every modulus m | L satisfies m + 1 prime and m ≥ 4. This makes the
following finite check possible.

## The claim

**No covering system of this form has least common multiple L < 10^10.**
Equivalently: any such covering system, if one exists, has lcm ≥ 10^10.

Prior bounds: lcm ≥ 393,120 (Zeraoulia, 2026) and lcm ≥ 8·10^6
(veljjanoski, 2026). This package raises the bound to 10^10. The problem
itself remains **open** — no covering system was found, and impossibility
for arbitrary lcm is not claimed.

### How a finite check suffices (candidate windows)

Call L a **candidate** if

    S(L) := Σ_{m | L, m ≥ 4, m+1 prime} 1/m  ≥  1.

A covering system with lcm L can only exist if S(L) ≥ 1 (the densities of
its classes sum to at most S(L), and a covering needs density sum ≥ 1), so
only candidates need to be decided. By the *window argument* (used already
by veljjanoski): if a covering existed with lcm L₀ < X, then one would also
exist whose lcm is a multiple of L₀ lying in [X/2, X) and itself a
candidate. Hence it suffices to decide every candidate in the single window
[X/2, X):

| X | window decided | candidates | consequence |
|---|---|---|---|
| 2·10^9 | [10^9, 2·10^9) | 100,327 | no covering with lcm < 2·10^9 |
| 10^10 | [5·10^9, 10^10) | 502,872 | no covering with lcm < 10^10 |

(The intermediate range [2·10^9, 5·10^9) was deliberately not enumerated;
the second window alone excludes every lcm < 10^10.)

**Result: every candidate in both windows was decided NO_COVERING by two
independent engines.** For each candidate L, "NO_COVERING" means: there is
no choice of one residue class modulo each of a subfamily of
pool(L) = {m : m | L, m ≥ 4, m+1 prime} whose union is all of ℤ_L.

## Method

1. **Candidate sieve** (`code/cand_sieve.cpp`, `code/cand_sieve_v2.cpp`).
   All candidates in a window are enumerated by a sieve with a proven
   zero-false-negative guarantee. Each window's list was generated twice
   with different parameters (K=200 vs K=100 for the 10^10 window; K=200 vs
   K=50 for the 2·10^9 window) and the outputs are byte-identical, so the
   candidate set does not depend on sieve parameters.
   - `data/cand_1e10.txt`: 502,872 candidates, min 5,000,002,560,
     max 9,999,990,000, sha256
     `3cb121f43204dff731ed3899fdfaeb274bd2fbca6dbf83936c1ab9423a3033c1`.
   - `data/cand_2e9.txt`: 100,327 candidates, min 1,000,006,560,
     max 1,999,998,000, sha256
     `fece29f0f31a8353120dfec6ea269fe34caa628fb1fa48dac5bf354e17964937`.

2. **Two independent exact engines.** Both perform an exhaustive DFS over
   residue choices on the *quotient torus*: at a search node where the
   placed moduli have lcm D | L, the uncovered set in ℤ_L is the exact
   pullback of the uncovered set in ℤ_D, and all counting is exact integer
   arithmetic (no floating point, no external LP solver). The engines were written
   independently and share no code:
   - **E1** (`code/qdfs.cpp`, engine name `qdfs_cpp_stab_eo`): quotient-torus
     DFS with exact translation-stabilizer symmetry reduction and an
     even/odd 2-bin bound plus slack lookahead.
   - **E2** (`code/qdfs_indep_eo.cpp`, engine name `qdfs_indep_eo_stab`):
     an independently written implementation of the same mathematical
     reduction. The two hardest candidates were decided by a split variant
     (`code/qdfs_indep_eo_split.cpp`, engine `qdfs_indep_eo_stab_split`),
     which differs from E2 only by a forced-prefix/chunk-enumeration
     mechanism for restart resilience; its equivalence to the unsplit
     engine (identical verdicts and an exact node-count identity) was
     validated on 38 cases including covering cases
     (`code/validate_split.py`).

3. **Batch runner** (`code/run_qdfs_chunked.py`) drives the engines over
   candidate shards and appends one TSV row per candidate
   (L, engine, verdict, nodes, wall time), fsync'd per batch.

4. **Audit** (`code/audit_1e10.sh`, `code/audit_window.py`) re-reads the
   candidate list and all verdict files and checks: the shard partition is
   exact; the sieve cross-check files are byte-identical; each engine
   judged exactly the candidate set (no missing, no extra, no conflicting
   verdicts); and every verdict is NO_COVERING.

### Audit result (re-run 2026-12-01 for this package; see `AUDIT-OUTPUT.txt`)

```
candidates: 502872 (distinct 502872) sha256=3cb121f4...a3033c1
E1 judged=502872 missing=0 extra=0 conflicts=0 verdicts={'NO_COVERING': 502872}
   total_nodes=12373702 max_nodes=2548883 @L=8821612800
E2 judged=502872 missing=0 extra=0 conflicts=0 verdicts={'NO_COVERING': 502872}
   total_nodes=26658693 max_nodes=6390673 @L=8821612800
AUDIT PASS (exit 0)
```

The hardest candidate for both engines was L = 8,821,612,800; the second
hardest was L = 8,454,045,600 (E2 split: 964/964 leaves, 4,908,325 nodes,
4,997.3 s). See `data/split_8821612800_summary.txt`.

## How to reproduce

**Repository encoding (GitHub copy only):** the large files under
`data/` are stored in this repository as gzip + base64 text
(`<name>.gz.b64`; see `DATA-ENCODING.md`). Decode them first — the
commands below use the original file names:

```bash
for f in data/*.gz.b64; do base64 -d "$f" | gunzip > "${f%.gz.b64}"; done
```

After decoding, the SHA-256 of every file listed in `MANIFEST.sha256`
matches its entry there.

Requirements: a C++17 compiler (g++), Python 3.

**Step 1 — audit either window directly (self-contained).** From the
repository root, after decoding:

```bash
python3 code/audit_window.py data/cand_1e10.txt \
  --e1 data/exact1e10_e1_s0.tsv data/exact1e10_e1_s1.tsv \
  --e2 data/exact1e10_e2_s0.tsv data/exact1e10_e2_s1.tsv \
       data/exact1e10_e2_hard.tsv data/exact1e10_e2_hard2.tsv
python3 code/audit_window.py data/cand_2e9.txt \
  --e1 data/exact2e9_e1_s0.tsv data/exact2e9_e1_s1.tsv \
  --e2 data/exact2e9_e2_s0.tsv data/exact2e9_e2_s1.tsv
# both expected: "AUDIT PASS", exit code 0
```

**Step 2 — full audit script and engines (working layout).** The
remaining scripts resolve paths relative to themselves and expect the
code files and a `data/` directory side by side:

```bash
mkdir work && cp code/* work/ && cp -r data work/ && cd work

bash audit_1e10.sh     # full audit of the 10^10 window
                       # NOTE: its sieve byte-comparison step needs three
                       # files not shipped in this package
                       # (data/cand_1e10_K100.txt, data/cand_1e10_stats.tsv,
                       #  data/cand_1e10_K100_stats.tsv) and stops there;
                       # the shard-partition check before it prints OK, and
                       # Step 1 above is the self-contained core audit.

# Build the engines
g++ -O3 -march=native -std=c++17 qdfs.cpp           -o qdfs
g++ -O3               -std=c++17 qdfs_indep_eo.cpp  -o qdfs_indep_eo
g++ -O3               -std=c++17 qdfs_indep_eo_split.cpp -o qdfs_indep_eo_split
g++ -O3 -march=native -std=c++17 cand_sieve.cpp     -o cand_sieve
g++ -O3 -march=native -std=c++17 cand_sieve_v2.cpp  -o cand_sieve_v2

# Re-decide a single candidate from scratch (example)
./qdfs direct 50000000 100000 stab eo 8821612800   # E1 (slow: ~2.5M nodes)
python3 run_split.py 8821612800 --log split.log --k0 6 --kref 2 --timeout 300 --workers 2
```

Recorded compute (sum of per-case wall times in the verdict files; the
runs were executed on a shared ~1.5-CPU VM with several restarts, so
elapsed calendar time was longer):

| window | engine | candidates | total nodes | summed wall time |
|---|---|---|---|---|
| [10^9, 2·10^9) | E1 | 100,327 | 919,254 | ≈ 340 s |
| [10^9, 2·10^9) | E2 | 100,327 | 1,774,655 | ≈ 1,665 s |
| [5·10^9, 10^10) | E1 | 502,872 | 12,373,702 | ≈ 6,177 s |
| [5·10^9, 10^10) | E2 | 502,872 | 26,658,693 | ≈ 31,054 s (incl. both hard cases) |

Note: the wall times are sums of the verdict files' `wall_s` column. For
the hardest candidate (L = 8,821,612,800), E2's recorded 2,900.1 s covers
only the final resumed segment, so the true cumulative compute for that
row is larger than the sum shown.

## Data file inventory (`data/`)

| file | contents |
|---|---|
| `cand_2e9.txt` | candidate list, window [10^9, 2·10^9) (100,327 values) |
| `exact2e9_e1_s0.tsv`, `exact2e9_e1_s1.tsv` | E1 verdicts, 2·10^9 window, shards 0/1 (50,164 + 50,163 rows) |
| `exact2e9_e2_s0.tsv`, `exact2e9_e2_s1.tsv` | E2 verdicts, 2·10^9 window, shards 0/1 |
| `cand_1e10.txt` | candidate list, window [5·10^9, 10^10) (502,872 values) |
| `cand_1e10_s0.txt`, `cand_1e10_s1.txt` | candidate shards (partition of `cand_1e10.txt`) |
| `cand_1e10_s1_e2.txt` | E2's shard-1 list (= shard 1 minus the two hard cases) |
| `cand_1e10_hard.txt`, `cand_1e10_hard2.txt` | the two hard cases: 8454045600, 8821612800 |
| `exact1e10_e1_s0.tsv`, `exact1e10_e1_s1.tsv` | E1 verdicts, 10^10 window (251,436 rows each) |
| `exact1e10_e2_s0.tsv`, `exact1e10_e2_s1.tsv` | E2 verdicts, 10^10 window (251,436 + 251,434 rows) |
| `exact1e10_e2_hard.tsv` | E2 split verdict for L = 8,454,045,600 |
| `exact1e10_e2_hard2.tsv` | E2 split verdict for L = 8,821,612,800 |
| `split_8821612800_summary.txt` | summary of the split run for the hardest case |

Verdict TSV columns: `L, engine, verdict, nodes, wall_s, note`.

### Files not duplicated in this package

The following large working files exist in the original workspace and are
identified here by hash so they can be fetched/verified on request:

| file | size | sha256 | note |
|---|---|---|---|
| `cand_1e10_K100.txt` | 5,531,592 B | `3cb121f4...a3033c1` | byte-identical to `cand_1e10.txt` (sieve K=100 regeneration) |
| `cand_1e10_stats.tsv` | 17,573,909 B | `8be778db...dada` | per-candidate sieve statistics |
| `cand_1e10_K100_stats.tsv` | 17,573,909 B | `8be778db...dada` | byte-identical to `cand_1e10_stats.tsv` |
| `cand_2e9_K50.txt` | 1,103,597 B | `fece29f0...4937` | byte-identical to `cand_2e9.txt` (sieve K=50 regeneration) |
| `cand_2e9_stats.tsv` / `cand_2e9_K50_stats.tsv` | 3,445,960 B each | `55eb4ebb...5de` | per-candidate sieve statistics |
| `cand_2e9_s0.txt` | 551,804 B | `e8460d26...d9b9` | candidate shard 0 of the [10^9, 2·10^9) window (partition of `cand_2e9.txt`) |
| `cand_2e9_s1.txt` | 551,793 B | `c518f684...3d07` | candidate shard 1 of the [10^9, 2·10^9) window (partition of `cand_2e9.txt`) |
| `data/split/8821612800.log` | 958,362 B | — | full split-runner log; summary shipped instead |
| `data/split/8454045600.log` | 54,937 B | — | full split-runner log; DONE line quoted in the summary |

## Independent cross-check

`verification/INDEPENDENT-SAT-CROSSCHECK.md` reports a cross-check by a
third, independently written checker: a flat SAT encoding (CaDiCaL) built
from the problem specification only, sharing no code and no search
framework with E1/E2. It agreed with the production verdicts on **every**
case it could decide: brute-force agreement on 11/11 small cases, a
verified covering at L = 360 under the checker's direct3 relaxation
(positive control; direct3 extends the pool to p ≥ 3 — under the
problem's p ≥ 5 pool both engines report NO_COVERING at L = 360), and NO_COVERING up to
L = 720 (density-strengthened encoding). It could **not** scale to the
window — the flat encoding of even the cheapest sampled window candidate
needs ≳ 4·10^11 literals — so the window-scale result itself is *not*
independently confirmed by that method. No disagreement with the
production result was found anywhere.

## Caveats (read before citing)

1. **This is a computer-assisted proof, not a formal verification.** The
   verdicts rest on the exhaustiveness of the engines' search, not on
   independently checkable proof certificates. The engines do not emit
   certificates.
2. **The two engines share a mathematical framework.** E1 and E2 are
   independent implementations, but both use the quotient-torus reduction
   with translation stabilization and exact counting bounds. A conceptual
   error in that shared framework would *not* be caught by the dual-engine
   agreement. Mitigations on record: the SAT cross-check reproduces the
   classical Selfridge covering at L = 360 (under its direct3
   relaxation), and both engines reproduce the previously published windows;
   the split engine was validated against the unsplit engine with an exact
   node-count identity; and the framework-free SAT cross-check above
   agrees on all small cases it can decide.
3. **Candidate completeness** rests on the sieve's zero-false-negative
   argument plus the byte-identical regeneration at a second parameter
   value, and on the window argument stated above.
4. Erdős #273 itself is **not solved** by this work: no covering system
   was found, and lcm ≥ 10^10 is a lower bound only.

## Provenance

Computation performed 2026-11-30 – 2026-12-01 (round 3 of an ongoing
attempt; rounds 1–2 established lcm ≥ 10^9). Audit re-run and package
assembled 2026-12-01; see `BUILD-NOTES.md` and `AUDIT-OUTPUT.txt`.
File integrity: `MANIFEST.sha256`.
