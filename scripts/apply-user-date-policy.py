#!/usr/bin/env python3
"""Apply the original last-on date guard to a local v0.014 source tree."""
from pathlib import Path
import sys


def replace_once(source, old, new, path):
    if source.count(old) != 1:
        raise ValueError(f"Expected one patch location in {path}")
    return source.replace(old, new, 1)


def apply(main):
    changes = {
        "MAIN/RECYCLE.C": (
            (
                "    memcpy(UsersData.LastTimeOn,timestr2(Str),5);\n"
                "    UsersData.LastTimeOn[5] = 0;\n"
                "    UsersData.LastDateOn    = getjuliandate();\n"
                "    if (Status.JulianLogonDate < UsersData.LastDateOn)",
                "    if (pcb_date32_user_serial(evjd_today(),&UsersData.LastDateOn)) {\n"
                "      memcpy(UsersData.LastTimeOn,timestr2(Str),5);\n"
                "      UsersData.LastTimeOn[5] = 0;\n"
                "    }\n"
                "    if (Status.JulianLogonDate < getjuliandate())",
            ),
        ),
        "USERS/USERS.C": (
            (
                "  UsersData.LastDateOn        = Status.JulianLogonDate;",
                "  UsersData.LastDateOn        = 0;\n"
                "  pcb_date32_user_serial(evjd_today(),&UsersData.LastDateOn);",
            ),
            (
                "  memcpy(UsersData.LastTimeOn,Status.LogonTime,5);",
                '  memcpy(UsersData.LastTimeOn,UsersData.LastDateOn ? Status.LogonTime : "00:00",5);',
            ),
        ),
        "USERS/USRMAINT.C": (
            (
                "  TempData->LastDateOn       = Status.JulianLogonDate;",
                "  pcb_date32_user_serial(evjd_today(),&TempData->LastDateOn);",
            ),
        ),
    }
    results = {}
    for name, edits in changes.items():
        path = main / "SOURCE" / name
        source = path.read_bytes().decode("latin1")
        newline = "\r\n" if "\r\n" in source else "\n"
        source = source.replace("\r\n", "\n")
        source = replace_once(
            source, '#include "project.h"',
            '#include "project.h"\n#include "PCBDATE.H"\n#include "EVTJD.H"', path,
        )
        for old, new in edits:
            source = replace_once(source, old, new, path)
        results[path] = source.replace("\n", newline).encode("latin1")
    for path, source in results.items():
        path.write_bytes(source)


if __name__ == "__main__":
    apply(Path(sys.argv[1]))
