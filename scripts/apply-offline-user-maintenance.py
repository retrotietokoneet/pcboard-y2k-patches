#!/usr/bin/env python3
"""Keep user maintenance offline in a BBS build with UID sidecars."""
import argparse
from importlib import import_module
from pathlib import Path

replace_once = import_module("apply-user-date-policy").replace_once


def apply(path):
    original = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in original else b"\n"
    source = original.replace(b"\r\n", b"\n")
    source = replace_once(source, rb'''void LIBENTRY runsysmgr(void) {
  char PcbDataFile[66];

  #ifndef __OS2__
    if (Asy.Online == OFFLINE) {
      Status.Logoff = RUNSM;
      recycle();
    }
  #endif

  sprintf(PcbDataFile,"/FILE:%s",DatFile);
  showshellerror(shelltocommand("PCBSM.EXE",PcbDataFile,SHELLDIRECT,INFORMCALLER,CLOSEUSERSFILE,0,TRUE,FALSE,FALSE));
}''', b'''static char OfflineUserMaintenance[] = "Stop all nodes and use offline PCBSM user maintenance.";

void LIBENTRY runsysmgr(void) {
  if (Asy.Online == OFFLINE) {
    int Saved = memsavescreen();
    boxcls(8,10,71,16,0x07,SINGLE);
    fastcenter(12,OfflineUserMaintenance,0x0A);
    fastcenter(14,"Press any key to continue.",0x0A);
    bgetkey(0);
    memrestorescreen(Saved,FREESCREEN);
  } else {
    newline();
    println(OfflineUserMaintenance);
  }
}''', path)
    source = replace_once(source, b'''void LIBENTRY packusers(int NumTokens) {
  if (Status.UserRecNo != 1) {''', b'''void LIBENTRY packusers(int NumTokens) {
  (void)NumTokens;
  if (Status.UserRecNo != 1) {''', path)
    source = replace_once(source, b"  pack(NumTokens,TXT_PACKTHEUSERSFILE,USRFILE);",
                          b"  newline();\n  println(OfflineUserMaintenance);", path)
    path.write_bytes(source.replace(b"\n", newline))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("shell_source", type=Path, metavar="SHELL.C")
    apply(parser.parse_args().shell_source)
