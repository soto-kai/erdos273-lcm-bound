"""Restart-safe prefix-split runner for qdfs_indep_eo_split (E2 split variant).

Per-L append-only log (one record per line, fsync after every line):
  ENUM <parent> <K> <nchunks> <enum_nodes> <res> <chunk;chunk;...>
  RES  <path> <verdict> <nodes> <wall_s>
Tree: root "-" is enumerated K0 levels deep; each chunk is solved with a wall timeout.
A chunk that times out (or hits the node limit) is itself enumerated KREF levels deeper.
Case verdict NO_COVERING  <=>  every ENUM res is NO_COVERING (no covering at a prefix node)
and every leaf chunk (chunk not itself enumerated) has RES NO_COVERING.
A COVERING result stops everything and the classes are saved for verify_cover.py.

Usage: run_split.py L --log data/split/L.log [--k0 6] [--kref 2] [--timeout 300] [--workers 2]
       run_split.py L --log ... --status        (only report)
"""
import argparse, os, subprocess, sys, time, json
from concurrent.futures import ThreadPoolExecutor, wait, FIRST_COMPLETED

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "qdfs_indep_eo_split")
NODE_LIMIT = 10**12


def append(f, line):
    f.write(line + "\n"); f.flush(); os.fsync(f.fileno())


def load(log):
    enums, res = {}, {}
    if os.path.exists(log):
        for ln in open(log):
            if not ln.endswith("\n"):
                continue  # torn last line
            p = ln.rstrip("\n").split("\t")
            if p[0] == "ENUM" and len(p) == 7:
                enums[p[1]] = dict(K=int(p[2]), n=int(p[3]), nodes=int(p[4]), res=p[5],
                                   chunks=[c for c in p[6].split(";") if c])
                assert len(enums[p[1]]["chunks"]) == int(p[3])
            elif p[0] == "RES" and len(p) == 5:
                res[p[1]] = dict(v=p[2], nodes=int(p[3]), wall=float(p[4]))
    return enums, res


def state(enums, res):
    """Walk tree from root. Returns (open_leaves_to_solve, to_split, covering, stats)."""
    todo, split, cov = [], [], []
    st = dict(leaves=0, done=0, nodes_ok=0, nodes_wasted=0, enum_nodes=0, max_leaf_nodes=0)
    if "-" not in enums:
        return None, None, None, st
    stack = ["-"]
    while stack:
        p = stack.pop()
        e = enums[p]
        st["enum_nodes"] += e["nodes"]
        if e["res"] == "COVERING":
            cov.append(p)
        elif e["res"] != "NO_COVERING":
            raise SystemExit(f"bad ENUM res {e['res']} at {p}")
        for c in e["chunks"]:
            if c in enums:
                if c in res:
                    st["nodes_wasted"] += res[c]["nodes"]
                stack.append(c)
                continue
            st["leaves"] += 1
            r = res.get(c)
            if r is None:
                todo.append(c)
            elif r["v"] == "NO_COVERING":
                st["done"] += 1; st["nodes_ok"] += r["nodes"]
                st["max_leaf_nodes"] = max(st["max_leaf_nodes"], r["nodes"])
            elif r["v"] == "COVERING":
                cov.append(c)
            else:
                split.append(c)
    return todo, split, cov, st


def run_enum(L, K, prefix):
    p = subprocess.run([EXE, "enum", "direct", "stab", str(L), str(K), prefix],
                       capture_output=True, text=True, check=True)
    lines = p.stdout.splitlines()
    last = lines[-1].split()
    assert last[0] == "ENUM_DONE" and last[2] == str(L), last
    kv = dict(x.split("=", 1) for x in last if "=" in x)
    chunks = [ln.split()[1] for ln in lines if ln.startswith("CHUNK ")]
    assert len(chunks) == int(kv["chunks"]) and kv["prefix"] == prefix
    assert kv["reached"] == "1", f"prefix {prefix} not reached"
    classes = [ln for ln in lines if ln.startswith("CLASS ")]
    return chunks, int(kv["nodes"]), kv["res"], classes


