#include "USRLAST.H"
#include "USRDOS.H"
#include "USRKEY.H"
#include "USRLIFE.H"
#include <dos.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <stdio.h>
#include <string.h>

#define USER_RECORD_SIZE 400
#define USER_NAME_SIZE 25

#define USER_PATH_SIZE 128

static int node_staging_failed;
static unsigned long session_uid;
static char session_pair[PCB_STAMP_PAIR_SIZE];

static int sibling(const char *users, const char *filename, char *path) {
  size_t prefix = strlen(users);
  while (prefix && users[prefix - 1] != '\\' && users[prefix - 1] != '/' &&
         users[prefix - 1] != ':')
    --prefix;
  if (prefix + strlen(filename) + 1 > USER_PATH_SIZE)
    return 0;
  memcpy(path, users, prefix);
  strcpy(path + prefix, filename);
  return 1;
}

static int uid_intent_absent(const char *users, const char *intent) {
  char path[USER_PATH_SIZE];
  unsigned attributes;
  return sibling(users, intent, path) &&
         _dos_getfileattr(path, &attributes) == 2;
}

static int uid_maintenance_clear(const char *users) {
  return uid_intent_absent(users, PCB_DOS_UID_CREATE_INTENT) &&
         uid_intent_absent(users, PCB_DOS_UID_RENAME_INTENT) &&
         uid_intent_absent(users, PCB_DOS_UID_PACK_INTENT) &&
         uid_intent_absent(users, PCB_DOS_UID_RETIRE_INTENT);
}

static int read_pair(const char *users, long slot, const char *name, char *pair) {
  char record[USER_RECORD_SIZE], padded[USER_NAME_SIZE];
  size_t length = strlen(name);
  long offset;
  int handle, matched;

  if (!length || length > sizeof padded || slot < 1 || slot > 65535L)
    return 0;
  memset(padded, ' ', sizeof padded);
  memcpy(padded, name, length);
  offset = (slot - 1) * USER_RECORD_SIZE;
  handle = sopen(users, O_RDONLY | O_BINARY, SH_DENYNO);
  if (handle < 0)
    return 0;
  matched = lseek(handle, offset, SEEK_SET) == offset &&
            read(handle, record, sizeof record) == sizeof record &&
            record[224] == 'N' && memcmp(record, padded, sizeof padded) == 0;
  if (close(handle) != 0 || !matched)
    return 0;
  memcpy(pair, record + 87, PCB_STAMP_PAIR_SIZE);
  return 1;
}

int pcb_user_begin_creation(const char *users, const char *name) {
  char registry[USER_PATH_SIZE], intent[USER_PATH_SIZE];

  return uid_intent_absent(users, PCB_DOS_UID_RETIRE_INTENT) &&
         uid_intent_absent(users, PCB_DOS_UID_PACK_INTENT) &&
         uid_intent_absent(users, PCB_DOS_UID_RENAME_INTENT) &&
         sibling(users, "USERS.UID", registry) &&
         sibling(users, PCB_DOS_UID_CREATE_INTENT, intent) &&
         pcb_user_uid_available(registry, name) &&
         pcb_dos_uid_create_intent(intent, name);
}

int pcb_user_maintenance_uid(const char *users, const char *name, unsigned long *uid) {
  char registry[USER_PATH_SIZE];

  return uid_maintenance_clear(users) &&
         sibling(users, "USERS.UID", registry) && pcb_user_uid(registry, name, uid);
}

int pcb_user_finish_creation(const char *users, long slot, const char *name) {
  char registry[USER_PATH_SIZE], intent[USER_PATH_SIZE];
  char pair[PCB_STAMP_PAIR_SIZE];
  unsigned long uid;

  return uid_intent_absent(users, PCB_DOS_UID_RETIRE_INTENT) &&
         sibling(users, "USERS.UID", registry) &&
         sibling(users, PCB_DOS_UID_CREATE_INTENT, intent) &&
         read_pair(users, slot, name, pair) &&
         pcb_user_ensure_uid(registry, name, &uid) &&
         remove(intent) == 0;
}

static int resolve_stamp(const char *users, long slot, const char *name,
                         char *journal, char *path, char *pair, unsigned long *uid) {
  char name83[13];

  if (!uid_intent_absent(users, PCB_DOS_UID_RETIRE_INTENT) ||
      !uid_intent_absent(users, PCB_DOS_UID_PACK_INTENT) || !read_pair(users, slot, name, pair) ||
      !sibling(users, "USERS.UID", path) ||
      !pcb_user_uid(path, name, uid) || !sibling(users, "STAMP.JRN", journal))
    return 0;
  sprintf(name83, "%08lX.ULO", *uid);
  return sibling(users, name83, path);
}

static int deferred_absent(const char *users) {
  unsigned char journal[PCB_STAMP_REDO_SIZE];
  char staging[USER_PATH_SIZE];
  return sibling(users, "DEFER.TMP", staging) &&
         pcb_dos_stamp_load(staging, journal) == PCB_DOS_STAMP_MISSING;
}

void pcb_user_clear_stamp_identity(void) {
  session_uid = 0;
}

