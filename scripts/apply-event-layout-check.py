#!/usr/bin/env python3
"""Add legacy EVENT.DAT layout validation to the local archive source."""
from pathlib import Path
import sys


def apply(path):
    source = path.read_bytes()
    crlf = b"\r\n" in source
    source = source.replace(b"\r\n", b"\n")

    def replace(old, new, count=1):
        nonlocal source
        if source.count(old) != count:
            raise ValueError(f"Unexpected EVENT.C patch location in {path}")
        source = source.replace(old, new)

    start = b"int LIBENTRY checkforevent(void) {"
    replace(start, b"""/* Validate the complete table for this executable's node model. */
static int eventlayout(DOSFILE *file) {
  return MaxEvents >= 1 && MaxEvents <= MAX_EVENTS &&
    dosfseek(file,0,SEEK_END) == TOTALEVENTSIZE &&
    dosfseek(file,sizeof(unsigned short),SEEK_SET) == sizeof(unsigned short);
}

""" + start)

    header = b"if (dosfread(&MaxEvents, sizeof(unsigned short), &File) != sizeof(unsigned short)"
    replace(header + b") {", header +
            b' || !eventlayout(&File)) {\n    writelog("EVENT.DAT length or count invalid", SPACERIGHT);',
            count=2)
    seek = b"  dosfseek(&File,EVENTRECOFFSET + EVENTRECPOS(EventNum-1),SEEK_SET);"
    replace(seek, b"""  if (EventNum < 1 || EventNum > MaxEvents ||
      dosfseek(&File,EVENTRECOFFSET + EVENTRECPOS(EventNum-1),SEEK_SET) < 0) {
    dosfclose(&File);
    return -1;
  }""")

    write = b"    if (dosfseek(&File,LASTDATEOFFSET"
    replace(write, b"""    if (!eventlayout(&File) || NodeNumber < 1 || NodeNumber > MAXNODES ||
        dosfseek(&File,LASTDATEOFFSET""")
    bad_read = b"if (dosfread(&LastDate, sizeof(unsigned short), &File) != sizeof(unsigned short))"
    first = source.index(bad_read)
    following = source.index(b"        // if there is corruption", first)
    source = source[:first] + bad_read + b""" {
          writelog("EVENT.DAT history read failed", SPACERIGHT);
          EventNum = 0;
          dosfclose(&File);
          return FALSE;
        }

""" + source[following:]

    path.write_bytes(source.replace(b"\n", b"\r\n") if crlf else source)


if __name__ == "__main__":
    apply(Path(sys.argv[1]))
