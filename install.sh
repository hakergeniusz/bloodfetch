#!/bin/sh
# Install bloodfetch from a prebuilt GitHub release or build it from source.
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
SCRIPT_DIR=$(pwd)
SCRIPT_IS_FILE=0
if [ -f "$0" ]; then
    SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" 2>/dev/null && pwd || pwd)
    SCRIPT_IS_FILE=1
fi
BLOOD=${BLOOD:-blood}
PREFIX=${PREFIX:-"$HOME/.local"}
BINDIR=${BINDIR:-}
NO_BUILD=0
VERSION=${VERSION:-}

usage() {
    cat <<EOF
Usage: ./install.sh [options]

Install bloodfetch to a bin directory. When run from a source checkout the
local tree is built. When piped via curl, the matching prebuilt GitHub release
asset is downloaded and verified with SHA-256; if no prebuilt asset is
available, the source archive is downloaded and built with the Blood compiler.

Options:
  --prefix DIR     Installation prefix (default: \$HOME/.local)
  --bin-dir DIR    Directory for the binary (default: \$prefix/bin)
  --version TAG    Release tag or source ref (default: latest release)
  --no-build       Install an existing ./bloodfetch without downloading/building
  -h, --help       Show this help

Environment:
  BLOOD                 Blood compiler command (default: blood)
  BLOOD_PKG_CACHE       Blood package cache directory
  BLOOD_CPU             CPU target for source builds (default compiler target;
                        use generic for pre-AVX2 x86-64)
  BLOODFETCH_FROM_SOURCE  Set to 1 to skip prebuilt assets and build source
  BLOODFETCH_RELEASE_BASE Override the GitHub release download base URL
  DESTDIR               Optional staging directory for package installs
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
if [ "$SCRIPT_IS_FILE" -eq 1 ] && [ -f "$SCRIPT_DIR/package.blood" ] && [ -f "$SCRIPT_DIR/src/main.blood" ] && [ -f "$SCRIPT_DIR/src/gio_shim.c" ]; then
    local_tree=1
fi

variant_dir=
if [ "$NO_BUILD" -eq 1 ]; then
    src=$SCRIPT_DIR/bloodfetch
    [ -x "$src" ] || { printf 'error: %s not found or not executable; build it first or omit --no-build\n' "$src" >&2; exit 1; }
    if [ -d "$SCRIPT_DIR/bloodfetch.d" ]; then
        variant_dir=$SCRIPT_DIR/bloodfetch.d
    fi
else
    work=$(mktemp -d "${TMPDIR:-/tmp}/bloodfetch-install.XXXXXX")
    src=
    prebuilt=0

    if [ "$local_tree" -eq 0 ] && [ "${BLOODFETCH_FROM_SOURCE:-0}" != "1" ] && [ "$VERSION" != "main" ]; then
        platform_suffix=
        case "$(uname -s):$(uname -m)" in
            Linux:x86_64|Linux:amd64) platform_suffix=x86_64-linux-gnu ;;
            Linux:aarch64|Linux:arm64) platform_suffix=aarch64-linux-gnu ;;
        esac

        if [ -n "$platform_suffix" ] && command -v curl >/dev/null 2>&1 && command -v tar >/dev/null 2>&1; then
            tag=
            if [ -n "$VERSION" ] && [ "$VERSION" != "latest" ]; then
                case "$VERSION" in
                    v*) tag=$VERSION ;;
                    *) tag="v$VERSION" ;;
                esac
            else
                page=$(curl -fsSL --max-time 30 -o /dev/null -w '%{url_effective}' "https://github.com/${REPO}/releases/latest" 2>/dev/null || true)
                case "$page" in
                    */tag/*) tag=${page##*/} ;;
                esac
            fi

            if [ -n "$tag" ] && [ "$tag" != "latest" ]; then
                ver=${tag#v}
                asset="bloodfetch-${ver}-${platform_suffix}.tar.gz"
                base=${BLOODFETCH_RELEASE_BASE:-https://github.com/${REPO}/releases/download}
                asset_url="${base%/}/${tag}/${asset}"
                archive=$work/$asset
                sidecar=$archive.sha256

                have_sha=0
                if command -v sha256sum >/dev/null 2>&1; then
                    have_sha=1
                    sha_cmd="sha256sum"
                elif command -v shasum >/dev/null 2>&1; then
                    have_sha=1
                    sha_cmd="shasum -a 256"
                fi

                if [ "$have_sha" -eq 1 ] && \
                   curl -fsSL --retry 3 --retry-delay 1 -o "$archive" "$asset_url" && \
                   curl -fsSL --retry 3 --retry-delay 1 -o "$sidecar" "${asset_url}.sha256"; then
                    if ! (cd "$work" && $sha_cmd -c "$asset.sha256" >/dev/null 2>&1); then
                        printf 'error: SHA-256 verification failed for %s\n' "$asset" >&2
                        exit 1
                    fi
                    mkdir -p "$work/extract"
                    if tar -xzf "$archive" -C "$work/extract"; then
                        candidate=$work/extract/bloodfetch-${ver}/bloodfetch
                        if [ ! -f "$candidate" ]; then
                            candidate=$work/extract/bloodfetch
                        fi
                        if [ -f "$candidate" ]; then
                            src=$candidate
                            candidate_dir=$(dirname -- "$candidate")
                            if [ -d "$candidate_dir/bloodfetch.d" ]; then
                                variant_dir=$candidate_dir/bloodfetch.d
                            fi
                            prebuilt=1
                            printf 'Downloaded bloodfetch %s (%s), SHA-256 verified\n' "$ver" "$platform_suffix"
                        fi
                    fi
                fi
            fi
        fi
    fi

    if [ "$prebuilt" -eq 0 ]; then
        command -v "$BLOOD" >/dev/null 2>&1 || { printf 'error: blood compiler not found: %s\n' "$BLOOD" >&2; exit 1; }
        src=$work/bloodfetch
        build_dir=$SCRIPT_DIR
        if [ "$local_tree" -eq 0 ]; then
            command -v curl >/dev/null 2>&1 || { printf '%s\n' 'error: curl is required to download the bloodfetch source' >&2; exit 1; }
            command -v tar >/dev/null 2>&1 || { printf '%s\n' 'error: tar is required to extract the bloodfetch source' >&2; exit 1; }
            ref=${VERSION:-main}
            if [ "$ref" = "latest" ]; then ref=main; fi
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
fi

install -d "$FINAL_DIR"
tmp_dest=$FINAL_DIR/.bloodfetch.tmp.$$
install -m 0755 "$src" "$tmp_dest"
if [ -n "${variant_dir:-}" ] && [ -d "$variant_dir" ]; then
    install -d "$FINAL_DIR/bloodfetch.d"
    for f in "$variant_dir"/bloodfetch-*; do
        [ -f "$f" ] || continue
        base=${f##*/}
        tmp_var=$FINAL_DIR/bloodfetch.d/.$base.tmp.$$
        install -m 0755 "$f" "$tmp_var"
        mv -f -- "$tmp_var" "$FINAL_DIR/bloodfetch.d/$base"
    done
fi
mv -f -- "$tmp_dest" "$FINAL_DIR/bloodfetch"
tmp_dest=

printf 'Installed bloodfetch to %s/bloodfetch\n' "$FINAL_DIR"
if [ -z "${DESTDIR:-}" ]; then
    case ":${PATH:-}:" in
        *":$BINDIR:"*) ;;
        *) printf 'Note: %s is not in PATH; add it with: export PATH="%s:$PATH"\n' "$BINDIR" "$BINDIR" ;;
    esac
fi
