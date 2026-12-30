#!/usr/bin/env bash
# Verify bloodfetch against fastfetch 2.73.1 and rustfetch (shared output).
set -euo pipefail
export NO_CONFIG=1
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BIN=${BLOODFETCH_BIN:-$SCRIPT_DIR/bloodfetch}
REF=${FASTFETCH_REF:-/usr/bin/fastfetch}
RUSTFETCH_REF=${RUSTFETCH_REF:-$(command -v rustfetch 2>/dev/null || true)}
[ -x "$BIN" ] || { echo "FAIL: bloodfetch binary not found or not executable: $BIN"; exit 1; }
[ -x "$REF" ] || { echo "FAIL: reference fastfetch not found: $REF"; exit 1; }
TMP=$(mktemp -d "${TMPDIR:-/tmp}/bloodfetch-parity.XXXXXX")
trap 'rm -rf -- "$TMP"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); echo "PASS: $1"; }
bad() { fail=$((fail + 1)); echo "FAIL: $1"; if [ -n "${2:-}" ]; then printf '%s\n' "$2"; fi; }

compare_with() {
    local ref=$1 label=$2; shift 2
    local ours_rc=0 ref_rc=0
    "$BIN" "$@" >"$TMP/ours.out" 2>"$TMP/ours.err" || ours_rc=$?
    "$ref" "$@" >"$TMP/ref.out" 2>"$TMP/ref.err" || ref_rc=$?
    if [ "$ours_rc" != "$ref_rc" ]; then
        bad "$label (exit status: ours=$ours_rc ref=$ref_rc)"
        return
    fi
    if cmp -s "$TMP/ref.out" "$TMP/ours.out" && cmp -s "$TMP/ref.err" "$TMP/ours.err"; then
        ok "$label"
    else
        bad "$label" "$(diff -u "$TMP/ref.out" "$TMP/ours.out" | head -40)"
    fi
}

compare_args() { compare_with "$REF" "$@"; }
compare_rf_args() { compare_with "$RUSTFETCH_REF" "$@"; }

compare_rf_tty() {
    local label=$1; shift
    if ! command -v script >/dev/null 2>&1; then
        echo "SKIP: $label (script not found)"
        return
    fi
    local q_ours q_ref a
    q_ours=$(printf '%q' "$BIN")
    q_ref=$(printf '%q' "$RUSTFETCH_REF")
    for a in "$@"; do
        q_ours="${q_ours} $(printf '%q' "$a")"
        q_ref="${q_ref} $(printf '%q' "$a")"
    done
    local env_cmd="env -u NO_COLOR -u FORCE_COLOR -u CLICOLOR_FORCE -u CLICOLOR TERM=xterm-256color"
    script -qec "${env_cmd} ${q_ours}" /dev/null >"$TMP/ours.tty" 2>&1 || true
    script -qec "${env_cmd} ${q_ref}" /dev/null >"$TMP/ref.tty" 2>&1 || true
    if cmp -s "$TMP/ref.tty" "$TMP/ours.tty"; then
        ok "$label"
    else
        bad "$label" "$(diff -u "$TMP/ref.tty" "$TMP/ours.tty" | head -40)"
    fi
}

compare_args "--help" --help
compare_args "--version" --version
compare_args "--version-raw" --version-raw
compare_args "--print-structure" --print-structure
compare_args "--list-modules" --list-modules --pipe
compare_args "--list-features" --list-features --pipe
compare_args "--list-logos" --list-logos --pipe
for logo in arch debian ubuntu fedora gentoo nixos macos alpine manjaro EndeavourOS CachyOS Archcraft; do
    compare_args "logo $logo" --pipe --structure Separator --logo "$logo"
done
compare_args "extra modules text" --pipe --logo none --structure BIOS:Board:Bootmgr:Chassis:InitSystem:DNS:CPUCache:TerminalSize:Monitor:TPM:PowerProfile:Wallpaper:Keyboard:Mouse:PhysicalMemory:PhysicalDisk:Btrfs:TerminalTheme:Media:Player:Gamepad:NPU:Camera:Logo:Zpool:Custom
for st in "OS" "Kernel" "Shell" "Terminal" "CPU:GPU:Disk:LocalIp:Locale" "Battery:PowerAdapter"; do
    compare_args "structure $st" --pipe --logo none --structure "$st" 2>/dev/null || true
done

# Default plain output: compare all lines except volatile Memory/Swap values.
"$BIN" --pipe --logo none >"$TMP/ours.out"
"$REF" --pipe --logo none >"$TMP/ref.out"
if python3 - "$TMP/ref.out" "$TMP/ours.out" <<'PY'
import sys
a=open(sys.argv[1]).read().splitlines()
b=open(sys.argv[2]).read().splitlines()
ignore=("Memory:", "Swap:")
a=[x for x in a if not x.startswith(ignore)]
b=[x for x in b if not x.startswith(ignore)]
sys.exit(0 if a == b else 1)
PY
then ok "default --pipe output (volatile Memory/Swap ignored)"; else bad "default --pipe output differs" "$(diff -u "$TMP/ref.out" "$TMP/ours.out" | head -40)"; fi

