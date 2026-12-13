#!/usr/bin/env python3
"""Serialize scheduler preparation for each DOS node."""
from pathlib import Path
import sys


DOS_LOCK = br'''#ifndef __OS2__
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>

static int lockeventnode(unsigned node) {
  static const char LockName[] = "EVSCHED.LCK";
  char path[128];
  size_t prefix = strlen(EVENTDAT);
  int handle;

  while (prefix && EVENTDAT[prefix-1] != '\\' &&
         EVENTDAT[prefix-1] != '/' && EVENTDAT[prefix-1] != ':')
    --prefix;
  if (prefix + sizeof(LockName) > sizeof(path))
    return -1;
  memcpy(path, EVENTDAT, prefix);
  memcpy(path + prefix, LockName, sizeof(LockName));

  handle = sopen(path, O_RDWR|O_CREAT|O_BINARY, SH_DENYNO, S_IREAD|S_IWRITE);
  if (handle >= 0 && lock(handle, (long)node - 1L, 1L) != 0) {
    close(handle);
    handle = -1;
  }
  return handle;
}

static int eventstillpending(unsigned node, unsigned long today) {
  DOSFILE file;
  unsigned short count, prior;
  long slot;
  int pending = 0;

  if (dosfopen(EVENTDAT, OPEN_READ|OPEN_DENYNONE, &file) == -1)
    return 0;
  if (dosfread(&count, sizeof(count), &file) == sizeof(count) &&
      count == MaxEvents && eventlayout(&file)) {
    slot = LASTDATEOFFSET + LASTDATERECPOS(EventNum - 1, node) * sizeof(prior);
    if (dosfseek(&file, slot, SEEK_SET) == slot &&
        dosfread(&prior, sizeof(prior), &file) == sizeof(prior))
      pending = prior != today;
  }
  dosfclose(&file);
#ifdef PCB_HIST32
  if (pending) {
    char path[128];
    unsigned long prior32;
    int status;

    if (!evhist_path(EVENTDAT,path,sizeof(path)))
      return 0;
    status = evhist_read(path,EventNum,node,&prior32);
    return status == PCB_DS_MISSING ||
           (status == PCB_DS_OK && prior32 < today);
  }
#endif
  return pending;
}
#endif

static int prepareeventbatch(unsigned long preparedDay);

int LIBENTRY prepevent(void) {
#ifndef __OS2__
  unsigned node = PcbData.Network ? PcbData.NodeNum : 1;
  unsigned long today;
  int handle, result = -1;

#ifdef FIDO
  if (CurrentEvent.Mode == EV_MAIL && PcbData.EnableFido)
    return prepareeventbatch(evjd_today());
#endif
  if (node < 1 || node > MAXNODES || EventNum < 1 || EventNum > MaxEvents)
    return -1;
  handle = lockeventnode(node);
  if (handle < 0) {
    writelog("EVENT: node preparation lock unavailable", SPACERIGHT);
    return -1;
  }
  today = evjd_today();
  if (today && today == CurrentEventDate
#ifndef PCB_HIST32
      && today <= 65535UL
#endif
     ) {
    if (eventstillpending(node, today))
      result = prepareeventbatch(today);
    else
      writelog("EVENT: history blocked batch preparation", SPACERIGHT);
  }
  unlock(handle, (long)node - 1L, 1L);
  close(handle);
  return result;
#else
  return prepareeventbatch(evjd_today());
#endif
}

static int prepareeventbatch(unsigned long preparedDay) {'''


def apply(path):
    original = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in original else b"\n"
    target = b"int LIBENTRY prepevent(void) {"
    day = b"Today32 = evjd_today();"
    if (original.count(target) != 1 or original.count(day) != 1
            or b"static int eventlayout(" not in original):
        raise ValueError(f"Unexpected EVENT.C patch location in {path}")
    source = original.replace(target, DOS_LOCK.replace(b"\n", newline), 1)
    path.write_bytes(source.replace(day, b"Today32 = preparedDay;", 1))


if __name__ == "__main__":
    apply(Path(sys.argv[1]))
