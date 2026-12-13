#include "USRDOS.H"
#include <dos.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

static int write_committed(const char *path, int flags,
                           const unsigned char *record, unsigned size) {
  union REGS regs;
  int handle, committed = 0;

  handle = open(path, O_WRONLY | O_CREAT | O_BINARY | flags, S_IREAD | S_IWRITE);
  if (handle < 0)
    return 0;
  if (write(handle, record, size) == size) {
    regs.x.ax = 0x6800;
    regs.x.bx = handle;
    int86(0x21, &regs, &regs);
    committed = !regs.x.cflag;
  }
  return close(handle) == 0 && committed;
}

int pcb_dos_stamp_prepare(const char *path, unsigned long uid,
                          PCB_DATE32 day, unsigned minute, const char *legacy) {
  return pcb_dos_stamp_stage(path, uid, day, minute, legacy);
}

int pcb_dos_stamp_load(const char *path, unsigned char *journal) {
  unsigned char raw[PCB_STAMP_REDO_SIZE + 1];
  unsigned long uid;
  int handle, bytes;

  if (!path || !journal)
    return PCB_STAMP_INVALID;
  handle = open(path, O_RDONLY | O_BINARY);
  if (handle < 0)
    return errno == ENOENT ? PCB_DOS_STAMP_MISSING : PCB_STAMP_REDO_IO;
  bytes = read(handle, raw, sizeof raw);
  if (close(handle) != 0 || bytes < 0)
    return PCB_STAMP_REDO_IO;
  if (!pcb_stamp_journal_uid(raw, (unsigned)bytes, &uid))
    return PCB_STAMP_INVALID;
  memcpy(journal, raw, PCB_STAMP_REDO_SIZE);
  return PCB_STAMP_MATCH;
}

int pcb_dos_stamp_replay(const char *path, unsigned long uid,
                         const char *legacy, PCB_STAMP_STORE store, void *context) {
  unsigned char journal[PCB_STAMP_REDO_SIZE];
  int status = pcb_dos_stamp_load(path, journal);

  if (status == PCB_DOS_STAMP_MISSING)
    return PCB_STAMP_REDO_IO;
  if (status != PCB_STAMP_MATCH)
    return status;
  return pcb_stamp_replay(journal, sizeof journal, uid, legacy, store, context);
}

int pcb_dos_stamp_replace(const char *path, const unsigned char *record) {
  return path && record &&
         write_committed(path, O_TRUNC, record, PCB_STAMP_SIZE);
}

int pcb_dos_stamp_stage(const char *staging, unsigned long verified_uid,
                        PCB_DATE32 day, unsigned minute, const char *legacy) {
  unsigned char journal[PCB_STAMP_REDO_SIZE];

  if (!staging || !pcb_stamp_prepare(verified_uid, day, minute, legacy, journal))
    return PCB_STAMP_INVALID;
  return write_committed(staging, O_EXCL, journal, sizeof journal) ?
         PCB_STAMP_MATCH : PCB_STAMP_REDO_IO;
}

int pcb_dos_stamp_publish(const char *staging, const char *pending) {
  unsigned char journal[PCB_STAMP_REDO_SIZE];
  int status = pcb_dos_stamp_load(staging, journal);

  if (status != PCB_STAMP_MATCH)
    return status;
  status = pcb_dos_stamp_load(pending, journal);
  if (status != PCB_DOS_STAMP_MISSING)
    return PCB_STAMP_REDO_IO;
  return rename(staging, pending) == 0 ? PCB_STAMP_MATCH : PCB_STAMP_REDO_IO;
}

int pcb_dos_stamp_mark_failed(const char *path) {
  static const unsigned char marker[] = "Last-on staging failed\r\n";
  return write_committed(path, O_EXCL, marker, sizeof marker - 1);
}

static int valid_uid_name(const char *name) {
  unsigned i, length;

  if (!name)
    return 0;
  length = strlen(name);
  if (!length || length > 25 || name[0] == ' ' || name[length - 1] == ' ')
    return 0;
  for (i = 0; i < length; ++i)
    if ((unsigned char)name[i] < 32 || (name[i] >= 'a' && name[i] <= 'z'))
      return 0;
  return 1;
}

int pcb_dos_uid_create_intent(const char *path, const char *name) {
  char record[sizeof "PCBI CREATE " + 25 + 2];

  if (!path || !valid_uid_name(name))
    return 0;
  sprintf(record, "PCBI CREATE %s\r\n", name);
  return write_committed(path, O_EXCL, (const unsigned char *)record,
                         strlen(record));
}

int pcb_dos_uid_rename_intent(const char *path, unsigned long uid,
                              const char *old_name, const char *new_name) {
  char record[sizeof "PCBI RENAME 4294967295\r\n\r\n\r\n" + 50];

  if (!path || !uid || !valid_uid_name(old_name) || !valid_uid_name(new_name) ||
      strcmp(old_name, new_name) == 0)
    return 0;
  sprintf(record, "PCBI RENAME %lu\r\n%s\r\n%s\r\n", uid, old_name, new_name);
  return write_committed(path, O_EXCL, (const unsigned char *)record,
                         strlen(record));
}

int pcb_dos_stamp_node_slot_name(unsigned node, unsigned slot, char *name) {
  if (!name || node < 1 || node > 65534U || slot > PCB_DOS_NODE_STAGE_SLOT)
    return 0;
  if (slot == PCB_DOS_NODE_STAGE_SLOT)
    sprintf(name, "DFR%05u.NEW", node);
  else if (slot)
    sprintf(name, "DFR%05u.%03u", node, slot);
  else
    sprintf(name, "DFR%05u.TMP", node);
  return 1;
}

int pcb_dos_stamp_node_name(unsigned node, char *name) {
  return pcb_dos_stamp_node_slot_name(node, 0, name);
}
