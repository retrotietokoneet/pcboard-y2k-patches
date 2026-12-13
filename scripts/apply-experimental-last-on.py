#!/usr/bin/env python3
"""Wire the staged single-node DOS last-on writer into an opt-in build."""
from pathlib import Path
import sys
from importlib import import_module

replace_once = import_module("apply-user-date-policy").replace_once


def apply(path):
    data = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    source = data.replace(b"\r\n", b"\n")
    edits = (
        (b'#include "EVTJD.H"', b'#include "EVTJD.H"\n#include "USRLAST.H"\n#include "USRLIFE.H"'),
        (b'  bool LoggingOff = ! StayOnline;', b'''  bool LoggingOff = ! StayOnline;
  PCB_DATE32 lastOnDay = 0;'''),
        (b'    if (pcb_date32_user_serial(evjd_today(),&UsersData.LastDateOn)) {',
         b'''    lastOnDay = evjd_today();
    if (pcb_date32_user_serial(lastOnDay,&UsersData.LastDateOn)) {'''),
        (b"  switch (Status.ErrorLevel) {", b"""#ifdef PCB_NODE_LASTON
  if (pcb_user_node_staging_failed())
    Status.ErrorLevel = PCB_NODE_STAGING_EXIT;
#endif
  switch (Status.ErrorLevel) {"""),
        (b'''    convertdatatoread(&UsersData,&UsersRead);
    if (putuserrecordchecked(CHECKDIRTY) != 0)
      writelog("USERS: session update failed", SPACERIGHT);''',
         b'''    convertdatatoread(&UsersData,&UsersRead);
    if (putuserrecordchecked(CHECKDIRTY) != 0)
      writelog("USERS: session update failed", SPACERIGHT);
    else if (LoggingOff && Status.LoggingIn == NOTNOW && lastOnDay > 65379UL) {
#ifdef PCB_NODE_LASTON
      if (PcbData.Network && !Status.MultipleLogins) {
        if (PcbData.NodeNum > 0 &&
            pcb_user_defer_stamp(PcbData.UsrFile,Status.UserRecNo,UsersData.Name,
                                 lastOnDay,Time % 1440U,PcbData.NodeNum))
          writelog("USERS: node last-on staged for recovery", SPACERIGHT);
        else {
          if (!pcb_user_mark_node_staging_failed(PcbData.UsrFile,PcbData.NodeNum))
            writelog("USERS: node staging failure marker not committed", SPACERIGHT);
          writelog("USERS: node last-on staging failed; restart required", SPACERIGHT);
        }
      }
#endif
      if (!PcbData.Network) {
        int lifecycle = pcb_user_lock_wait(PcbData.UsrFile,20);
        if (lifecycle < 0) {
          if (pcb_user_defer_stamp(PcbData.UsrFile,Status.UserRecNo,
                                   UsersData.Name,lastOnDay,Time % 1440U,0))
            writelog("USERS: extended last-on staged for recovery", SPACERIGHT);
          else
            writelog("USERS: extended last-on staging failed", SPACERIGHT);
        } else {
          if (!pcb_user_save_stamp(PcbData.UsrFile,Status.UserRecNo,
                                   UsersData.Name,lastOnDay,Time % 1440U))
            writelog("USERS: extended last-on update failed", SPACERIGHT);
          if (!pcb_user_unlock(lifecycle))
            writelog("USERS: lifecycle unlock failed", SPACERIGHT);
        }
      }
    }'''),
    )
    for old, new in edits:
        source = replace_once(source, old, new, path)
    path.write_bytes(source.replace(b"\n", newline))


def add_node_staging_gate(source, path):
    return replace_once(source, b"  pcb_user_clear_stamp_identity();",
                        b"""  pcb_user_clear_stamp_identity();
#ifdef PCB_NODE_LASTON
  if (PcbData.Network &&
      (PcbData.NodeNum < 1 ||
       !pcb_user_node_can_admit(PcbData.UsrFile,PcbData.NodeNum))) {
    Status.UserRecNo = 0;
    writelog("USERS: node last-on staging unavailable at login",SPACERIGHT);
    displaypcbtext(TXT_SYSTEMUNAVAILABLE,NEWLINE);
    loguseroff(ALOGOFF);
    return;
  }
#endif""", path)


def apply_login(path):
    data = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    source = data.replace(b"\r\n", b"\n")
    source = replace_once(source, b'#include "project.h"',
                          b'#include "project.h"\n#include "USRLAST.H"', path)
    source = replace_once(source, b"  char Str[81];\n\n  writeusernetstatus(LOGINTOSYSTEM,NULL);",
                          b"  char Str[81];\n\n  pcb_user_clear_stamp_identity();\n"
                          b"  writeusernetstatus(LOGINTOSYSTEM,NULL);", path)
    source = replace_once(source, b"""    Status.CallerNumber = addcaller();

    #ifdef PCB152
      if (Status.ActStatus != ACT_DISABLED) {
        checkaccountbalance();""", b"""    if (Status.UserRecNo > 0 &&
#ifdef PCB_NODE_LASTON
        (!PcbData.Network || !Status.MultipleLogins))
#else
        !PcbData.Network)
#endif
      pcb_user_capture_stamp_identity(PcbData.UsrFile,Status.UserRecNo,UsersData.Name);
    Status.CallerNumber = addcaller();

    #ifdef PCB152
      if (Status.ActStatus != ACT_DISABLED) {
        checkaccountbalance();""", path)
    source = add_node_staging_gate(source, path)
    path.write_bytes(source.replace(b"\n", newline))


def apply_status(path):
    data = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    source = data.replace(b"\r\n", b"\n")
    source = replace_once(source, b'#include "project.h"',
                          b'#include "project.h"\n#include "USRLAST.H"', path)
    source = replace_once(source, b"""      strcpy(Str,juliantodate(UsersData.LastDateOn));
      countrydate(Str);""", b"""      PCB_DATE32 fullDay;
      unsigned minute;
      if (PcbData.Network ||
          !pcb_user_read_stamp(PcbData.UsrFile,Status.UserRecNo,UsersData.Name,&fullDay,&minute) ||
          !pcb_date32_format(fullDay,Str,sizeof(Str))) {
        strcpy(Str,juliantodate(UsersData.LastDateOn));
        countrydate(Str);
      }""", path)
    path.write_bytes(source.replace(b"\n", newline))


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4):
        sys.exit("Usage: apply-experimental-last-on.py RECYCLE.C LOGIN.C [USERSTAT.C]")
    apply_login(Path(sys.argv[2]))
    apply(Path(sys.argv[1]))
    if len(sys.argv) == 4:
        apply_status(Path(sys.argv[3]))
