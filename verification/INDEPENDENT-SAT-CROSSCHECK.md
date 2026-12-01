# Erdős #273 Round 3 — Independent SAT Cross-Check

**Scope.** Independent verification of the round-3 claim "every candidate L in
[5·10⁹, 10¹⁰) is NO_COVERING, hence lcm ≥ 10¹⁰" using a method that shares no
code and no search framework with the production engines (E1/E2 quotient-torus
DFS in `claude-r3/`).

**Method.** A SAT checker written from the problem specification only
(BRIEF-CHECKER.md: distinct moduli, each m = p−1 for a prime p ≥ 5; per candidate L,
pool(L) = {m | L : m ≥ 4, m+1 prime}; question = does a subset of pool(L) with
one residue class per chosen modulus cover Z_L?). The checker was written by
Antigravity (Gemini) under a brief that restricted it to this directory; it did
not read any production engine code. I (coordinator) reviewed the encoding
against the spec line by line.

- `satcheck.py` — one-hot variables x[m][a] ("class a mod m used"), at-most-one
  per modulus (Sinz sequential counter / pairwise), one covering clause per
  point t ∈ Z_L: ∨_{m∈pool} x[m][t mod m]. Solved by CaDiCaL 3.1.0. Any SAT
  answer is decoded and re-verified by direct enumeration over Z_L before
  being accepted (exit 3 on mismatch).
- `--strengthen` adds only *implied* counting constraints, compiled to CNF:
  global density Σ_m (L/m)·u_m ≥ L, and subcube densities for divisors d | L,
  d ≤ `--subcube-max`: Σ_m (L/lcm(m,d))·z[m][c mod gcd(m,d)] ≥ L/d for every
  residue c mod d. (Both are counting consequences of the point clauses.)
- `brute.py` — exhaustive ∏(m+1) enumeration with bitset coverage, for tiny L.
- `verify_cover.py` — standalone covering verifier.

## Validation (all run before any new-window use)

1. **Brute-force agreement — PASS, 11/11 cases**, plain and strengthened
   encodings identical: std L ∈ {24, 36, 48, 60, 72, 96, 120} and direct3
   L ∈ {12, 24, 36, 60} all NO_COVERING by both methods (L=120 std required
   raising brute's cap: ∏(m+1) = 388,042,655, exhausted, NO_COVERING).
   Note direct3 L=60 has S = 69/60 = 1.15 ≥ 1, so this is a nontrivial negative.
2. **Positive (SAT) direction — PASS.** `satcheck 360 direct3` returns
   COVERING; three different valid coverings were produced across runs, each
   confirmed by `verify_cover.py` (ok: true) and by the checker's internal
   direct enumeration. (One agrees with the classical Selfridge system stored
   in round-1 records up to residue choices.)
3. **Density tier — PASS.** L=720 std (S = 0.844 < 1): plain encoding timed
   out (15 s probe); strengthened encoding returns NO_COVERING in 0.45 s.
4. **First nontrivial std case — NOT DECIDED.** L=55,440 std (S = 1.0437,
   pool 43; the smallest L with S ≥ 1; known NO_COVERING from veljjanoski's
   DFS, both production engines, and qdfs_thr) resisted every configuration:
   - plain: TIMEOUT at 1,200 s (vars 212,594, clauses 374,226) — twice
     (14m20s and 1,200 s runs);
   - strengthened, subcube d ≤ 60: TIMEOUT at 600 s (vars 448,124,
     clauses 4,930,828);
   - strengthened, subcube d ≤ 240: TIMEOUT at 900 s (vars 1,398,668,
     clauses 13,328,210).
   Flat CDCL cannot reproduce the quotient-torus counting argument at this
   size within the budget. This is a solver-scaling limit, not a disagreement:
   no run ever produced a covering or a contradictory verdict.

## New window [5·10⁹, 10¹⁰) — sample attempted, encoding-infeasible

Sample recorded in `sample_1e10.json` (seed 27310): the two mandated
candidates L=8,821,612,800 and L=8,454,045,600 plus 30 random candidates from
`claude-r3/data/cand_1e10.txt` (502,872 candidates). Exact encoding dimensions
were computed for all 32 (`sample_encoding_dims.json`):

| L | pool | one-hot x vars (Σ pool m) | point clauses | point literals |
|---|---|---|---|---|
| 8,821,612,800 (mandated) | 615 | 6,140,979,698 | 8,821,612,800 | 5.43·10¹² |
| 8,454,045,600 (mandated) | 607 | 15,109,529,998 | 8,454,045,600 | 5.13·10¹² |
| 6,819,780,240 (cheapest of the 30 random) | 60 | 2,106,237,310 | 6,819,780,240 | 4.09·10¹¹ |

Every sample member needs ≥ 4.09·10¹¹ point literals and ≥ 1.55·10⁹ one-hot variables — five-plus
orders of magnitude beyond the largest instance this checker even generated
(1.3·10⁷ clauses), which itself did not solve. CNF generation alone is
infeasible; **no new-window candidate was run**. The same applies to the
audited [10⁹, 2·10⁹) window (representative L=1,000,006,560: pool 116,
1.16·10¹¹ point literals), so no window-scale validation case could be
included; validation rests on the tiers above.

## Conclusions

- **Agreement: complete, everywhere the independent checker terminated.**
  It reproduces NO_COVERING on all decidable known negatives (including the
  S ≥ 1 case direct3 L=60, confirmed two independent ways) and finds/verifies
  a covering exactly where one is known to exist (360 direct3). **No
  disagreement with the production result was found; nothing refutes it.**
- **Largest L independently confirmed:** NO_COVERING at L=720 (std, density
  tier) and L=60 (direct3, S ≥ 1, brute force + SAT); COVERING at L=360
  (direct3). The first S ≥ 1 std case, L=55,440, is beyond this method's
  reach within 4 machine-hours despite density strengthening.
- **The round-3 window result (lcm ≥ 10¹⁰) is therefore NOT independently
  confirmed at scale by this cross-check** — flat SAT tops out ~5 orders of
  magnitude below the window. An at-scale independent check would need a
  second exact method whose completeness does not rest on the quotient-torus
  reduction (e.g., independently written exact cover/ILP with verified
  certificates), which was outside this task's method and budget.

## Files
- `BRIEF-CHECKER.md` — the spec brief given to the checker author.
- `satcheck.py`, `brute.py`, `verify_cover.py` — the independent checker.
- `sample_1e10.json` — recorded sample (seed 27310).
- `sample_encoding_dims.json` — per-candidate encoding dimensions.
- `baseline_55440.log`, `strength240_55440.log` — run logs (JSON lines).

(The files listed in this section are the cross-check's working files;
they remain in the author's working archive and are not shipped in this
package. This report is the shipped record of the cross-check.)

Compute used: within the 4 machine-hour cap (checker authoring ≈ 36 min;
solver runs ≈ 46 min wall, plus analysis).
