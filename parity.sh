#!/usr/bin/env bash
# Verify bloodfetch against the reference fastfetch 2.73.1 binary.
set -euo pipefail
export NO_CONFIG=1
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BIN=${BLOODFETCH_BIN:-$SCRIPT_DIR/bloodfetch}
REF=${FASTFETCH_REF:-/usr/bin/fastfetch}
[ -x "$BIN" ] || { echo "FAIL: bloodfetch binary not found or not executable: $BIN"; exit 1; }
[ -x "$REF" ] || { echo "FAIL: reference fastfetch not found: $REF"; exit 1; }
TMP=$(mktemp -d "${TMPDIR:-/tmp}/bloodfetch-parity.XXXXXX")
trap 'rm -rf -- "$TMP"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); echo "PASS: $1"; }
bad() { fail=$((fail + 1)); echo "FAIL: $1"; [ -n "${2:-}" ] && printf '%s\n' "$2"; }

compare_args() {
    local label=$1; shift
    "$BIN" "$@" >"$TMP/ours.out" 2>"$TMP/ours.err" || local ours_rc=$?
    ours_rc=${ours_rc:-0}
    "$REF" "$@" >"$TMP/ref.out" 2>"$TMP/ref.err" || local ref_rc=$?
    ref_rc=${ref_rc:-0}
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

echo
if [ "$fail" -ne 0 ]; then
    echo "FAILED: $fail failure(s), $pass passed"
    exit 1
fi
echo "PASSED: $pass parity checks"
