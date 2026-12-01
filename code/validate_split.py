"""Validate qdfs_indep_eo_split against the unmodified qdfs_indep_eo.

For each (mode, L) and each prefix depth K:
  * original verdict/nodes from ./qdfs_indep_eo MODE LIMIT stab L (unmodified engine)
  * enum at depth K, solve every chunk.
Checks
  (1) verdict: original NO_COVERING  <=>  enum NO_COVERING and all chunks NO_COVERING;
      original COVERING <=> enum COVERING or some chunk COVERING.
  (2) for NO_COVERING: exact node identity
        original_nodes == enum_nodes + sum_chunks (chunk_nodes - K - 1)
      (a chunk solve re-visits its K prefix nodes and its root node, which enum already counted)
  (3) for COVERING: the first COVERING chunk in enumeration (=DFS) order reports exactly the
      classes of the unsplit search (`full` mode), and those classes are re-checked with
      work/verify_cover.py-style direct enumeration.
Usage: validate_split.py OUT.tsv mode:L[:K1,K2,...] ...
"""
import sys, subprocess, os, math, time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
SPLIT = os.path.join(HERE, "qdfs_indep_eo_split")
ORIG = os.path.join(HERE, "qdfs_indep_eo")
LIM = "1000000000000"


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.splitlines()


def cover_unc(classes):
    M = 1
    for r, m in classes:
        M = M * m // math.gcd(M, m)
    cov = bytearray(M)
    for r, m in classes:
        cov[r % m::m] = b"\x01" * len(range(r % m, M, m))
    return M, M - sum(cov)


def check(mode, L, Ks, out):
    o = run([ORIG, mode, LIM, "stab", str(L)])[-1].split()
    ov, on = o[5], int(o[6].split("=")[1])
    full = run([SPLIT, "full", mode, LIM, "stab", str(L)])
    fl = full[-1].split()
    assert fl[5] == ov and int(fl[6].split("=")[1]) == on, (fl, o)
    full_cls = [ln for ln in full if ln.startswith("CLASS")]
    for K in Ks:
        t0 = time.time()
        e = run([SPLIT, "enum", mode, "stab", str(L), str(K), "-"])
        kv = dict(x.split("=", 1) for x in e[-1].split() if "=" in x)
        chunks = [ln.split()[1] for ln in e if ln.startswith("CHUNK ")]
        enum_res, enum_nodes = kv["res"], int(kv["nodes"])
        with ThreadPoolExecutor(3) as ex:
            outs = list(ex.map(lambda p: run([SPLIT, "solve", mode, LIM, "stab", str(L), p]), chunks))
        vs, ns, first_cov = [], 0, None
        for p, lines in zip(chunks, outs):
            t = lines[-1].split()
            assert t[-1] == "reached=1" and t[-2] == "path=" + p
            vs.append(t[5]); ns += int(t[6].split("=")[1]) - K - 1
            if t[5] == "COVERING" and first_cov is None:
                first_cov = [ln for ln in lines if ln.startswith("CLASS")]
        if enum_res == "COVERING":
            split_v = "COVERING"; first_cov = [ln for ln in e if ln.startswith("CLASS")]
        elif "COVERING" in vs:
            split_v = "COVERING"
        elif all(v == "NO_COVERING" for v in vs):
            split_v = "NO_COVERING"
        else:
            split_v = "UNDECIDED"
        ok = split_v == ov
        note = ""
        if ov == "NO_COVERING":
            ok &= (enum_nodes + ns == on)
            note = f"node_identity {enum_nodes}+{ns}={enum_nodes+ns} vs {on}"
        elif ov == "COVERING":
            same = first_cov == full_cls
            cl = [(int(x.split()[1]), int(x.split()[2])) for x in first_cov]
            M, unc = cover_unc(cl)
            ok &= same and unc == 0
            note = f"first_cover_chunk_classes==full:{same} lcm={M} uncovered={unc} n_cov_chunks={vs.count('COVERING')}"
        line = f"{mode}\t{L}\t{K}\t{len(chunks)}\t{ov}\t{on}\t{split_v}\t{'OK' if ok else 'MISMATCH'}\t{note}\t{time.time()-t0:.1f}s"
        print(line, flush=True)
        out.write(line + "\n"); out.flush(); os.fsync(out.fileno())


def main():
    out = open(sys.argv[1], "a")
    for spec in sys.argv[2:]:
        parts = spec.split(":")
        Ks = [int(k) for k in parts[2].split(",")] if len(parts) > 2 else [1, 2, 3, 4, 6]
        check(parts[0], int(parts[1]), Ks, out)


if __name__ == "__main__":
    main()