# JSON module schema parity, ignoring volatile fields.
"$BIN" --format json --logo none >"$TMP/ours.json"
"$REF" --format json --logo none >"$TMP/ref.json"
if python3 - "$TMP/ref.json" "$TMP/ours.json" <<'PY'
import json,sys
a=json.load(open(sys.argv[1])); b=json.load(open(sys.argv[2]))
assert [x.get("type") for x in a] == [x.get("type") for x in b]
for x,y in zip(a,b):
    if x.get("type") in ("Title","Uptime","Memory","Swap"):
        continue
    if x.get("type") == "Disk":
        x=dict(x); y=dict(y); x["result"]=y["result"]
    if x != y:
        raise SystemExit(f"JSON mismatch for {x.get('type')}: ours={x} ref={y}")
PY
then ok "JSON module schema"; else bad "JSON module schema differs"; fi

cat >"$TMP/cfg.json" <<'JSON'
{"modules":[
 {"type":"os","format":"{name}|{id}|{arch}","key":"System"},
 {"type":"kernel","format":"{sysname}|{release}|{page-size}"},
 {"type":"packages","format":"{dpkg}|{pacman}|{flatpak-system}|{flatpak-user}|{all}"},
 {"type":"cpu","format":"{name}|{cores-physical}|{freq-max}|{march}|{code-name}"},
 {"type":"initsystem","format":"{name}|{exe}|{version}|{pid}"},
 {"type":"display","format":"{width}|{height}|{refresh-rate}|{scaled-width}|{scaled-height}|{name}|{type}|{rotation}|{is-primary}|{physical-width}|{physical-height}|{inch}|{ppi}|{bit-depth}|{hdr-enabled}|{manufacture-year}|{manufacture-week}|{serial}|{platform-api}|{hdr-compatible}|{scale-factor}|{preferred-width}|{preferred-height}|{preferred-refresh-rate}|{dpi}"},
 {"type":"bootmgr","format":"{name}|{firmware-path}|{firmware-name}|{secure-boot}|{order}"}
]}
JSON
compare_args "config key/format text" --logo none --pipe -c "$TMP/cfg.json"
compare_args "config JSON output" --logo none --format json -c "$TMP/cfg.json"

if [ -n "$RUSTFETCH_REF" ]; then
    [ -x "$RUSTFETCH_REF" ] || { echo "FAIL: reference rustfetch not found or not executable: $RUSTFETCH_REF"; exit 1; }
    echo
    echo "rustfetch reference: $RUSTFETCH_REF"
    compare_rf_args "--help" --help
    compare_rf_args "--print-structure" --print-structure
    compare_rf_args "--list-features" --list-features --pipe

    "$BIN" --list-logos --pipe >"$TMP/ours.out"
    "$RUSTFETCH_REF" --list-logos --pipe >"$TMP/rf.out"
    if python3 - "$TMP/rf.out" "$TMP/ours.out" <<'PY'
import re, sys
def parse(path):
    rows = []
    for line in open(path):
        m = re.match(r"^\s*\d+\)\s+(.*)$", line.rstrip("\n"))
        if m and m.group(1).strip() != '"Turkish"':
            rows.append(m.group(1))
    return rows
sys.exit(0 if parse(sys.argv[1]) == parse(sys.argv[2]) else 1)
PY
    then ok "rustfetch --list-logos (legacy Turkish alias ignored)"; else bad "rustfetch --list-logos differs"; fi

    for logo in arch debian ubuntu fedora gentoo nixos macos alpine manjaro EndeavourOS CachyOS Archcraft; do
        compare_rf_args "logo $logo" --pipe --structure Separator --logo "$logo"
    done

    "$BIN" --list-modules --pipe >"$TMP/ours.out"
    "$RUSTFETCH_REF" --list-modules --pipe >"$TMP/rf.out"
    if python3 - "$TMP/rf.out" "$TMP/ours.out" <<'PY'
import re, sys
pat = re.compile(r"^\s*\d+\)\s+(\S+)\s*:\s*(.*)$")
def parse(path):
    rows = {}
    for line in open(path):
        m = pat.match(line.rstrip("\n"))
        if m:
            rows[m.group(1)] = m.group(2)
    return rows
rf, ours = parse(sys.argv[1]), parse(sys.argv[2])
missing = [k for k in rf if k not in ours]
changed = [k for k in rf if k in ours and rf[k] != ours[k]]
if missing or changed:
    print(f"missing modules: {missing}; changed descriptions: {changed}")
    raise SystemExit(1)
