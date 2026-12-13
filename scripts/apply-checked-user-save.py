#!/usr/bin/env python3
"""Expose a checked legacy user save for the DOS last-on update."""
from pathlib import Path
import sys


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"Unexpected user save patch location: {old!r}")
    return source.replace(old, new, 1)


def update_users(source):
    source = replace_once(
        source, b"static bool _NEAR_ LIBENTRY checkdirtyrec(",
        b"static int _NEAR_ LIBENTRY checkdirtyrec(",
    )
    source = replace_once(source, b"""    if (doslockcheck(UsersFile,Offset,sizeof(URead)) == -1)
      return(FALSE);

    /* check""", b"""    if (doslockcheck(UsersFile,Offset,sizeof(URead)) == -1)
      return -1;

    /* check""")
    source = replace_once(source, b"""    if (readusersfile(Offset,&OnDisk) == -1)
      return(FALSE);""", b"""    if (readusersfile(Offset,&OnDisk) == -1) {
      unlock(UsersFile,Offset,sizeof(URead));
      return -1;
    }""")
    start = source.index(b"void LIBENTRY puttemprecord(")
    end = source.index(b"\n#pragma warn +par", start)
    body = source[start:end].replace(b"bool  Dirty;", b"int   Dirty;")
    body = replace_once(body, b"    Dirty = FALSE;\n", b"    Dirty = FALSE;\n  if (Dirty < 0)\n    return;\n")
    source = source[:start] + body + source[end:]
    start = source.index(b"void LIBENTRY putuserrecord(")
    end = source.index(b"\n#pragma warn +par", start)
    body = source[start:end].replace(
        b"void LIBENTRY putuserrecord", b"int LIBENTRY putuserrecordchecked"
    ).replace(b"bool  Dirty;", b"int   Dirty, Result = -1;").replace(b"return;", b"return -1;")
    body = replace_once(body, b"""  if (putuserinfrecord""", b"""  if (Dirty < 0)
    return -1;

  if (putuserinfrecord""")
    body = replace_once(body, b"""    writeusersfile(Offset,&UsersRead);  /*lint !e534 */

  if (PcbData.Network)
    unlock(UsersFile,Offset,sizeof(URead));
}""", b"""    Result = writeusersfile(Offset,&UsersRead);

  if (Result == 0 && doscommit(UsersFile) != 0)
    Result = -1;
  if (PcbData.Network && unlock(UsersFile,Offset,sizeof(URead)) != 0)
    Result = -1;
  return Result;
}

void LIBENTRY putuserrecord(dirtytype Flag) {
  putuserrecordchecked(Flag);
}""")
    return source[:start] + body + source[end:]


def apply(main):
    paths = [main / "SOURCE" / name for name in ("USERS/USERS.C", "H/USERS.H", "MAIN/RECYCLE.C")]
    inputs = [path.read_bytes() for path in paths]
    users, header, recycle = [data.replace(b"\r\n", b"\n") for data in inputs]
    users = update_users(users)
    header = replace_once(header, b"void     LIBENTRY putuserrecord(dirtytype Flag);",
                          b"void     LIBENTRY putuserrecord(dirtytype Flag);\n"
                          b"int      LIBENTRY putuserrecordchecked(dirtytype Flag);")
    recycle = replace_once(recycle, b"    putuserrecord(CHECKDIRTY);",
                           b'    if (putuserrecordchecked(CHECKDIRTY) != 0)\n'
                           b'      writelog("USERS: session update failed", SPACERIGHT);')
    for path, before, after in zip(paths, inputs, (users, header, recycle)):
        path.write_bytes(after.replace(b"\n", b"\r\n") if b"\r\n" in before else after)


if __name__ == "__main__":
    apply(Path(sys.argv[1]))
