#!/usr/bin/env python3
"""Revalidate a SYSOP edit of another user after the interactive prompts."""
import argparse
from importlib import import_module
from pathlib import Path

replace_once = import_module("apply-user-date-policy").replace_once


def apply(main):
    users_path = main / "SOURCE/USERS/USERS.C"
    header_path = main / "SOURCE/H/USERS.H"
    maint_path = main / "SOURCE/USERS/USRMAINT.C"
    paths = (users_path, header_path, maint_path)
    originals = [path.read_bytes() for path in paths]
    users, header, maint = [data.replace(b"\r\n", b"\n") for data in originals]

    users = replace_once(users, b"""int LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid) {
  char Name[26];
  URead Record;
  unsigned long Uid;
  int Lifecycle;""", b"""int LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid, bool Editing) {
  char Name[26];
  URead Record;
  unsigned long Uid;
  long Offset;
  int Lifecycle;
  bool RecordLocked = FALSE;""", users_path)
    users = replace_once(users, b"""  if (RecNo <= numrecs(UsersFile,sizeof(URead)) &&
      readusersfile((RecNo-1)*sizeof(URead),&Record) == 0) {""", b"""  Offset = (RecNo-1)*sizeof(URead);
  if (RecNo > numrecs(UsersFile,sizeof(URead))) {
    pcb_user_unlock(Lifecycle);
    return -1;
  }
  if (Editing && PcbData.Network) {
    if (doslockcheck(UsersFile,Offset,sizeof(URead)) == -1) {
      pcb_user_unlock(Lifecycle);
      return -1;
    }
    RecordLocked = TRUE;
  }
  if (readusersfile(Offset,&Record) == 0) {""", users_path)
    users = replace_once(users, b"""          Record.DeleteFlag == TempRead->DeleteFlag)
        return Lifecycle;
    }
  }
  pcb_user_unlock(Lifecycle);
  return -1;
}""", b"""          Record.DeleteFlag == TempRead->DeleteFlag &&
          (!Editing || memcmp(&Record,TempRead,sizeof(URead)) == 0))
        return Lifecycle;
    }
  }
  if (RecordLocked)
    unlock(UsersFile,Offset,sizeof(URead));
  pcb_user_unlock(Lifecycle);
  return -1;
}

int LIBENTRY unlockedituserrecord(long RecNo, int Lifecycle) {
  int Released = !PcbData.Network ||
                 unlock(UsersFile,(RecNo-1)*sizeof(URead),sizeof(URead)) == 0;
  return pcb_user_unlock(Lifecycle) && Released;
}""", users_path)
    users = replace_once(users, b"void LIBENTRY puttemprecord(long RecNo, dirtytype Flag) {",
                         b"""static int _NEAR_ LIBENTRY writetemprecord(long Offset, bool Dirty) {
  if (putuserinfrecord(&TempRead->RecNum,&TempInfRec,TempReg,TempMsgPtr,FALSE,Dirty,TRUE) == -1)
    return -1;
  return writeusersfile(Offset,TempRead);
}

int LIBENTRY saveedituserrecord(long RecNo) {
  TempData->PackedFlags.Dirty = TRUE;
  convertdatatoread(TempData,TempRead);
  return writetemprecord((RecNo-1)*sizeof(URead),FALSE);
}

struct EditInfoBlock {
  EditInfoBlock *Next;
  char Bytes[512];
};

EditInfoSnapshot::EditInfoSnapshot() : Blocks(NULL), Offset(-1), Size(0) {}

EditInfoSnapshot::~EditInfoSnapshot() {
  while (Blocks != NULL) {
    EditInfoBlock *Block = Blocks;
    Blocks = Block->Next;
    free(Block);
  }
}

bool EditInfoSnapshot::readImage(bool Capture) {
  char Bytes[512];
  EditInfoBlock **Link = &Blocks;
  long Left = Size;

  if (dosflush(&DosUsersInfFile) != 0 ||
      dosfseek(&DosUsersInfFile,Offset,SEEK_SET) != Offset)
    return FALSE;
  while (Left > 0) {
    unsigned Count = Left > (long)sizeof(Bytes) ? sizeof(Bytes) : (unsigned)Left;
    if (dosfread(Bytes,Count,&DosUsersInfFile) != (int)Count)
      return FALSE;
    if (Capture) {
      *Link = (EditInfoBlock *)malloc(sizeof(EditInfoBlock));
      if (*Link == NULL)
        return FALSE;
      (*Link)->Next = NULL;
      memcpy((*Link)->Bytes,Bytes,Count);
    } else if (*Link == NULL || memcmp((*Link)->Bytes,Bytes,Count) != 0)
      return FALSE;
    Link = &(*Link)->Next;
    Left -= Count;
  }
  return TRUE;
}

bool EditInfoSnapshot::capture(long RecNo) {
  long InfoRecNo = TempRead->RecNum;
  Size = Hdr.TotalRecSize;
  if (InfoRecNo < 1 || Size < (long)sizeof(rectype) || InfHeaderSize < 0 ||
      InfoRecNo > (0x7fffffffL-InfHeaderSize)/Size)
    return FALSE;
  Offset = InfHeaderSize+(InfoRecNo-1)*Size;
  if (PcbData.Network && lock(UsersInfFile,Offset,Size) != 0)
    return FALSE;
  // Reload the edit buffers and take the byte snapshot under one info lock.
  bool Captured = dosflush(&DosUsersInfFile) == 0 &&
                  gettemprecord(RecNo) == 0 &&
                  TempRead->RecNum == InfoRecNo && readImage(TRUE);
  return release() && Captured;
}

bool EditInfoSnapshot::verify() {
  if (PcbData.Network && lock(UsersInfFile,Offset,Size) != 0)
    return FALSE;
  if (readImage(FALSE))
    return TRUE;
  release();
  return FALSE;
}

bool EditInfoSnapshot::release() {
  return !PcbData.Network || unlock(UsersInfFile,Offset,Size) == 0;
}

void LIBENTRY puttemprecord(long RecNo, dirtytype Flag) {""", users_path)
    users = replace_once(users, b"""  if (putuserinfrecord(&TempRead->RecNum,&TempInfRec,TempReg,TempMsgPtr,FALSE,Dirty,TRUE) != -1)
    writeusersfile(Offset,TempRead);  /*lint !e534 */""",
                         b"  writetemprecord(Offset,Dirty);  /*lint !e534 */", users_path)
    header = replace_once(header, b"int      LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid);",
                          b"""int      LIBENTRY lockaltuserrecord(long RecNo, unsigned long *ExpectedUid, bool Editing = FALSE);
int      LIBENTRY unlockedituserrecord(long RecNo, int Lifecycle);
int      LIBENTRY saveedituserrecord(long RecNo);

struct EditInfoBlock;
class EditInfoSnapshot {
  EditInfoBlock *Blocks;
  long Offset, Size;
  bool readImage(bool Capture);

public:
  EditInfoSnapshot();
  ~EditInfoSnapshot();
  bool capture(long RecNo);
  // A successful verification holds the info lock until release().
  bool verify();
  bool release();
};""", header_path)

    maint = replace_once(maint, b"#pragma hdrstop",
                         b'#pragma hdrstop\n#include "USRLIFE.H"', maint_path)
    maint = replace_once(maint, b"""void LIBENTRY getalias(UData *pud, long UserRecNo) {
  char Answer[26];
""", b"""static bool _NEAR_ LIBENTRY askalias(UData *pud, char *Answer) {
""", maint_path)
    maint = replace_once(maint, b"""          case  0: updatealias(pud,Answer,UserRecNo);
                   return;
          case  1: // no change was made, just exit out now
                   return;""", b"""          case  0: return TRUE;
          case  1: return FALSE;""", maint_path)
    maint = replace_once(maint, b"""    }
  }
}


static void _NEAR_ LIBENTRY askcommonquestions""", b"""    }
  }
  return FALSE;
}

void LIBENTRY getalias(UData *pud, long UserRecNo) {
  char Answer[26];
  if (askalias(pud,Answer))
    updatealias(pud,Answer,UserRecNo);
}

static void _NEAR_ LIBENTRY askcommonquestions""", maint_path)
    maint = replace_once(maint, b"""static int _NEAR_ LIBENTRY askquestions(UData *pud, char _FAR_ *Conf, long _FAR_ *MsgPtr, bool AskName, long UserRecNo) {""",
                         b"""struct PendingAlias {
  char Name[26];
  bool Changed;
};

static int _NEAR_ LIBENTRY askquestions(UData *pud, char _FAR_ *Conf, long _FAR_ *MsgPtr, bool AskName, long UserRecNo, PendingAlias *Alias = NULL) {""", maint_path)
    maint = replace_once(maint, b"  getalias(pud,UserRecNo);", b"""  if (Alias != NULL)
    Alias->Changed = askalias(pud,Alias->Name);
  else
    getalias(pud,UserRecNo);""", maint_path)
    maint = replace_once(maint, b"\n#ifdef OLDMETHOD\nstatic long", b"""
static void _NEAR_ LIBENTRY editotheruser(long RecNo) {
  PendingAlias Alias;
  EditInfoSnapshot Info;
  unsigned long Uid = 0;
  int Lifecycle = lockaltuserrecord(RecNo,&Uid);

  bool Captured = Lifecycle >= 0 && Info.capture(RecNo);
  if (Lifecycle < 0 || !pcb_user_unlock(Lifecycle) || !Captured) {
    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
    return;
  }
  if (TempRead->SecurityLevel > UsersData.SecurityLevel)
    return;
  if (askquestions(TempData,TempReg,TempMsgPtr,FALSE,RecNo,&Alias) != 0)
    return;

  Lifecycle = lockaltuserrecord(RecNo,&Uid,TRUE);
  if (Lifecycle < 0) {
    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
    return;
  }
  if (!Info.verify()) {
    unlockedituserrecord(RecNo,Lifecycle);
    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
    return;
  }

  bool Saved = FALSE;
  if (!Alias.Changed)
    Saved = saveedituserrecord(RecNo) == 0;
  else {
    stripright(Alias.Name,' ');
    if (checkalias(TempData,Alias.Name) == 0) {
      char Previous[26];
      strcpy(Previous,TempData->Alias);
      strcpy(TempData->Alias,Alias.Name);
      stripright(TempData->Alias,' ');
      Saved = saveedituserrecord(RecNo) == 0;
      strcpy(TempData->Alias,Previous);
      if (Saved)
        updatealias(TempData,Alias.Name,RecNo);
    }
  }
  bool InfoReleased = Info.release();
  if (!unlockedituserrecord(RecNo,Lifecycle) || !InfoReleased || !Saved)
    displaypcbtext(TXT_ERRORINUSERSFILE,NEWLINE|LFBEFORE|LOGIT);
}

#ifdef OLDMETHOD
static long""", maint_path)
    maint = replace_once(maint, b"""      case 'C': if (RecNum == 0 || TempRead->SecurityLevel > UsersData.SecurityLevel)
                  break;
                if (RecNum == Status.UserRecNo) {""", b"""      case 'C': if (RecNum == 0 || (RecNum == 1 && Status.UserRecNo != 1))
                  break;
                if (RecNum == Status.UserRecNo) {""", maint_path)
    maint = replace_once(maint, b"""                } else {
                  askquestions(TempData,TempReg,TempMsgPtr,FALSE,RecNum);  //lint !e534
                  TempData->PackedFlags.Dirty = TRUE;   /* mark the record as dirty */
                  convertdatatoread(TempData,TempRead);
                  puttemprecord(RecNum,IGNOREDIRTY);
                }
                break;""", b"""                } else
                  editotheruser(RecNum);
                break;""", maint_path)

    for path, original, source in zip(paths, originals, (users, header, maint)):
        path.write_bytes(source.replace(b"\n", b"\r\n") if b"\r\n" in original else source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("main_source", type=Path, metavar="MAIN")
    apply(parser.parse_args().main_source)
