#!/usr/bin/env python3
"""Record or verify a source build's link inputs and check its executable."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from dos_mz import validate_exe


def normalized_omf_hash(data, raw_hash):
    if data[:1] not in (b"\x80", b"\x82"):
        return raw_hash

    digest = hashlib.sha256()
    offset = 0
    while offset < len(data):
        size = int.from_bytes(data[offset + 1:offset + 3], "little")
        end = offset + 3 + size
        if not size or end > len(data):
            return raw_hash
        record = data[offset:end]
        if record[-1] and sum(record) & 0xFF:
            return raw_hash
        stamp = None
        if record[:1] == b"\x88":
            # Borland source comment: version, Pascal path, DOS timestamp.
            if len(record) >= 13 and record[4:6] == b"\xe8\x01" and record[6] == len(record) - 12:
                stamp = len(record) - 5
            # Borland dependency comment: DOS timestamp, Pascal path.
            elif len(record) >= 12 and record[4] == 0xE9 and record[9] == len(record) - 11:
                stamp = 5
        if stamp is not None:
            record = bytearray(record)
            record[stamp:stamp + 4] = bytes(4)
            record[-1] = -sum(record[:-1]) & 0xFF
        digest.update(record)
        offset = end
    if record[0] not in (0x8A, 0x8B):
        return raw_hash
    return digest.hexdigest()


def main(run, response, verify=False):
    drive = run / "c"
    source = drive / "FULL/PCBSRCV/014/MAIN"
    out = run / "link"
    paths = ["OBJ/BC31/C0L.OBJ"]
    for file in (response.replace("\\", "/"), "153/LIBSBC31.RES"):
        content = (source / file).read_text().upper()
        paths.extend(path.replace("\\", "/") for path in
                     re.findall(r"[^\s+]+\.(?:OBJ|LIB)\b", content))

    inputs = {}
    normalized = {}
    for name in paths:
        path = (drive / name[3:] if name.startswith("C:/") else source / name).resolve()
        data = path.read_bytes()
        if not data:
            raise ValueError(f"Empty link input: {path}")
        input_name = path.relative_to(drive).as_posix()
        raw_hash = hashlib.sha256(data).hexdigest()
        inputs[input_name] = raw_hash
        if not verify:
            normalized[input_name] = (normalized_omf_hash(data, raw_hash) if path.suffix.upper() == ".OBJ"
                                      else raw_hash)
    if verify:
        saved = json.loads((out / "inputs.json").read_text())
        if not isinstance(saved, dict) or list(saved) != list(inputs):
            raise ValueError(f"{run}: link input order or paths differ from link/inputs.json")
        for name, checksum in inputs.items():
            if checksum != saved[name]:
                raise ValueError(f"{run}: link input changed since the base build: {name}")
    else:
        (out / "inputs.json").write_text(json.dumps(inputs, indent=2) + "\n")
        (out / "inputs-normalized.json").write_text(json.dumps(normalized, indent=2) + "\n")

    lines = (out / "LINK.LOG").read_bytes().splitlines()
    if len(lines) != 1 or not lines[0].startswith(b"Turbo Link  Version 5.1"):
        raise ValueError(f"Unexpected TLINK diagnostics in {out / 'LINK.LOG'}")
    if response in ("Y2KLINK.RES", "USRLINK.RES", "H32LINK.RES"):
        link_map = (out / "PCBOARD.MAP").read_bytes()
        if b"DATESTR_TEXT" not in link_map or b"datestr(unsigned char far*)" not in link_map:
            raise ValueError("Corrected DATESTR missing from link map")
    exe = out / "PCBOARD.EXE"
    validate_exe(exe)
    if response == "H32LINK.RES":
        for name in ("H32INIT", "H32MIG", "H32CHK", "H32REC"):
            validate_exe(run / "h32-tools" / f"{name}.EXE")
    if verify:
        print(f"Verified {len(inputs)} base link inputs")
    else:
        print(f"{len(inputs)} link inputs\n{hashlib.sha256(exe.read_bytes()).hexdigest()}  {exe}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="compare against the saved raw input manifest")
    parser.add_argument("run", type=Path)
    parser.add_argument("response")
    args = parser.parse_args()
    try:
        main(args.run.resolve(), args.response, args.verify)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Source build audit failed: {error}\n")
