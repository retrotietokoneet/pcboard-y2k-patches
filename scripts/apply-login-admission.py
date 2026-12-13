#!/usr/bin/env python3
"""Serialize DOS caller admission on the shared node-status file."""
from pathlib import Path
import sys


ADMISSION = br'''#ifndef __OS2__
/* Reserve a byte beyond the DOS node-status records for admission. */
int LIBENTRY reserveusernetlogin(char *name, char *alias) {
  char flags[USERNETFLAGSIZE];
  nodetype node;
  long position;
  const long admission = 0x7ffffffeL;
  const char *other;
  unsigned index;
  int result = -1;

  if (!PcbData.Network)
    return 0;
  if (UserNetFile <= 0 || PcbData.NodeNum < 1 ||
      PcbData.NodeNum > PCB_MAXNODES ||
      doslockcheck(UserNetFile,admission,1L) == -1)
    return -1;

  if (doslseek(UserNetFile,USERNETFLAGS,SEEK_SET) != USERNETFLAGS ||
      readcheck(UserNetFile,flags,sizeof(flags)) != sizeof(flags) ||
      !isset(flags,PcbData.NodeNum-1))
    goto done;

  for (index = 0; index < PCB_MAXNODES; ++index) {
    if (index == PcbData.NodeNum-1 || !isset(flags,index))
      continue;
    position = USERNETSTART + (long)index * sizeof(node);
    if (doslseek(UserNetFile,position,SEEK_SET) != position ||
        readcheck(UserNetFile,&node,sizeof(node)) != sizeof(node))
      goto done;
    other = node.Status == LOGINTOSYSTEM ? node.Operation : node.Name;
    if (!memchr(other,0,node.Status == LOGINTOSYSTEM ?
                sizeof(node.Operation) : sizeof(node.Name)))
      goto done;
    if (strcmp(name,other) == 0 || (alias && *alias && strcmp(alias,other) == 0)) {
      result = 1;
      goto done;
    }
  }

  memset(&node,0,sizeof(node));
  node.Status = LOGINTOSYSTEM;
  maxstrcpy(node.Operation,name,sizeof(node.Operation));
  if (writeusernetrecord(PcbData.NodeNum,&node) == 0)
    result = 0;

done:
  if (unlock(UserNetFile,admission,1L) != 0)
    return -1;
  return result;
}
#endif

'''


def change(file, target, replacement):
    data = file.read_bytes()
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    if data.count(target) != 1:
        raise ValueError(f"Unexpected login patch location in {file}")
    return file, data.replace(target, replacement.replace(b"\n", newline))


def apply(directory):
    net = b"void LIBENTRY updateusernetrecord("
    includes = b'#include "event.h"'
    check = b"if (foundinusernet(UsersData.Name,UsersData.Alias)) {"
    edits = (
        change(directory / "USERNET.C", net, ADMISSION + net),
        change(directory / "LOGIN.C", includes,
               includes + b'\n\n#ifndef __OS2__\nextern int LIBENTRY reserveusernetlogin(char *, char *);\n#endif'),
    )
    file, data = edits[1]
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    if data.count(check) != 1:
        raise ValueError(f"Unexpected duplicate login check in {file}")
    replacement = br'''#ifndef __OS2__
      if (reserveusernetlogin(UsersData.Name,UsersData.Alias) != 0) {
#else
      if (foundinusernet(UsersData.Name,UsersData.Alias)) {
#endif'''
    file.write_bytes(data.replace(check, replacement.replace(b"\n", newline)))
    file, data = edits[0]
    file.write_bytes(data)


if __name__ == "__main__":
    apply(Path(sys.argv[1]))
