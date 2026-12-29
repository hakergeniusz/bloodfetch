#!/bin/sh
# Build and install bloodfetch.
#
# Local checkout:
#   ./install.sh [options]
#
# One-liner:
#   curl -fsSL https://hakergeniusz.github.io/bloodfetch/install.sh | sh
#
# Options work when piped too (use `sh -s --` so `sh` does not eat them):
#   curl -fsSL https://hakergeniusz.github.io/bloodfetch/install.sh \
#     | sh -s -- --prefix "$HOME/.local"
set -eu

REPO='hakergeniusz/bloodfetch'
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" 2>/dev/null && pwd || pwd)
BLOOD=${BLOOD:-blood}
PREFIX=${PREFIX:-"$HOME/.local"}
BINDIR=${BINDIR:-}
NO_BUILD=0
VERSION=${VERSION:-}

usage() {
    cat <<EOF
Usage: ./install.sh [options]

Build bloodfetch and install it to a bin directory. When run from a source
checkout the local tree is built; when piped via curl the source archive is
downloaded from GitHub first.

Options:
  --prefix DIR     Installation prefix (default: \$HOME/.local)
  --bin-dir DIR    Directory for the binary (default: \$prefix/bin)
  --version TAG    Build a source tag/branch instead of main (default: main)
  --no-build       Install an existing ./bloodfetch without rebuilding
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
        --prefix=*)
            PREFIX=${1#*=}
            shift
            ;;
        --bin-dir)
            [ "$#" -ge 2 ] || { printf '%s\n' "error: --bin-dir requires a directory" >&2; exit 2; }
            BINDIR=$2
            shift 2
            ;;
        --bin-dir=*)
            BINDIR=${1#*=}
            shift
            ;;
        --version)
            [ "$#" -ge 2 ] || { printf '%s\n' "error: --version requires a tag or branch" >&2; exit 2; }
            VERSION=$2
            shift 2
            ;;
        --version=*)
            VERSION=${1#*=}
            shift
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
        rm -rf -- "$work"
    fi
}
trap cleanup EXIT INT TERM

local_tree=0
if [ -f "$SCRIPT_DIR/package.blood" ] && [ -f "$SCRIPT_DIR/src/main.blood" ] && [ -f "$SCRIPT_DIR/src/gio_shim.c" ]; then
    local_tree=1
fi

if [ "$NO_BUILD" -eq 1 ]; then
    src=$SCRIPT_DIR/bloodfetch
    [ -x "$src" ] || { printf 'error: %s not found or not executable; build it first or omit --no-build\n' "$src" >&2; exit 1; }
else
    command -v "$BLOOD" >/dev/null 2>&1 || { printf 'error: blood compiler not found: %s\n' "$BLOOD" >&2; exit 1; }
    work=$(mktemp -d "${TMPDIR:-/tmp}/bloodfetch-install.XXXXXX")
    src=$work/bloodfetch
    build_dir=$SCRIPT_DIR
    if [ "$local_tree" -eq 0 ]; then
        command -v curl >/dev/null 2>&1 || { printf '%s\n' 'error: curl is required to download the bloodfetch source' >&2; exit 1; }
        command -v tar >/dev/null 2>&1 || { printf '%s\n' 'error: tar is required to extract the bloodfetch source' >&2; exit 1; }
        ref=${VERSION:-main}
        case "$ref" in
            main) archive_url="https://github.com/${REPO}/archive/refs/heads/main.tar.gz" ;;
            *) archive_url="https://github.com/${REPO}/archive/refs/tags/${ref}.tar.gz" ;;
        esac
        archive=$work/source.tar.gz
        build_dir=$work/src
        printf 'Downloading bloodfetch source (%s)...\n' "$ref"
        curl -fsSL --retry 3 --retry-delay 1 -o "$archive" "$archive_url" \
            || { printf 'error: could not download %s\n' "$archive_url" >&2; exit 1; }
        mkdir -p "$build_dir"
        tar -xzf "$archive" -C "$build_dir" --strip-components=1 \
            || { printf 'error: could not extract %s\n' "$archive" >&2; exit 1; }
    fi
    printf 'Building bloodfetch...\n'
    (
        cd "$build_dir"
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
if [ -z "${DESTDIR:-}" ]; then
    case ":${PATH:-}:" in
        *":$BINDIR:"*) ;;
        *) printf 'Note: %s is not in PATH; add it with: export PATH="%s:$PATH"\n' "$BINDIR" "$BINDIR" ;;
    esac
fi
