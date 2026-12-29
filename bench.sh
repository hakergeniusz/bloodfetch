#!/bin/sh
# Verify bloodfetch output and require it to beat fastfetch and rustfetch.
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BLOOD=${BLOOD:-blood}
RUNS=${RUNS:-30}
WARMUP=${WARMUP:-3}
BLOOD_PKG_CACHE=${BLOOD_PKG_CACHE:-/mnt/remote-cache/blood-cache/pkgs}
export BLOOD_PKG_CACHE
WORK=${WORK:-${TMPDIR:-/tmp}/bloodfetch-bench.$$}
cleanup() { rm -rf -- "$WORK"; }
trap cleanup EXIT INT TERM
mkdir -p "$WORK"
BLOODFETCH_BIN=${BLOODFETCH_BIN:-}
if [ -z "$BLOODFETCH_BIN" ]; then
    (cd "$SCRIPT_DIR" && "$BLOOD" build bloodfetch.main -o "$WORK/bloodfetch" --lto thin --opt 3 >/dev/null)
    BLOODFETCH_BIN="$WORK/bloodfetch"
fi
exec python3 - "$BLOODFETCH_BIN" "$RUNS" "$WARMUP" <<'PY'
import json, os, shutil, statistics, subprocess, sys, time
bfetch, runs_s, warm_s = sys.argv[1:]
runs, warmup = int(runs_s), int(warm_s)
rivals = []
for name, cmd in [("fastfetch", shutil.which("fastfetch")), ("rustfetch", shutil.which("rustfetch"))]:
    if cmd:
        rivals.append((name, [cmd]))
sys_ff = "/usr/bin/fastfetch"
if os.path.exists(sys_ff):
    path_ff = shutil.which("fastfetch")
    if path_ff != sys_ff:
        rivals.append(("system-fastfetch", [sys_ff]))

def run_capture(cmd):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)

def validate_plain(text):
    if sum(1 for line in text.splitlines() if ":" in line) < 3:
        raise SystemExit("plain output looks empty/invalid")

my_plain = run_capture([bfetch, "--plain"])
my_json = run_capture([bfetch, "--json"])
my_default = run_capture([bfetch])
if my_plain.returncode != 0 or my_json.returncode != 0 or my_default.returncode != 0:
    raise SystemExit("bloodfetch failed")
validate_plain(my_plain.stdout.decode("utf-8", "replace"))
items = json.loads(my_json.stdout)
if not isinstance(items, list) or len(items) < 10:
    raise SystemExit("bloodfetch JSON is not a fastfetch module list")
by_type = {item.get("type"): item for item in items}
for t, keys in {
    "OS": ("id", "name", "prettyName"),
    "Host": ("name", "family"),
    "Kernel": ("name", "release", "architecture"),
    "Memory": ("total", "used"),
    "Disk": ("mountpoint", "filesystem"),
}.items():
    if t not in by_type:
        raise SystemExit(f"bloodfetch JSON missing module {t}")
    got = by_type[t].get("result")
    if t == "Disk":
        if not isinstance(got, list) or not got or not all(k in got[0] for k in keys):
            raise SystemExit("bloodfetch JSON Disk result is malformed")
    elif not isinstance(got, dict) or not all(k in got for k in keys):
        raise SystemExit(f"bloodfetch JSON {t} result is malformed")
if not my_default.stdout.strip():
    raise SystemExit("bloodfetch default output is empty")

print(f"bloodfetch: {bfetch}")
for name, cmd in rivals:
    print(f"{name}: {' '.join(cmd)}")
print(f"runs={runs} warmup={warmup}\n")

def timed(cmd):
    t0 = time.perf_counter_ns()
    r = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    dt = (time.perf_counter_ns() - t0) / 1e6
    if r.returncode != 0:
        raise SystemExit(f"FAIL rc={r.returncode}: {cmd}")
    return dt

workloads = [
    ("plain", [bfetch, "--plain"], lambda r: [r, "--pipe", "--logo", "none"]),
    ("json", [bfetch, "--json"], lambda r: [r, "--format", "json", "--pipe", "--logo", "none"]),
    ("default", [bfetch], lambda r: [r]),
]

failed = False
print(f"{'workload':10} {'rival':16} {'rival ms':>10} {'bloodfetch ms':>14} {'speedup':>9}")
for label, my_cmd, rival_cmd_fn in workloads:
    for name, base in rivals:
        rival_cmd = rival_cmd_fn(base[0]) if len(base) == 1 else base
        out = run_capture(rival_cmd)
        if name == "fastfetch" and label == "plain":
            pass
        for _ in range(warmup):
            timed(my_cmd)
            timed(rival_cmd)
        tm, tr = [], []
        for i in range(runs):
            order = [("my", my_cmd, tm), ("rival", rival_cmd, tr)]
            if i % 2:
                order.reverse()
            for _, cmd, bucket in order:
                bucket.append(timed(cmd))
        mm, mr = statistics.median(tm), statistics.median(tr)
        speed = mr / mm if mm else 0.0
        ok = speed > 1.0
        if not ok:
            failed = True
        print(f"{label:10} {name:16} {mr:10.3f} {mm:14.3f} {speed:8.2f}x {'PASS' if ok else 'FAIL'}")
if failed:
    print("\nFAIL: bloodfetch must be faster than every rival on every workload")
    sys.exit(1)
print("\nPASS: valid output and bloodfetch beats every rival")
PY