void pcb_user_capture_stamp_identity(const char *users, long slot, const char *name) {
  char journal[USER_PATH_SIZE], path[USER_PATH_SIZE], pair[PCB_STAMP_PAIR_SIZE];
  unsigned long uid;
  int lifecycle = pcb_user_lock(users);
  int matched;

  session_uid = 0;
  if (lifecycle < 0)
    return;
  matched = resolve_stamp(users, slot, name, journal, path, pair, &uid);
  if (pcb_user_unlock(lifecycle) && matched) {
    session_uid = uid;
    memcpy(session_pair, pair, sizeof session_pair);
  }
}

static int node_failure_path(const char *users, unsigned node, char *path) {
  char name[13];
  if (!pcb_dos_stamp_node_name(node, name))
    return 0;
  strcpy(name + 9, "ERR");
  return sibling(users, name, path);
}

int pcb_user_node_can_admit(const char *users, unsigned node) {
  char name[13], path[USER_PATH_SIZE];
  unsigned attributes;

  /* DOS status 2 means the path is absent. */
  return !node_staging_failed && uid_maintenance_clear(users) &&
         node_failure_path(users, node, path) &&
         _dos_getfileattr(path, &attributes) == 2 &&
         pcb_dos_stamp_node_slot_name(node, PCB_DOS_NODE_STAGE_SLOT, name) &&
         sibling(users, name, path) &&
         _dos_getfileattr(path, &attributes) == 2;
}

int pcb_user_node_staging_failed(void) {
  return node_staging_failed;
}

int pcb_user_mark_node_staging_failed(const char *users, unsigned node) {
  char path[USER_PATH_SIZE];
  node_staging_failed = 1;
  return node_failure_path(users, node, path) &&
         pcb_dos_stamp_mark_failed(path);
}

int pcb_user_defer_stamp(const char *users, long slot, const char *name,
                         PCB_DATE32 day, unsigned minute, unsigned node) {
  char staging[USER_PATH_SIZE], destination[USER_PATH_SIZE];
  char pair[PCB_STAMP_PAIR_SIZE], node_name[13];
  unsigned char pending[PCB_STAMP_REDO_SIZE];
  unsigned index;
  int status;

  if (!session_uid || !uid_intent_absent(users, PCB_DOS_UID_RETIRE_INTENT) ||
      !read_pair(users, slot, name, pair) ||
      memcmp(pair, session_pair, sizeof pair) != 0)
    return 0;
  if (!node)
    return sibling(users, "DEFER.TMP", staging) &&
           pcb_dos_stamp_stage(staging, session_uid, day, minute, pair) == PCB_STAMP_MATCH;
  if (!pcb_dos_stamp_node_slot_name(node, PCB_DOS_NODE_STAGE_SLOT, node_name) ||
      !sibling(users, node_name, staging))
    return 0;
  for (index = 0; index < PCB_DOS_NODE_SLOTS; ++index) {
    if (!pcb_dos_stamp_node_slot_name(node, index, node_name) ||
        !sibling(users, node_name, destination))
      return 0;
    status = pcb_dos_stamp_load(destination, pending);
    if (status == PCB_DOS_STAMP_MISSING)
      return pcb_dos_stamp_stage(staging, session_uid, day, minute, pair) == PCB_STAMP_MATCH &&
             pcb_dos_stamp_publish(staging, destination) == PCB_STAMP_MATCH;
    if (status != PCB_STAMP_MATCH)
      break;
  }
  /* Keep the committed .NEW if the queue is full or cannot be read. */
  return pcb_dos_stamp_stage(staging, session_uid, day, minute, pair) == PCB_STAMP_MATCH;
}

int pcb_user_save_stamp(const char *users, long slot, const char *name,
                        PCB_DATE32 day, unsigned minute) {
  char journal[USER_PATH_SIZE], path[USER_PATH_SIZE], pair[PCB_STAMP_PAIR_SIZE];
  unsigned char stamp[PCB_STAMP_SIZE];
  unsigned long uid;

  if (!session_uid || !resolve_stamp(users, slot, name, journal, path, pair, &uid) ||
      session_uid != uid || !deferred_absent(users))
    return 0;
  if (pcb_dos_stamp_prepare(journal, uid, day, minute, pair) != PCB_STAMP_MATCH)
    return 0;
  if (!pcb_stamp_encode(day, minute, pair, stamp))
    return 0;
  return pcb_dos_stamp_replace(path, stamp) && remove(journal) == 0;
}

int pcb_user_read_stamp(const char *users, long slot, const char *name,
                        PCB_DATE32 *day, unsigned *minute) {
  char journal[USER_PATH_SIZE], path[USER_PATH_SIZE], pair[PCB_STAMP_PAIR_SIZE];
  unsigned char pending[PCB_STAMP_REDO_SIZE], stamp[PCB_STAMP_SIZE + 1];
  unsigned long uid;
  int lifecycle = pcb_user_lock(users);
  int handle, bytes, result = 0;

  if (lifecycle < 0)
    return 0;
  if (session_uid && resolve_stamp(users, slot, name, journal, path, pair, &uid) &&
      session_uid == uid && deferred_absent(users) &&
      pcb_dos_stamp_load(journal, pending) == PCB_DOS_STAMP_MISSING) {
    handle = sopen(path, O_RDONLY | O_BINARY, SH_DENYNO);
    if (handle >= 0) {
      bytes = read(handle, stamp, sizeof stamp);
      if (close(handle) == 0 && bytes == PCB_STAMP_SIZE)
        result = pcb_stamp_read(stamp, bytes, pair, day, minute) == PCB_STAMP_MATCH;
    }
  }
  return pcb_user_unlock(lifecycle) && result;
}
