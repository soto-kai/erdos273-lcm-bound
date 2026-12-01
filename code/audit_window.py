"""Audit a window: candidate list vs. engine result TSVs.
Usage: audit_window.py CANDS --e1 a.tsv b.tsv --e2 c.tsv d.tsv
Checks per engine: set of judged L == candidate set exactly, every verdict NO_COVERING,
no L recorded twice with different verdicts. Prints totals / max nodes.  Exit 0 iff all pass."""
import sys, argparse, hashlib


def load(paths):
    rec = {}
    conflicts = 0
    eng = set()
    for p in paths:
        for ln in open(p):
            f = ln.rstrip("\n").split("\t")
            if not f or not f[0].isdigit():
                continue
            L, e, v, nodes = int(f[0]), f[1], f[2], int(f[3])
            eng.add(e)
            if L in rec and rec[L][0] != v:
                conflicts += 1
            rec[L] = (v, nodes)
    return rec, conflicts, eng


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cands")
    ap.add_argument("--e1", nargs="+", required=True)
    ap.add_argument("--e2", nargs="+", required=True)
    a = ap.parse_args()
    raw = open(a.cands, "rb").read()
    C = [int(x) for x in raw.split()]
    Cs = set(C)
    print(f"candidates: {len(C)} (distinct {len(Cs)}) sha256={hashlib.sha256(raw).hexdigest()}")
    ok = len(C) == len(Cs)
    for name, paths in (("E1", a.e1), ("E2", a.e2)):
        rec, conf, eng = load(paths)
        judged = set(rec)
        missing = Cs - judged
        extra = judged - Cs
        verd = {}
        for v, _ in rec.values():
            verd[v] = verd.get(v, 0) + 1
        mx = max(rec.items(), key=lambda kv: kv[1][1])
        tot = sum(n for _, n in rec.values())
        print(f"{name} engines={sorted(eng)} judged={len(judged)} missing={len(missing)} extra={len(extra)} "
              f"conflicts={conf} verdicts={verd} total_nodes={tot} max_nodes={mx[1][1]} @L={mx[0]}")
        ok &= (not missing and not extra and conf == 0 and verd == {"NO_COVERING": len(Cs)})
    print("AUDIT", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
