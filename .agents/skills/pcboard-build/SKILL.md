---
name: pcboard-build
description: Build the PCBoard 15.3 v0.014 Y2K candidate from a clean clone using only the published source, patches, and scripts — no recovery ZIP.
---

This repository is ZIP-free. The upstream-derived changes are the six
unified diffs in `patches/`; the project's own source files are in `src/`
(flat layout). `scripts/setup.sh` downloads the three external inputs and
verifies them by SHA-256; `scripts/build-from-source.sh` builds the guarded
Y2K candidate without any recovery ZIP.

## Prerequisites (Linux x86_64)

`bash`, `python3`, `unzip`, `patch`, `curl`, `sha256sum`. The emulator is
used through a headless AppImage, so no display is needed.

## Step 1: prepare the environment

```sh
bash scripts/setup.sh
```

`setup.sh` fetches, into `PCBOARD_CACHE` (default `.cache/pcboard`):

- **DOSBox-X** AppImage (pkgforge-dev, pinned to
  `057aaa93dc3e231e92d9eaf64f1dd474b8d36c64edabec2176399b86b9018f1a`),
  installed to `.work/tools/`.
- **Borland C++ 3.1** from
  `https://archive.org/download/bcpp31/BCPP31.ZIP`
  (SHA-256 `ceaa8852dd2ee33aedd471595051931bf96b44efee2aa2cd3706e41e38426f84`),
  unpacked to `.work/BC31/`.
- **PCBoard 15.3 v0.014 source** from
  `https://www.pcboard.be/dl/pcboard15.3sourcev0.014.zip`
  (SHA-256 `ac0b182470e8862c31aa3a17131ef5dc224c05948b808cc187059abb3513ca8f`),
  extracted to `.work/source/PCBSRCV` (the `014/` and `LIB/` trees; the
  `000/` DATESTR base is extracted on demand by the build).

Point `PCBOARD_DOSBOX` at an already-extracted DOSBox-X binary to reuse it
across builds and save disk. On hosts without FUSE, run the AppImage with
`APPIMAGE_EXTRACT_AND_RUN=1`.

## Step 2: build the guarded Y2K candidate

```sh
bash scripts/build-from-source.sh
```

The script extracts a fresh `014/*` and `LIB/*` tree, runs
`scripts/apply-patches.sh` to apply the six `patches/` diffs in place
(verifying each pre-patch base and post-patch result by SHA-256), copies the
project's own files from `src/` into the tree, compiles the changed modules
and links with TLINK 5.1 through DOSBox-X. For the separate H32 scheduler
mode, pass `--event-h32`.

```sh
bash scripts/build-from-source.sh --event-h32
```

## Step 3: optional user sidecars

Layer the opt-in DOS user sidecars on a completed guarded run (no ZIP):

```sh
bash scripts/build-experimental-users.sh /path/to/guarded-run
```

## Notes for an AI driver

- Each DOS phase ends its command list with `-c exit` and uses
  `-time-limit <seconds>` so a completed job returns immediately; check the
  `RESULT.OUT` marker, not the emulator's exit status alone.
- A fresh build writes a new run directory under `.work/`; do not delete a
  run directory that produced an accepted executable.
- `release-builds.sha256` records the canonical executable hashes. The
  guarded Y2K link should reproduce `guarded/link/PCBOARD.EXE` at
  `7bef8ba145ad1b3096416a9ce45d5165af5c02ad32e9977e6508b91c996af5c5`, the
  147-input fixed-clock reference, byte for byte.
- `src-inputs.sha256` lists the SHA-256 of every `src/` member as a
  cross-check for anyone re-extracting the project files.
