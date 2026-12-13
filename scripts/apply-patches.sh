#!/usr/bin/env bash
# Apply the six Y2K source patches to an extracted PCBoard 15.3 v0.014 tree
# and verify each result by SHA-256. ZIP-free: the only upstream-derived
# material this repository carries is the six unified diffs in patches/.
#
# Usage: apply-patches.sh <dir>/PCBSRCV
#
# The tree must be a freshly extracted v0.014 source tree (see scripts/setup.sh).
# Each patched file's pre-patch and post-patch SHA-256 is checked so a build
# cannot proceed on an unexpected base or produce an unexpected result.
set -euo pipefail

tree="${1:?Usage: apply-patches.sh <dir>/PCBSRCV}"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
patches="$here/../patches"

# post-patch result hashes (these are the canonical patched files)
declare -A RESULT=(
  [DATESTR.C]=9b4c85bebcd3993b3d3dd7a039125d73894118be8d537d633ab6d4e251696544
  [EVENT.C]=da4d34459ae091ddb9c79a2879332934ff4b2ddcc1b819f78251574424c5fac0
  [EVALP.CPP]=759274f983782dcfedcc866a7411c34916e7712a1cec8eef2b4e267018632440
  [NEWSCR.CPP]=915eaf5c18062d01ef06219c7cb1157c81baedcaf3157a44e757bcbd0203b9f8
  [VAR.CPP]=81c9385284e8af1d58fe7b86616e8423310ea692580010f1dddbab2f7d66e8d8
  [VAR.HPP]=9ee2141af69cc716197106c1308a0aab6a50c1e47705435dbd47439fb0554bbe
)
# pre-patch base hashes (the stock v0.014 files the patches expect)
declare -A BASE=(
  [DATESTR.C]=a4866eac2470ca9d6d543e95abbfb196d90ecf19f70ebb6d81bca295b8af5861
  [EVENT.C]=a6efe7329a1434b01c5e0afe590df6d03a31e166f28bf9c7c234008f884954e8
  [EVALP.CPP]=a2925f9d39aeb5cc5f5cb8c9e1430668dc7508e77008fd13bcfda83a2e2e0457
  [NEWSCR.CPP]=6a3dbb17864825809a27ce9799364543afd8f9f566242d507e3ab044e077a9e9
  [VAR.CPP]=a6390b2624b93c91d91f40ce38494ab02d316b79a13c046340c7cba6b7217ed3
  [VAR.HPP]=27e8b38a59550ef309d1f9081a29c077a5aa24522e32f6784610fff583f8c07a
)
# target paths inside the extracted tree
declare -A TARGET=(
  [DATESTR.C]='000/LIB/SOURCE/SCREEN/DATESTR.C'
  [EVENT.C]='014/MAIN/SOURCE/MAIN/EVENT.C'
  [EVALP.CPP]='014/MAIN/SOURCE/PPL/EVALP.CPP'
  [NEWSCR.CPP]='014/MAIN/SOURCE/PPL/NEWSCR.CPP'
  [VAR.CPP]='014/MAIN/SOURCE/PPL/VAR.CPP'
  [VAR.HPP]='014/MAIN/SOURCE/H/VAR.HPP'
)

apply_one() {
  local name="$1"
  local file="$tree/$(dirname "${TARGET[$name]}")"
  local path="$tree/${TARGET[$name]}"
  mkdir -p "$file"
  if [ "$(sha256sum "$path" | awk '{print $1}')" != "${BASE[$name]}" ]; then
    echo "base $name: unexpected pre-patch hash; refusing to patch" >&2
    return 1
  fi
  # patch -p0 against the basename-only diff header
  if ! patch -p0 --no-backup-if-mismatch --silent "$path" < "$patches/$name.patch"; then
    echo "patch $name: did not apply cleanly" >&2
    return 1
  fi
  if [ "$(sha256sum "$path" | awk '{print $1}')" != "${RESULT[$name]}" ]; then
    echo "patch $name: result hash mismatch after applying" >&2
    return 1
  fi
  echo "applied $name (verified)"
}

for name in DATESTR.C EVENT.C EVALP.CPP NEWSCR.CPP VAR.CPP VAR.HPP; do
  apply_one "$name"
done
echo "All six Y2K patches applied and verified."
