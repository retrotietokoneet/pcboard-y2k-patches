#!/usr/bin/env python3
"""Revalidate PPE alternate-user saves in the experimental DOS UID build."""
import argparse
from importlib import import_module
from pathlib import Path

replace_once = import_module("apply-user-date-policy").replace_once


def apply(main):
    paths = [main / "SOURCE" / name for name in ("USERS/USERS.C", "H/USERS.H", "PPL/SCREXEC.CPP")]
    inputs = [path.read_bytes() for path in paths]
    users, header, script = [data.replace(b"\r\n", b"\n") for data in inputs]
    users = replace_once(users, b"int LIBENTRY gettemprecord(long RecNo) {", b"""/*
 * A zero UID requests a snapshot. A save must still target that UID and
 * the same info record and deletion state. Return with lifecycle held.
 */
int LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid) {
  char Name[26];
  URead Record;
  unsigned long Uid;
  int Lifecycle;

  if (RecNo < 1 || RecNo > 0x7fffffffL / sizeof(URead))
    return -1;
  Lifecycle = pcb_user_lock(PcbData.UsrFile);
  if (Lifecycle < 0)
    return -1;

  if (RecNo <= numrecs(UsersFile,sizeof(URead)) &&
      readusersfile((RecNo-1)*sizeof(URead),&Record) == 0) {
    memcpy(Name,Record.Name,25);
    Name[25] = 0;
    stripright(Name,' ');
    if (pcb_user_maintenance_uid(PcbData.UsrFile,Name,&Uid)) {
      if (*ExpectedUid == 0 && gettemprecord(RecNo) == 0) {
        *ExpectedUid = Uid;
        return Lifecycle;
      }
      if (*ExpectedUid == Uid &&
          memcmp(Record.Name,TempRead->Name,25) == 0 &&
          Record.RecNum == TempRead->RecNum &&
          Record.DeleteFlag == TempRead->DeleteFlag)
        return Lifecycle;
    }
  }
  pcb_user_unlock(Lifecycle);
  return -1;
}

int LIBENTRY gettemprecord(long RecNo) {""", paths[0])
    prototype = b"int      LIBENTRY gettemprecord(long RecNo);"
    header = replace_once(header, prototype, prototype +
                          b"\nint      LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid);", paths[1])
    script = replace_once(script, b'#include\t"exec.hpp"', b"""#include\t"exec.hpp"

#ifndef LIB
#include "USRLIFE.H"

// An executing PPE owns the node's single TempRead buffer while it is allocated.
static unsigned long alternateUserUid;

class AlternateUserLock {
    int handle;
    bool permitted;

public:
    AlternateUserLock(long slot) : handle(-1), permitted(TRUE) {
        if (slot > 0 && slot != Status.UserRecNo) {
            if (alternateUserUid && TempRead != NULL)
                handle = lockaltuserrecord(slot,&alternateUserUid);
            permitted = handle >= 0;
        }
    }
    ~AlternateUserLock() {
        if (held())
            pcb_user_unlock(handle);
    }
    bool allowed() const { return permitted; }
    bool held() const { return handle >= 0; }
};
#endif""", paths[2])
    script = replace_once(script, b"\t\tif (gettemprecord(user) != 0)\t\t\t\t\t\t  return;", b"""#ifndef LIB
        alternateUserUid = 0;
        int lifecycle = lockaltuserrecord(user,&alternateUserUid);
        if (lifecycle < 0 || !pcb_user_unlock(lifecycle)) {
            err = TRUE;
            return;
        }
#else
        if (gettemprecord(user) != 0) return;
#endif""", paths[2])
    script = replace_once(script, b"""\tswitch (lastUserGot)
\t{
\t\tcase NO_USER_GOT:""", b"""#ifndef LIB
    AlternateUserLock alternateLock(lastUserGot);
    if (!alternateLock.allowed()) {
        err = TRUE;
        return;
    }
#endif
\tswitch (lastUserGot)
\t{
\t\tcase NO_USER_GOT:""", paths[2])
    script = replace_once(script, b"""\tif (*lastKW == '\\0') return;

\tchar\t * strBuf;""", b"""\tif (*lastKW == '\\0') return;

#ifndef LIB
    const bool conferenceWrite = token == TOK_TPACPUT || token == TOK_TPACWRITE;
    const bool writing = conferenceWrite || token == TOK_TPAPUT || token == TOK_TPAWRITE;
    AlternateUserLock alternateLock(writing ? lastUserGot : NO_USER_GOT);
    if (!alternateLock.allowed() ||
        (alternateLock.held() && conferenceWrite &&
         (unsigned long)tmpInteger.values.vINTEGER >= PcbData.NumAreas)) {
        err = TRUE;
        return;
    }
#endif

    int writeResult = 0;
\tchar\t * strBuf;""", paths[2])
    for call in (b"puttparec", b"puttpaconfrec"):
        if script.count(b"\t\t\t" + call + b"(") != 2:
            raise ValueError(f"Expected two TPA write calls in {paths[2]}")
        script = script.replace(b"\t\t\t" + call + b"(", b"\t\t\twriteResult = " + call + b"(")
    script = replace_once(script, b"""\tfree(strBuf);
}

\t/*--------------------------------------------------------------------*/

#define getUserVar""", b"""\tfree(strBuf);
#ifndef LIB
    if (alternateLock.held()) {
        // The legacy conference writer leaves the bytes buffered in USERS.INF.
        if (conferenceWrite && dosflush(&DosUsersInfFile) == -1)
            err = TRUE;
        if (writeResult == -1)
            err = TRUE;
    }
#endif
}

\t/*--------------------------------------------------------------------*/

#define getUserVar""", paths[2])
    for path, original, source in zip(paths, inputs, (users, header, script)):
        path.write_bytes(source.replace(b"\n", b"\r\n") if b"\r\n" in original else source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("main_source", type=Path, metavar="MAIN")
    apply(parser.parse_args().main_source)
