#!/bin/sh
# Build and install bloodfetch.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BLOOD=${BLOOD:-blood}
PREFIX=${PREFIX:-"$HOME/.local"}
BINDIR=${BINDIR:-}
NO_BUILD=0

usage() {
    cat <<EOF
Usage: ./install.sh [options]

Build bloodfetch and install it to a bin directory.

Options:
  --prefix DIR     Installation prefix (default: \$HOME/.local)
  --bin-dir DIR    Directory for the binary (default: \$prefix/bin)
  --no-build       Install the existing ./bloodfetch without rebuilding
  -h, --help       Show this help

Environment:
  BLOOD            Blood compiler command (default: blood)
  BLOOD_PKG_CACHE  Blood package cache directory
  BLOOD_CPU        Set to generic for pre-AVX2 x86-64 machines
  DESTDIR          Optional staging directory for package installs
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            [ "$#" -ge 2 ] || { printf '%s\n' "error: --prefix requires a directory" >&2; exit 2; }
            PREFIX=$2
            shift 2
            ;;
        --bin-dir)
            [ "$#" -ge 2 ] || { printf '%s\n' "error: --bin-dir requires a directory" >&2; exit 2; }
            BINDIR=$2
            shift 2
            ;;
        --no-build)
            NO_BUILD=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            printf 'error: unknown option: %s\n' "$1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ -z "$BINDIR" ]; then
    BINDIR=$PREFIX/bin
fi
FINAL_DIR=${DESTDIR:-}$BINDIR

if [ -z "${BLOOD_PKG_CACHE:-}" ] && [ -d /mnt/remote-cache/blood-cache/pkgs ]; then
    BLOOD_PKG_CACHE=/mnt/remote-cache/blood-cache/pkgs
    export BLOOD_PKG_CACHE
fi

work=
tmp_dest=
cleanup() {
    if [ -n "${tmp_dest:-}" ] && [ -e "$tmp_dest" ]; then
        rm -f -- "$tmp_dest"
    fi
    if [ -n "${work:-}" ] && [ -d "$work" ]; then
        rm -f -- "$work"/* 2>/dev/null || true
        rmdir -- "$work" 2>/dev/null || true
    fi
}
trap cleanup EXIT INT TERM

if [ "$NO_BUILD" -eq 1 ]; then
    src=$SCRIPT_DIR/bloodfetch
    [ -x "$src" ] || { printf 'error: %s not found or not executable; build it first or omit --no-build\n' "$src" >&2; exit 1; }
else
    command -v "$BLOOD" >/dev/null 2>&1 || { printf 'error: blood compiler not found: %s\n' "$BLOOD" >&2; exit 1; }
    work=$(mktemp -d "${TMPDIR:-/tmp}/bloodfetch-install.XXXXXX")
    src=$work/bloodfetch
    printf 'Building bloodfetch...\n'
    (
        cd "$SCRIPT_DIR"
        if command -v nice >/dev/null 2>&1; then
            nice -n 19 "$BLOOD" build bloodfetch.main -o "$src" --lto thin --opt 3
        else
            "$BLOOD" build bloodfetch.main -o "$src" --lto thin --opt 3
        fi
    )
fi

install -d "$FINAL_DIR"
tmp_dest=$FINAL_DIR/.bloodfetch.tmp.$$
install -m 0755 "$src" "$tmp_dest"
mv -f -- "$tmp_dest" "$FINAL_DIR/bloodfetch"
tmp_dest=

printf 'Installed bloodfetch to %s/bloodfetch\n' "$FINAL_DIR"
