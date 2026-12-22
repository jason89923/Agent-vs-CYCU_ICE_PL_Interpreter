"""Fast teacher execution: a pool of TeacherHarness JVMs (harness\\TeacherHarness.java), each
running many teacher runs with a fresh class loader per run.  Validated against separate
`java -cp ...` processes by `python teacher.py --validate` (see README)."""
import os
import queue
import subprocess
import threading

from common import CAMPAIGN, TIMEOUT, teacher_cmd

from common import LINUX
HARNESS_DIR = "/work/harness" if LINUX else os.path.join(CAMPAIGN, "harness")
TMP = "/tmp/harness" if LINUX else os.path.join(CAMPAIGN, "build", "tmp")


class Worker:
    def __init__(self, k):
        self.k = k
        self.p = None
        os.makedirs(TMP, exist_ok=True)

    def start(self):
        self.p = subprocess.Popen(["java", "-Djava.security.manager=allow", "-Xss1m", "-cp", HARNESS_DIR,
                                   "TeacherHarness"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))

    def run(self, lang, project, text, timeout=TIMEOUT):
        if self.p is None or self.p.poll() is not None:
            self.start()
        cmd = teacher_cmd(lang, project)
        cp, main = cmd[cmd.index("-cp") + 1], cmd[-1]
        base = os.path.join(TMP, "p%d_w%d" % (os.getpid(), self.k))
        fi, fo, fe = base + ".in", base + ".out", base + ".err"
        with open(fi, "wb") as h:
            h.write(text.encode("utf-8"))
        req = "\t".join([cp, main, fi, fo, fe, str(int(timeout * 1000))]) + "\n"
        try:
            self.p.stdin.write(req.encode("utf-8"))
            self.p.stdin.flush()
            line = self.p.stdout.readline().decode().strip()
        except OSError:
            line = ""
        if not line.startswith("DONE"):
            self.p = None
            return {"out": "", "err": "HARNESS FAILURE", "rc": None, "status": "harness-failure"}
        out = open(fo, "rb").read().decode("utf-8", errors="replace") if os.path.exists(fo) else ""
        err = open(fe, "rb").read().decode("utf-8", errors="replace") if os.path.exists(fe) else ""
        v = line.split()[1]
        if v == "TIMEOUT":
            try:
                self.p.wait(10)
            except subprocess.TimeoutExpired:
                self.p.kill()
            self.p = None
            return {"out": out, "err": "TIMEOUT", "rc": None, "status": "timeout"}
        rc = int(v)
        return {"out": out, "err": err[-2000:], "err_head": err[:300], "rc": rc,
                "status": "ok" if rc == 0 else "crash"}

    def close(self):
        if self.p and self.p.poll() is None:
            self.p.stdin.close()
            self.p.wait(10)


class Pool:
    def __init__(self, n):
        self.q = queue.Queue()
        self.ws = [Worker(k) for k in range(n)]
        for w in self.ws:
            self.q.put(w)

    def run(self, lang, project, text, timeout=TIMEOUT):
        w = self.q.get()
        try:
            r = w.run(lang, project, text, timeout)
            if r["status"] == "harness-failure":
                r = w.run(lang, project, text, timeout)
            return r
        finally:
            self.q.put(w)

    def close(self):
        for w in self.ws:
            w.close()


_pool = None
_lock = threading.Lock()


def pool(n=8):
    global _pool
    with _lock:
        if _pool is None:
            _pool = Pool(n)
    return _pool


def validate(n_per=60):
    """Compare the harness with separate JVM processes on stored inputs."""
    import sqlite3
    from concurrent.futures import ThreadPoolExecutor
    from common import norm, run
    c = sqlite3.connect(os.path.join(CAMPAIGN, "results", "campaign.db"))
    rows = []
    for lang in ("OurScheme", "OurC"):
        for p in (1, 2, 3, 4):
            for kind in ("random", "small"):
                rows += c.execute("SELECT lang, project, text FROM inputs WHERE lang=? AND project=? AND kind=? "
                                  "ORDER BY iid LIMIT ?", (lang, p, kind, n_per // 2)).fetchall()
    pl = pool()

    def one(r):
        lang, p, text = r
        a = pl.run(lang, p, text)
        b = run(teacher_cmd(lang, p), text)
        same = norm(a["out"]) == norm(b["out"]) and (a["rc"] == 0) == (b["rc"] == 0)
        return lang, p, same, a, b, text

    bad = 0
    with ThreadPoolExecutor(8) as ex:
        res = list(ex.map(one, rows))
    for lang, p, same, a, b, text in res:
        if not same:
            bad += 1
            print("MISMATCH", lang, p, a["status"], b["status"], repr(text[:200]))
            print("  harness:", repr(norm(a["out"])[-300:]), a["err"][:200])
            print("  process:", repr(norm(b["out"])[-300:]), b["err"][:200])
    print("validated %d inputs, mismatches %d" % (len(res), bad))
    pl.close()


if __name__ == "__main__":
    import sys
    if "--validate" in sys.argv:
        validate()