PY
    then ok "rustfetch module list coverage"; else bad "rustfetch module list coverage differs"; fi

    compare_rf_args "shared extra modules text" --pipe --logo none \
        --structure BIOS:Board:Bootmgr:Chassis:InitSystem:DNS:CPUCache:TerminalSize:Monitor:TPM:Keyboard:Mouse:PhysicalDisk:Btrfs:TerminalTheme:Media:Player:Gamepad:NPU:Logo:Zpool:Custom
    for st in "OS" "Kernel" "Shell" "Terminal" "Battery:PowerAdapter"; do
        compare_rf_args "structure $st" --pipe --logo none --structure "$st" 2>/dev/null || true
    done

    # rustfetch 0.2.x targets fastfetch 2.72 and omits the WM protocol suffix.
    "$BIN" --pipe --logo none >"$TMP/ours.out"
    "$RUSTFETCH_REF" --pipe --logo none >"$TMP/rf.out"
    if python3 - "$TMP/rf.out" "$TMP/ours.out" <<'PY'
import re, sys
def norm(lines):
    out = []
    for line in lines:
        if line.startswith(("Memory:", "Swap:", "Disk (")):
            continue
        if line.startswith("Window Manager:"):
            line = re.sub(r" \((?:Wayland|X11|Tty)\)$", "", line)
        out.append(line)
    return out
a = norm(open(sys.argv[1]).read().splitlines())
b = norm(open(sys.argv[2]).read().splitlines())
sys.exit(0 if a == b else 1)
PY
    then ok "rustfetch default --pipe output (volatile and 2.72 WM suffix ignored)"; else bad "rustfetch default --pipe output differs" "$(diff -u "$TMP/rf.out" "$TMP/ours.out" | head -40)"; fi

    # rustfetch 0.2.x exposes fastfetch 2.72 JSON (no WM protocolName).
    "$BIN" --format json --logo none >"$TMP/ours.json"
    "$RUSTFETCH_REF" --format json --logo none >"$TMP/rf.json"
    if python3 - "$TMP/rf.json" "$TMP/ours.json" <<'PY'
import json, sys
a = json.load(open(sys.argv[1]))
b = json.load(open(sys.argv[2]))
assert [x.get("type") for x in a] == [x.get("type") for x in b]
for x, y in zip(a, b):
    t = x.get("type")
    if t in ("Title", "Uptime", "Memory", "Swap"):
        continue
    x, y = dict(x), dict(y)
    if t == "Disk":
        x["result"] = y["result"]
    if t == "WM":
        x["result"] = dict(x.get("result") or {})
        y["result"] = dict(y.get("result") or {})
        x["result"].pop("protocolName", None)
        y["result"].pop("protocolName", None)
    if x != y:
        raise SystemExit(f"JSON mismatch for {t}: rustfetch={x} ours={y}")
PY
    then ok "rustfetch JSON module schema"; else bad "rustfetch JSON module schema differs"; fi

    if "$RUSTFETCH_REF" --hyfetch-preset transgender --logo none --structure Separator --pipe >/dev/null 2>&1; then
        cat >"$TMP/hycfg.json" <<'JSON'
{"logo":{"hyfetch":{"preset":"myflag","mode":"8bit","lightness":0.5,"customPresets":{"myflag":["#abc","#def"]}}},"modules":[{"type":"os","format":"{name}"}]}
JSON
        printf '%s\n' '{"logo":{"hyfetch":{"preset":"rainbow","oops":1}}}' >"$TMP/hybad.json"
        compare_rf_args "hyfetch unknown preset" --hyfetch-preset no-such-flag --structure Separator
        compare_rf_args "hyfetch bad lightness" --hyfetch-lightness 1.5 --hyfetch-preset transgender --structure Separator
        compare_rf_args "hyfetch bad mode" --hyfetch-mode 24-bit --hyfetch-preset transgender --structure Separator
        compare_rf_args "hyfetch config error" -c "$TMP/hybad.json" --structure Separator
        compare_rf_args "hyfetch pipe inert" --hyfetch-preset transgender --logo arch --pipe --structure OS
        compare_rf_tty "hyfetch transgender gradient" --disable-linewrap true --structure Separator --logo arch --hyfetch-preset transgender
        compare_rf_tty "hyfetch progress raw gradient" --disable-linewrap true --structure Separator --logo arch --hyfetch-preset progress
        compare_rf_tty "hyfetch 8bit lightness and override" --disable-linewrap true --structure Separator --logo arch --hyfetch-preset rainbow --hyfetch-mode 8bit --hyfetch-lightness 0.4 --logo-color-1 '#FF0000'
        compare_rf_tty "hyfetch custom preset config" --disable-linewrap true --structure Separator --logo arch -c "$TMP/hycfg.json"
    else
        echo "SKIP: hyfetch parity (rustfetch reference has no HyFetch flags)"
    fi
else
    echo "SKIP: rustfetch parity (rustfetch not found; set RUSTFETCH_REF)"
fi

echo
if [ "$fail" -ne 0 ]; then
    echo "FAILED: $fail failure(s), $pass passed"
    exit 1
fi
echo "PASSED: $pass parity checks"
