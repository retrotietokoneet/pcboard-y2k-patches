#!/usr/bin/env bash
# Prepare the external build inputs: DOSBox-X, Borland C++ 3.1, and the
# released PCBoard 15.3 v0.014 source tree. The project's own source files
# already live in src/ (committed); this only fetches and verifies inputs.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cache="${PCBOARD_CACHE:-$root/.cache/pcboard}"
work="$root/.work"

if [[ "$(uname -s):$(uname -m)" != Linux:x86_64 ]]; then
    echo "This setup requires Linux x86_64." >&2
    exit 1
fi

mkdir -p "$cache" "$work/tools" "$work/BC31" "$work/source"
cache="$(cd "$cache" && pwd)"
temp="$(mktemp -d "$cache/.setup.XXXXXX")"
trap 'rm -rf -- "$temp"' EXIT

fetch() {
    local name="$1" url="$2" sha="$3"
    if [[ ! -f "$cache/$name" ]]; then
        curl --fail --location --silent --show-error --retry 2 \
            --connect-timeout 20 --max-time 300 "$url" --output "$temp/$name"
        printf '%s  %s\n' "$sha" "$temp/$name" | sha256sum --check --status
        mv -- "$temp/$name" "$cache/$name"
    fi
    if ! printf '%s  %s\n' "$sha" "$cache/$name" | sha256sum --check --status; then
        echo "Checksum mismatch: $cache/$name" >&2
        return 1
    fi
}

app=DOSBox-X-2026.10.01-anylinux-x86_64.AppImage
source_zip=pcboard15.3sourcev0.014.zip
fetch "$app" "https://github.com/pkgforge-dev/DOSBox-X-AppImage/releases/download/2026.10.01%402026-11-01_1793557655/$app" \
    057aaa93dc3e231e92d9eaf64f1dd474b8d36c64edabec2176399b86b9018f1a
fetch BCPP31.ZIP https://archive.org/download/bcpp31/BCPP31.ZIP \
    ceaa8852dd2ee33aedd471595051931bf96b44efee2aa2cd3706e41e38426f84
fetch "$source_zip" "https://www.pcboard.be/dl/$source_zip" \
    ac0b182470e8862c31aa3a17131ef5dc224c05948b808cc187059abb3513ca8f

install -m 0755 "$cache/$app" "$work/tools/$app"
unzip -qn "$cache/BCPP31.ZIP" -d "$work/BC31"
# Extract the released source tree into .work/source (not src/, which holds the
# project's own files). 014/ and LIB/ are the build tree; the 000 DATESTR base
# is extracted by build-from-source.sh on demand.
unzip -qn "$cache/$source_zip" 'PCBSRCV/014/*' 'LIB/*' -d "$work/source"
test -f "$work/BC31/BIN/BCC.EXE"
test -f "$work/BC31/BIN/TLINK.EXE"
test -f "$work/source/PCBSRCV/014/LIB/SOURCE/MISC/SUBST.C"
printf 'DOSBox-X: %s\nBorland: %s\nSource: %s\n' \
    "$work/tools/$app" "$work/BC31" "$work/source/PCBSRCV/014"
