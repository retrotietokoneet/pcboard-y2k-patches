#!/usr/bin/env python3
"""Protect SYSOP soft-delete and undelete in a DOS UID sidecar build."""
import argparse
from importlib import import_module
from pathlib import Path

replace_once = import_module("apply-user-date-policy").replace_once


def apply(main):
    paths = [main / "SOURCE" / name for name in ("USERS/USERS.C", "USERS/USRMAINT.C", "H/USERS.H")]
    inputs = [path.read_bytes() for path in paths]
    users, maint, header = [data.replace(b"\r\n", b"\n") for data in inputs]
    users = replace_once(users, b'#include "EVTJD.H"', b'''#include "EVTJD.H"
#include "USRLAST.H"
#include "USRLIFE.H"''', paths[0])
    users = replace_once(users, b"void LIBENTRY puttemprecord(long RecNo, dirtytype Flag) {", b'''/* Flag zero captures the UID. A write requires that same UID at this slot. */
unsigned long LIBENTRY userdeleteflag(long RecNo, int Flag, unsigned long ExpectedUid) {
  char Name[26];
  URead Record;
  long Offset;
  int Lifecycle;
  unsigned long Uid = 0, Result = 0;

  if (RecNo <= 1 || RecNo > 0x7fffffffL / sizeof(URead) ||
      (Flag != 0 && ((!ExpectedUid) || (Flag != 'Y' && Flag != 'N'))))
    return 0;
  Lifecycle = pcb_user_lock(PcbData.UsrFile);
  if (Lifecycle < 0)
    return 0;
  if (RecNo <= numrecs(UsersFile,sizeof(URead))) {
    Offset = (RecNo-1) * sizeof(URead);
    if (!PcbData.Network || doslockcheck(UsersFile,Offset,sizeof(URead)) != -1) {
      if (readusersfile(Offset,&Record) == 0 &&
          (Record.DeleteFlag == 'N' || Record.DeleteFlag == 'Y')) {
        memcpy(Name,Record.Name,25);
        Name[25] = 0;
        stripright(Name,' ');
        if (pcb_user_maintenance_uid(PcbData.UsrFile,Name,&Uid)) {
          if (Flag == 0)
            Result = Uid;
          else if (Uid == ExpectedUid) {
            Record.DeleteFlag = (char)Flag;
            Record.PackedFlags.Dirty = TRUE;
            if (Flag == 'Y') {
              Record.SecurityLevel = 0;
              Record.ExpSecurityLevel = 0;
            }
            if (writeusersfile(Offset,&Record) == 0 && doscommit(UsersFile) == 0)
              Result = Uid;
          }
        }
      }
      if (PcbData.Network && unlock(UsersFile,Offset,sizeof(URead)) != 0)
        Result = 0;
    }
  }
  if (!pcb_user_unlock(Lifecycle))
    Result = 0;
  return Result;
}

void LIBENTRY puttemprecord(long RecNo, dirtytype Flag) {''', paths[0])
    header = replace_once(header, b"void     LIBENTRY puttemprecord(long RecNo, dirtytype Flag);",
                          b"unsigned long LIBENTRY userdeleteflag(long RecNo, int Flag, unsigned long ExpectedUid);\n"
                          b"void     LIBENTRY puttemprecord(long RecNo, dirtytype Flag);", paths[2])
    maint = replace_once(maint, b"""      case 'D': if (RecNum > 1) {
                  Str[0] = NoChar;""", b"""      case 'D': if (RecNum > 1) {
                  unsigned long Uid = userdeleteflag(RecNum,0,0);
                  if (!Uid) {
                    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
                    break;
                  }
                  Str[0] = NoChar;""", paths[1])
    maint = replace_once(maint, b"""                  if (Str[0] == YesChar) {
                    TempRead->DeleteFlag       = 'Y';
                    TempRead->SecurityLevel    = 0;
                    TempRead->ExpSecurityLevel = 0;
                    TempRead->PackedFlags.Dirty = TRUE;   /* mark the record as dirty */
                    puttemprecord(RecNum,IGNOREDIRTY);
                  }""", b"""                  if (Str[0] == YesChar && !userdeleteflag(RecNum,'Y',Uid))
                    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);""", paths[1])
    maint = replace_once(maint, b"""      case 'U': if (RecNum > 1) {
                  TempRead->DeleteFlag = 'N';
                  TempRead->PackedFlags.Dirty = TRUE;   /* mark the record as dirty */
                  puttemprecord(RecNum,IGNOREDIRTY);
                }""", b"""      case 'U': if (RecNum > 1) {
                  unsigned long Uid = userdeleteflag(RecNum,0,0);
                  if (!Uid || !userdeleteflag(RecNum,'N',Uid))
                    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
                }""", paths[1])
    for path, original, source in zip(paths, inputs, (users, maint, header)):
        path.write_bytes(source.replace(b"\n", b"\r\n") if b"\r\n" in original else source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("main_source", type=Path, metavar="MAIN")
    apply(parser.parse_args().main_source)
