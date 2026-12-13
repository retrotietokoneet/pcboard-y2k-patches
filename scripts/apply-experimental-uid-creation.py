#!/usr/bin/env python3
"""Wire the opt-in DOS creation intent and UID append into adduserrecord."""
from importlib import import_module
from pathlib import Path
import sys

replace_once = import_module("apply-user-date-policy").replace_once

if __name__ == "__main__":
    path = Path(sys.argv[1])
    original = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in original else b"\n"
    source = original.replace(b"\r\n", b"\n")
    source = replace_once(source, b'#include "EVTJD.H"', b'''#include "EVTJD.H"
#ifdef PCB_UID_CREATE
#include "USRLAST.H"
#include "USRLIFE.H"
#endif''', path)
    offset = source.index(b"long LIBENTRY adduserrecord(")
    end = source.index(b"\n#endif", offset)
    body = source[offset:end]
    edits = (
        (b"  long     UserRecNo;", b"""  long     UserRecNo;
#ifdef PCB_UID_CREATE
  int lifecycle, length;
  char identity[26];
#endif"""),
        (b"  UserRecNo   = lockuser();", b"""#ifdef PCB_UID_CREATE
  memcpy(identity,pur->Name,25);
  identity[25] = 0;
  length = strlen(identity);
  while (length && identity[length-1] == ' ')
    identity[--length] = 0;
  lifecycle = pcb_user_lock(PcbData.UsrFile);
  if (lifecycle < 0 || !pcb_user_begin_creation(PcbData.UsrFile,identity)) {
    if (lifecycle >= 0)
      pcb_user_unlock(lifecycle);
    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
    return(0);
  }
#endif
  UserRecNo   = lockuser();"""),
        (b"""  if (RetVal == -1) {
    displaypcbtext""", b"""  if (RetVal == -1) {
#ifdef PCB_UID_CREATE
    pcb_user_unlock(lifecycle);
    writelog("USERS: UID creation requires reconciliation", SPACERIGHT);
#endif
    displaypcbtext"""),
        (b"  addusertoindex(pur->Name,UserRecNo);  /*lint !e534 */", b"""#ifdef PCB_UID_CREATE
  if (doscommit(UsersInfFile) != 0 || doscommit(UsersFile) != 0 ||
      addusertoindex(pur->Name,UserRecNo) != 0 ||
      !pcb_user_finish_creation(PcbData.UsrFile,UserRecNo,identity))
    writelog("USERS: UID creation requires reconciliation", SPACERIGHT);
  if (!pcb_user_unlock(lifecycle))
    writelog("USERS: lifecycle unlock failed", SPACERIGHT);
#else
  addusertoindex(pur->Name,UserRecNo);  /*lint !e534 */
#endif"""),
    )
    for target, replacement in edits:
        body = replace_once(body, target, replacement, path)
    path.write_bytes((source[:offset] + body + source[end:]).replace(b"\n", newline))
