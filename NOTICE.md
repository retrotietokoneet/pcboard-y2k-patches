# NOTICE

## Purpose

These patches let PCBoard 15.3 BBS software run into the year 2200 and
beyond. PCBoard 15.3 was released in 1996 by Clark Development, which
closed in July 1997. The software's own 16-bit Julian date serial wraps
on 2079-06-06. This project fixes the calendar arithmetic across
1980–2199 (and beyond, where the interfaces allow it) so that future
generations can keep running PCBoard 15.3. It is a preservation and
archival project, not a commercial product.

## What this repository is

- **Patches only.** The `patches/` scripts modify a PCBoard 15.3 v0.014
  source tree that you must acquire separately. See `README.md` for where
  to obtain it and how to place it at the repository root.
- **No binaries, no prebuilt executables.** Nothing compiled is
  distributed here.
- **External dependencies are not in this repository.** The v0.014
  source ZIP and the recovery package (`PCBD157U.ZIP`) are ignored by
  `.gitignore`. You download them yourself; see `README.md`.

## Upstream material in the patches

The patch scripts contain small anchors of PCBoard 15.3 v0.014 source
text — the `old` argument of each `replace_once` call — used to locate
each change in the source tree. A separate audit counted these: roughly
twelve consecutive-line pairs and a small number of one-to-three-line
anchors across the scripts. This is the minimum needed to apply each
change to a local copy. The patches do not reproduce the PCBoard source.

These upstream fragments are subject to the original PCBoard 15.3 license
terms. The author of these patches does **not** hold a source-code
license for PCBoard and has **not** secured a redistribution right for
them. They are included only as the smallest text needed to apply the
changes to a PCBoard 15.3 v0.014 source tree that you own or can lawfully
obtain.

## Non-commercial intent

These patches are released for data archaeology, preservation, research,
and personal use. They are **not intended for commercial use**. The
author does not claim or grant any commercial right.

## No warranty and liability waiver

These patches are provided **as-is**, without warranty of any kind,
express or implied. The author disclaims all warranties, including
merchantability, fitness for a particular purpose, and non-infringement.
The author is **not liable** for any damage, data loss, or cost
resulting from the use or inability to use these patches. Use them at
your own risk, on a copy you can afford to lose.

## Takedown

PCBoard 15.3 remains the property of its original rights holders. If a
rights holder of PCBoard 15.3 v0.014 requests removal, the upstream
fragments in the patches — and, if requested, the patches themselves —
will be removed. Please contact the repository owner to report a concern.

## Licensing

The original material in this repository (the patch scripts, build
scripts, documentation, and synthetic test fixtures) is dedicated to the
public domain under CC0 1.0 Universal, except for the upstream fragments
described above, which are excluded. See `LICENSE`.
