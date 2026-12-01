#!/bin/bash
# Final audit for the lcm >= 1e10 claim (window [5e9, 1e10)). Exit 0 iff PASS.
cd "$(dirname "$0")"
python3 - <<'PY' || exit 1
r=lambda p:[int(x) for x in open('data/'+p).read().split()]
C=r('cand_1e10.txt');s0=r('cand_1e10_s0.txt');s1=r('cand_1e10_s1.txt');e2=r('cand_1e10_s1_e2.txt');h=r('cand_1e10_hard.txt');h2=r('cand_1e10_hard2.txt')
ok = set(s0)|set(s1)==set(C) and not set(s0)&set(s1) and set(e2)|set(h)|set(h2)==set(s1) and len(e2)+2==len(s1)
print("shard partition:", "OK" if ok else "BAD"); raise SystemExit(0 if ok else 1)
PY
cmp data/cand_1e10.txt data/cand_1e10_K100.txt && cmp data/cand_1e10_stats.tsv data/cand_1e10_K100_stats.tsv && echo "sieve K=200 vs K=100: byte-identical" || exit 1
python3 audit_window.py data/cand_1e10.txt \
  --e1 data/exact1e10_e1_s0.tsv data/exact1e10_e1_s1.tsv \
  --e2 data/exact1e10_e2_s0.tsv data/exact1e10_e2_s1.tsv data/exact1e10_e2_hard.tsv data/exact1e10_e2_hard2.tsv