def run_solve(L, path, timeout):
    t0 = time.time()
    try:
        p = subprocess.run([EXE, "solve", "direct", str(NODE_LIMIT), "stab", str(L), path],
                           capture_output=True, text=True, check=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return path, "TIMEOUT", 0, time.time() - t0, []
    lines = p.stdout.splitlines()
    last = lines[-1].split()
    assert last[0] == "SPLIT_EO" and last[2] == str(L), last
    assert last[-2] == "path=" + path and last[-1] == "reached=1", last
    verdict, nodes, wall = last[5], int(last[6].split("=")[1]), float(last[7].rstrip("s"))
    return path, verdict, nodes, wall, [ln for ln in lines if ln.startswith("CLASS ")]


def save_cover(L, path, classes):
    out = os.path.join(HERE, "data", "split", f"COVER_{L}_{int(time.time())}.json")
    cl = [[int(c.split()[1]), int(c.split()[2])] for c in classes]
    json.dump({"L": L, "path": path, "mode": "direct", "classes": cl}, open(out, "w"))
    print(f"!!! COVERING reported at L={L} path={path}; classes saved to {out} -> run work/verify_cover.py", flush=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("L", type=int)
    ap.add_argument("--log", required=True)
    ap.add_argument("--k0", type=int, default=6)
    ap.add_argument("--kref", type=int, default=2)
    ap.add_argument("--timeout", type=float, default=300)
    ap.add_argument("--workers", type=int, default=2)
    ap.add_argument("--status", action="store_true")
    a = ap.parse_args()
    L = a.L
    os.makedirs(os.path.dirname(os.path.abspath(a.log)), exist_ok=True)

    enums, res = load(a.log)
    if a.status:
        todo, split, cov, st = state(enums, res)
        print(json.dumps(dict(L=L, enumerated=len(enums), todo=None if todo is None else len(todo),
                              to_split=None if split is None else len(split), covering=cov, **st)))
        return
    f = open(a.log, "a")
    if "-" not in enums:
        chunks, n, r, cls = run_enum(L, a.k0, "-")
        append(f, "\t".join(["ENUM", "-", str(a.k0), str(len(chunks)), str(n), r, ";".join(chunks)]))
        if r == "COVERING":
            save_cover(L, "-", cls); return
        enums, res = load(a.log)
    t0 = time.time()
    with ThreadPoolExecutor(a.workers) as ex:
        while True:
            todo, split, cov, st = state(enums, res)
            if cov:
                print(f"!!! COVERING present in log at {cov}", flush=True); return
            for c in split:
                chunks, n, r, cls = run_enum(L, a.kref, c)
                append(f, "\t".join(["ENUM", c, str(a.kref), str(len(chunks)), str(n), r, ";".join(chunks)]))
                print(f"  split {c} -> {len(chunks)} chunks", flush=True)
                if r == "COVERING":
                    save_cover(L, c, cls); return
            if split:
                enums, res = load(a.log); continue
            if not todo:
                break
            print(f"[{time.strftime('%H:%M:%S')}] L={L} leaves={st['leaves']} done={st['done']} todo={len(todo)} "
                  f"nodes_ok={st['nodes_ok']} wasted={st['nodes_wasted']}", flush=True)
            # shallow-first so that timeouts are discovered early
            todo.sort(key=lambda p: (p.count(","), p))
            futs = {ex.submit(run_solve, L, p, a.timeout) for p in todo}
            while futs:
                fin, futs = wait(futs, return_when=FIRST_COMPLETED)
                for fu in fin:
                    path, v, n, w, cls = fu.result()
                    append(f, "\t".join(["RES", path, v, str(n), f"{w:.6f}"]))
                    res[path] = dict(v=v, nodes=n, wall=w)
                    if v == "COVERING":
                        save_cover(L, path, cls)
                        for x in futs: x.cancel()
                        return
            enums, res = load(a.log)
    todo, split, cov, st = state(enums, res)
    ok = not todo and not split and not cov
    print(f"DONE L={L} verdict={'NO_COVERING' if ok else 'INCOMPLETE'} {json.dumps(st)} elapsed={time.time()-t0:.1f}s", flush=True)


if __name__ == "__main__":
    main()
