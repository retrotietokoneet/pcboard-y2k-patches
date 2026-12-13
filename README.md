# PCBoard 15.3 Y2K patches

This repository publishes the source changes that extend the 1998-era
PCBoard BBS to run past the year 2000, as a **data-archaeology and
preservation** release. It contains **only** the project's own source files
and the minimal set of unified diffs that patch the publicly available
upstream source. The wholesale upstream source is **not** redistributed here;
the six patched upstream files are rebuilt by applying `patches/` on top of
the released v0.014 source you obtain yourself.

See [`NOTICE.md`](./NOTICE.md) for the mission, non-commercial intent,
warranty disclaimer, and takedown-on-request policy, and [`LICENSE`](./LICENSE)
for the license that applies to the original material in this repository.

## What is published, and what is not

- **Published:** the project's own source files in `src/` (flat layout),
  the six unified diffs in `patches/`, the build scripts, and the
  verification harness.
- **Not published:** the full upstream PCBoard 15.3 source. You download it
  yourself from the links below. The six `patches/` diffs contain only the
  changed hunks (context lines and line numbers), not the upstream files.
- **Not required:** no local recovery ZIP. Every input the build needs is
  either published here or fetched by `scripts/setup.sh`.

## External inputs (downloaded by `scripts/setup.sh`)

| Input | Source | SHA-256 |
| --- | --- | --- |
| DOSBox-X AppImage | pkgforge-dev release `2026.10.01` | `057aaa93dc3e231e92d9eaf64f1dd474b8d36c64edabec2176399b86b9018f1a` |
| Borland C++ 3.1 | `https://archive.org/download/bcpp31/BCPP31.ZIP` | `ceaa8852dd2ee33aedd471595051931bf96b44efee2aa2cd3706e41e38426f84` |
| PCBoard 15.3 source v0.014 | `https://www.pcboard.be/dl/pcboard15.3sourcev0.014.zip` | `ac0b182470e8862c31aa3a17131ef5dc224c05948b808cc187059abb3513ca8f` |

All three are fetched and checksum-verified automatically. The Borland and
source downloads are large; set `PCBOARD_CACHE` to reuse a directory of
previously downloaded packages.

## Build (Linux x86_64)

```sh
bash scripts/setup.sh            # download + verify DOSBox-X, Borland C++ 3.1, v0.014
bash scripts/build-from-source.sh
```

`build-from-source.sh` extracts a fresh `014/*` and `LIB/*` tree, applies
the six patches in place (verifying each base and result by SHA-256), copies
the project's own files from `src/` into the tree, compiles the changed
modules, and links with TLINK 5.1 through DOSBox-X. For the separate H32
scheduler mode, pass `--event-h32`:

```sh
bash scripts/build-from-source.sh --event-h32
```

Optional opt-in user sidecars (no ZIP):

```sh
bash scripts/build-experimental-users.sh /path/to/guarded-run
```

An AI assistant can drive this end to end using the
[`pcboard-build`](./.agents/skills/pcboard-build/SKILL.md) skill.

## The six patches

Each diff in `patches/` applies with `patch -p0` (basename-only headers,
CRLF preserved) against the exact pre-patch file and reproduces the
canonical post-patch file byte for byte, verified by `scripts/apply-patches.sh`.

| Patch | Target in the extracted tree | Base SHA-256 | Result SHA-256 |
| --- | --- | --- | --- |
| `DATESTR.C.patch` | `PCBSRCV/000/LIB/SOURCE/SCREEN/DATESTR.C` | `a4866eac2470ca9d6d543e95abbfb196d90ecf19f70ebb6d81bca295b8af5861` | `9b4c85bebcd3993b3d3dd7a039125d73894118be8d537d633ab6d4e251696544` |
| `EVENT.C.patch` | `PCBSRCV/014/MAIN/SOURCE/MAIN/EVENT.C` | `a6efe7329a1434b01c5e0afe590df6d03a31e166f28bf9c7c234008f884954e8` | `da4d34459ae091ddb9c79a2879332934ff4b2ddcc1b819f78251574424c5fac0` |
| `EVALP.CPP.patch` | `PCBSRCV/014/MAIN/SOURCE/PPL/EVALP.CPP` | `a2925f9d39aeb5cc5f5cb8c9e1430668dc7508e77008fd13bcfda83a2e2e0457` | `759274f983782dcfedcc866a7411c34916e7712a1cec8eef2b4e267018632440` |
| `NEWSCR.CPP.patch` | `PCBSRCV/014/MAIN/SOURCE/PPL/NEWSCR.CPP` | `6a3dbb17864825809a27ce9799364543afd8f9f566242d507e3ab044e077a9e9` | `915eaf5c18062d01ef06219c7cb1157c81baedcaf3157a44e757bcbd0203b9f8` |
| `VAR.CPP.patch` | `PCBSRCV/014/MAIN/SOURCE/PPL/VAR.CPP` | `a6390b2624b93c91d91f40ce38494ab02d316b79a13c046340c7cba6b7217ed3` | `81c9385284e8af1d58fe7b86616e8423310ea692580010f1dddbab2f7d66e8d8` |
| `VAR.HPP.patch` | `PCBSRCV/014/MAIN/SOURCE/H/VAR.HPP` | `27e8b38a59550ef309d1f9081a29c077a5aa24522e32f6784610fff583f8c07a` | `9ee2141af69cc716197106c1308a0aab6a50c1e47705435dbd47439fb0554bbe` |

> **Note on DATESTR.** Its pre-patch base is the `000/` tree's
> `SCREEN/DATESTR.C`, not the `014/` one; the two differ only in
> `#include` ordering. `build-from-source.sh` extracts the `000/` base on
> demand, and `apply-patches.sh` checks it before patching.

## Verification

- `scripts/apply-patches.sh` verifies every patch's pre-patch base and
  post-patch result by SHA-256; a mismatch refuses to patch.
- `src-inputs.sha256` lists the SHA-256 of every `src/` member.
- `release-builds.sha256` records the canonical executable hashes. The
  guarded Y2K link reproduces `guarded/link/PCBOARD.EXE` at
  `7bef8ba145ad1b3096416a9ce45d5165af5c02ad32e9977e6508b91c996af5c5`
  (147-input fixed-clock reference) byte for byte.
- `scripts/audit-source-build.py` and `scripts/dos_mz.py` check link inputs
  and the MZ image of every produced executable.

## Layout

```
patches/        six unified diffs (upstream-derived changes)
src/            project's own source files (flat)
scripts/        setup, build, patch, and verification scripts
tests/dos/      project-owned DOS fixtures used by the user-sidecar build
release-builds.sha256
src-inputs.sha256
LICENSE         CC0-1.0 for the original material, with an upstream carve-out
NOTICE.md       mission, non-commercial intent, no warranty, takedown on request
```
