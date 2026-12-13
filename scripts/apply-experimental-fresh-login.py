#!/usr/bin/env python3
"""Require a fresh login for unverified network startup sessions."""
import argparse
from importlib import import_module
from pathlib import Path

replace_once = import_module("apply-user-date-policy").replace_once


def apply(main):
    paths = [main / "SOURCE" / name for name in ("MAIN/INIT.C", "MAIN/SYS.C", "H/PCBOARD.H")]
    originals = [path.read_bytes() for path in paths]
    init, system, header = [data.replace(b"\r\n", b"\n") for data in originals]
    init = replace_once(init, b"""  openlog();

  readpcboardsys();

  if (LocalOn) {""", b"""  openlog();

#ifdef PCB_NODE_LASTON
  readpcboardsysstartup();
#else
  readpcboardsys();
#endif

  if (LocalOn) {""", paths[0])
    system = replace_once(system, b"""void LIBENTRY readpcboardsys(void) {
  unsigned BytesRead;""", b"""static void _NEAR_ LIBENTRY readpcboardsysstate(bool RequireLogin) {
  unsigned BytesRead;
  bool SavedSession = FALSE;""", paths[1])
    system = replace_once(system, b"""      Sys.GraphicsMode != 0   && Sys.FirstName[0] != 0) {
    #ifndef LIB
      if (RecNo <= 0""", b"""      Sys.GraphicsMode != 0   && Sys.FirstName[0] != 0) {
    #ifndef LIB
      if (RequireLogin) {
        SavedSession = TRUE;
        dosfclose(&File);
        goto readusersys;
      }
      if (RecNo <= 0""", paths[1])
    system = replace_once(system, b"""readusersys:;
  #ifndef LIB
    #ifndef PCB_DEMO""", b"""readusersys:;
  #ifndef LIB
    if (RequireLogin) {
      bool SavedUser = fileexist("USERS.SYS") != 255;
      if (SavedSession || SavedUser) {
        // A newly started process has no validated identity for this session.
        if ((SavedUser && unlink("USERS.SYS") != 0) ||
            (fileexist("PCBSTUFF.KBD") != 255 && unlink("PCBSTUFF.KBD") != 0))
          errorexittodos("Unable to clear saved caller state. Fresh login required.");
        writelog("USERS: saved session cleared at startup; fresh login required", SPACERIGHT);
        resetuser();
      }
      return;
    }
    #ifndef PCB_DEMO""", paths[1])
    system = replace_once(system, b"""        recycle();
      }
    #endif
  #endif
}


#ifndef LIB""", b"""        recycle();
      }
    #endif
  #endif
}

void LIBENTRY readpcboardsys(void) {
  readpcboardsysstate(FALSE);
}

#if defined(PCB_NODE_LASTON) && !defined(LIB)
void LIBENTRY readpcboardsysstartup(void) {
  readpcboardsysstate(PcbData.Network);
}
#endif

#ifndef LIB""", paths[1])
    header = replace_once(header, b"void  LIBENTRY readpcboardsys(void);",
                          b"""void  LIBENTRY readpcboardsys(void);
#if defined(PCB_NODE_LASTON) && !defined(LIB)
void  LIBENTRY readpcboardsysstartup(void);
#endif""", paths[2])
    for path, original, source in zip(paths, originals, (init, system, header)):
        path.write_bytes(source.replace(b"\n", b"\r\n") if b"\r\n" in original else source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("main_source", type=Path, metavar="MAIN")
    apply(parser.parse_args().main_source)
