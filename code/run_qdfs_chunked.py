"""Resumable chunked runner for C++ exact engines (qdfs / qdfs_indep2) on large candidate files.

Appends one TSV line per L and fsyncs after every batch (default 200 L/batch).
Skips any (L, engine) already recorded in --out, so it is 100% restart-safe.
"""
import argparse
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))


def load_done(path):
    done = set()
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if p and p[0].isdigit():
                    done.add((int(p[0]), p[1]))
    return done


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cands", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--engine", default="qdfs_cpp_stab_eo",
                    choices=["qdfs_cpp_stab_eo", "qdfs_cpp_stab_simple", "qdfs_indep2_stab", "qdfs_indep_eo_stab"])
    ap.add_argument("--batch", type=int, default=200)
    ap.add_argument("--nodes", type=int, default=50_000_000)
    ap.add_argument("--wall", type=float, default=120.0)
    a = ap.parse_args()

    Ls = sorted(int(x) for x in open(a.cands) if x.strip())
    done = load_done(a.out)
    todo = [L for L in Ls if (L, a.engine) not in done]
    print(f"Engine={a.engine}: total={len(Ls)}, already_done={len(Ls)-len(todo)}, todo={len(todo)}", flush=True)
    if not todo:
        return

    is_new = not os.path.exists(a.out)
    f = open(a.out, "a")
    if is_new:
        f.write("L\tengine\tverdict\tnodes\twall_s\tnote\n")
        f.flush()
        os.fsync(f.fileno())

    t0 = time.time()
    processed = 0
    max_nodes = 0
    max_L = 0
    undec = 0

    for i in range(0, len(todo), a.batch):
        chunk = todo[i:i + a.batch]
        if a.engine == "qdfs_cpp_stab_eo":
            cmd = [os.path.join(HERE, "qdfs"), "direct", str(a.nodes), str(a.wall), "stab", "eo"] + [str(x) for x in chunk]
        elif a.engine == "qdfs_cpp_stab_simple":
            cmd = [os.path.join(HERE, "qdfs"), "direct", str(a.nodes), str(a.wall), "stab", "simple"] + [str(x) for x in chunk]
        elif a.engine == "qdfs_indep_eo_stab":
            cmd = [os.path.join(HERE, "qdfs_indep_eo"), "direct", str(a.nodes), "stab"] + [str(x) for x in chunk]
        else:
            cmd = [os.path.join(HERE, "qdfs_indep2"), "direct", str(a.nodes), "stab"] + [str(x) for x in chunk]

        p = subprocess.run(cmd, capture_output=True, text=True, check=True)
        lines = [ln for ln in p.stdout.splitlines() if ln.strip()]
        assert len(lines) == len(chunk), f"Expected {len(chunk)} lines, got {len(lines)}"
        for ln in lines:
            parts = ln.split()
            if a.engine.startswith("qdfs_cpp"):
                L = int(parts[2])
                verdict = parts[6]
                nodes = int(parts[7].split("=")[1])
                dt = float(parts[8].rstrip("s"))
                note = " ".join(parts[9:]) if len(parts) > 9 else ""
            else:
                L = int(parts[2])
                verdict = parts[5]
                nodes = int(parts[6].split("=")[1])
                dt = float(parts[7].rstrip("s"))
                note = " ".join(parts[8:]) if len(parts) > 8 else ""
            f.write(f"{L}\t{a.engine}\t{verdict}\t{nodes}\t{dt:.6f}\t{note}\n")
            if nodes > max_nodes:
                max_nodes = nodes
                max_L = L
            if verdict == "COVERING":
                f.flush()
                os.fsync(f.fileno())
                print(f"!!! COVERING FOUND AT L={L}: {note}", flush=True)
                return
            if verdict != "NO_COVERING":
                undec += 1
        f.flush()
        os.fsync(f.fileno())
        processed += len(chunk)
        if processed % 2000 == 0 or processed == len(todo):
            print(f"  [{processed}/{len(todo)}] elapsed={time.time()-t0:.1f}s max_nodes={max_nodes} (L={max_L}) undec={undec}", flush=True)

    f.close()
    print(f"DONE {a.engine}: {processed} processed in {time.time()-t0:.1f}s, max_nodes={max_nodes} (L={max_L}), undec={undec}", flush=True)


if __name__ == "__main__":
    main()
