/* Offline recovery in the current directory of a staged DOS generation. */
#include "USRDOS.H"
#include "USRLIFE.H"
#include "USRKEY.H"
#include <dos.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int lookup_pair(unsigned long wanted_uid, const char *wanted_name,
                        char *pair) {
  char record[400], name[26];
  unsigned long uid;
  unsigned length;
  int bytes, found = 0, handle;

  handle = open("USERS", O_RDONLY | O_BINARY);
  if (handle < 0)
    return 0;
  while ((bytes = read(handle, record, sizeof record)) == sizeof record) {
    if (record[224] != 'N' && record[224] != 'Y')
      break;
    length = 25;
    while (length && record[length - 1] == ' ')
      --length;
    if (!length || memchr(record, 0, length))
      break;
    memcpy(name, record, length);
    name[length] = 0;
    if (!pcb_user_uid("USERS.UID", name, &uid))
      break;
    if (uid != wanted_uid)
      continue;
    if (found || record[224] != 'N' ||
        (wanted_name && strcmp(wanted_name, name) != 0))
      break;
    memcpy(pair, record + 87, PCB_STAMP_PAIR_SIZE);
    found = 1;
  }
  return close(handle) == 0 && bytes == 0 && found;
}

static int replace_uid(void *context, unsigned long uid,
                       const unsigned char *record) {
  char path[13];
  (void)context;
  sprintf(path, "%08lX.ULO", uid);
  return pcb_dos_stamp_replace(path, record);
}

static int check_deferred_order(void *context, unsigned long uid,
                                const unsigned char *record) {
  const char *pair = (const char *)context;
  unsigned char existing[PCB_STAMP_SIZE + 1];
  PCB_DATE32 next_day, old_day;
  unsigned next_minute, old_minute;
  char path[13];
  int handle, bytes;

  sprintf(path, "%08lX.ULO", uid);
  handle = open(path, O_RDONLY | O_BINARY);
  if (handle < 0)
    return errno == ENOENT;
  bytes = read(handle, existing, sizeof existing);
  if (close(handle) != 0 || bytes != PCB_STAMP_SIZE ||
      pcb_stamp_read(existing, bytes, pair, &old_day, &old_minute) != PCB_STAMP_MATCH ||
      pcb_stamp_read(record, PCB_STAMP_SIZE, pair, &next_day, &next_minute) != PCB_STAMP_MATCH)
    return 0;
  return next_day > old_day || (next_day == old_day && next_minute >= old_minute);
}

static int recover(const char *name, const char *deferred) {
  static const char active[] = "STAMP.JRN";
  unsigned char journal[PCB_STAMP_REDO_SIZE], staged[PCB_STAMP_REDO_SIZE];
  unsigned long uid;
  char pair[PCB_STAMP_PAIR_SIZE];
  int status = pcb_dos_stamp_load(active, journal);
  int staged_status = deferred ? pcb_dos_stamp_load(deferred, staged) : PCB_DOS_STAMP_MISSING;

  if (status != PCB_DOS_STAMP_MISSING && staged_status != PCB_DOS_STAMP_MISSING) {
    puts("Active and deferred journals require reconciliation");
    return PCB_STAMP_REDO_IO;
  }
  if (status == PCB_DOS_STAMP_MISSING && staged_status != PCB_DOS_STAMP_MISSING) {
    status = staged_status;
    if (status == PCB_STAMP_MATCH)
      memcpy(journal, staged, sizeof journal);
  }
  if (status != PCB_STAMP_MATCH)
    return status;
  if (!pcb_stamp_journal_uid(journal, sizeof journal, &uid) ||
      !lookup_pair(uid, name, pair))
    return PCB_STAMP_STALE;

  if (staged_status == PCB_STAMP_MATCH) {
    status = pcb_stamp_replay(journal, sizeof journal, uid, pair,
                              check_deferred_order, pair);
    if (status != PCB_STAMP_MATCH)
      return status;
    /* Promote before writing the stamp so ordinary redo can repair a
       partial stamp if the process exits during the replacement. */
    status = pcb_dos_stamp_publish(deferred, active);
    if (status != PCB_STAMP_MATCH)
      return status;
  }
  status = pcb_stamp_replay(journal, sizeof journal, uid, pair, replace_uid, NULL);
  if (status == PCB_STAMP_MATCH && remove(active) != 0)
    return PCB_STAMP_REDO_IO;
  return status;
}

static unsigned journal_node(const char *name) {
  unsigned long number;

  if (strlen(name) != 12 || strnicmp(name, "DFR", 3) != 0 ||
      strspn(name + 3, "0123456789") != 5 || name[8] != '.')
    return 0;
  number = strtoul(name + 3, NULL, 10);
  if (number < 1 || number > 65534UL)
    return 0;
  return (unsigned)number;
}

static int node_slot(const char *name, unsigned *slot) {
  if (stricmp(name + 9, "TMP") == 0) {
    *slot = 0;
    return 1;
  }
  if (stricmp(name + 9, "NEW") == 0) {
    *slot = PCB_DOS_NODE_STAGE_SLOT;
    return 1;
  }
  if (strspn(name + 9, "0123456789") != 3)
    return 0;
  *slot = (unsigned)atoi(name + 9);
  return *slot > 0 && *slot < PCB_DOS_NODE_SLOTS;
}

static void report_node_failures(unsigned first, unsigned last) {
  struct find_t candidate;
  unsigned node, result;

  result = _dos_findfirst("DFR?????.ERR",
                         _A_HIDDEN | _A_SYSTEM | _A_SUBDIR, &candidate);
  if (result == 2) /* File not found. */
    return;
  for (; result == 0; result = _dos_findnext(&candidate)) {
    node = journal_node(candidate.name);
    if (node >= first && node <= last && stricmp(candidate.name + 9, "ERR") == 0)
      printf("Node staging failure requires review: %s\n", candidate.name);
  }
  if (result != 18) /* No more files. */
    printf("Cannot finish scanning node failure markers (DOS %u)\n", result);
}

/* Bound DOS memory use while avoiding a directory scan per journal. */
#define RECOVERY_BATCH_SIZE 128

struct pending_journal {
  unsigned long time;
  unsigned node, slot;
};

static int precedes(const struct pending_journal *first,
                    const struct pending_journal *second) {
  if (first->time != second->time)
    return first->time < second->time;
  if (first->node != second->node)
    return first->node < second->node;
  return first->slot < second->slot;
}

static void keep_earliest(struct pending_journal *batch, unsigned *count,
                          const struct pending_journal *entry) {
  unsigned index = *count;
  if (index == RECOVERY_BATCH_SIZE) {
    --index;
    if (!precedes(entry, &batch[index]))
      return;
  } else
    ++*count;
  while (index && precedes(entry, &batch[index - 1])) {
    batch[index] = batch[index - 1];
    --index;
  }
  batch[index] = *entry;
}

static int scan_nodes(unsigned first, unsigned last,
                      struct pending_journal *batch, unsigned *count) {
  unsigned char journal[PCB_STAMP_REDO_SIZE];
  struct find_t candidate;
  struct pending_journal entry;
  unsigned minute, result;
  PCB_DATE32 day;
  int status;

  *count = 0;
  /* Include unusual attributes so a damaged queue entry stops replay. */
  result = _dos_findfirst("DFR?????.???",
                         _A_HIDDEN | _A_SYSTEM | _A_SUBDIR, &candidate);
  if (result == 2) /* File not found. */
    return PCB_DOS_STAMP_MISSING;
  for (; result == 0; result = _dos_findnext(&candidate)) {
    entry.node = journal_node(candidate.name);
    if (entry.node < first || entry.node > last ||
        !node_slot(candidate.name, &entry.slot))
      continue;
    status = pcb_dos_stamp_load(candidate.name, journal);
    if (status == PCB_STAMP_MATCH &&
        !pcb_stamp_journal_time(journal, sizeof journal, &day, &minute))
      status = PCB_STAMP_INVALID;
    if (status != PCB_STAMP_MATCH) {
      printf("Cannot read journal %s\n", candidate.name);
      return status == PCB_DOS_STAMP_MISSING ? PCB_STAMP_REDO_IO : status;
    }
    entry.time = day * 1440UL + minute;
    keep_earliest(batch, count, &entry);
  }
  if (result != 18) /* No more files. */
    return PCB_STAMP_REDO_IO;
  return *count ? PCB_STAMP_MATCH : PCB_DOS_STAMP_MISSING;
}

static int recover_ordered(unsigned first, unsigned last) {
  static struct pending_journal batch[RECOVERY_BATCH_SIZE];
  char path[13];
  unsigned count, index;
  int status = recover(NULL, NULL);
  int recovered = status == PCB_STAMP_MATCH;
  if (status != PCB_DOS_STAMP_MISSING && status != PCB_STAMP_MATCH)
    return status;
  while ((status = scan_nodes(first, last, batch, &count)) == PCB_STAMP_MATCH) {
    for (index = 0; index < count; ++index) {
      pcb_dos_stamp_node_slot_name(batch[index].node, batch[index].slot, path);
      printf("Recovering %s\n", path);
      status = recover(NULL, path);
      if (status != PCB_STAMP_MATCH)
        return status == PCB_DOS_STAMP_MISSING ? PCB_STAMP_REDO_IO : status;
      recovered = 1;
    }
  }
  return status == PCB_DOS_STAMP_MISSING && recovered ? PCB_STAMP_MATCH : status;
}

int main(int argc, char **argv) {
  char *end;
  const char *name = NULL;
  unsigned char single[PCB_STAMP_REDO_SIZE];
  unsigned long node = 0;
  int handle, status, presence = -1, ordered = 0;
  unsigned attributes;

  if (argc > 2) {
    puts("Usage: USRREC [\"CANONICAL USER NAME\" | /NODE:n | /ORDER:n]");
    return 1;
  }
  if (argc == 2) {
    ordered = strncmp(argv[1], "/ORDER:", 7) == 0;
    if (ordered || !strncmp(argv[1], "/NODE:", 6)) {
      const char *digits = argv[1] + (ordered ? 7 : 6);
      node = strtoul(digits, &end, 10);
      if (end == digits || *end || strspn(digits, "0123456789") != strlen(digits) ||
          node < 1 || node > 65534UL) {
        puts("Invalid deferred node number");
        return 1;
      }
    } else
      name = argv[1];
  }
  if (node) {
    presence = pcb_user_lock_nodes("USERS", 0);
    if (presence < 0) {
      puts("Node presence lock unavailable");
      return 1;
    }
  }
  handle = pcb_user_lock("USERS");
  if (handle < 0) {
    if (presence >= 0)
      pcb_user_unlock_nodes(presence, 0);
    puts("Lifecycle lock unavailable");
    return 1;
  }
  if (_dos_getfileattr(PCB_DOS_UID_CREATE_INTENT, &attributes) != 2) {
    puts("Check " PCB_DOS_UID_CREATE_INTENT " before stamp recovery");
    status = PCB_STAMP_REDO_IO;
  } else if (_dos_getfileattr(PCB_DOS_UID_RENAME_INTENT, &attributes) != 2) {
    puts("Check " PCB_DOS_UID_RENAME_INTENT " before stamp recovery");
    status = PCB_STAMP_REDO_IO;
  } else if (_dos_getfileattr(PCB_DOS_UID_PACK_INTENT, &attributes) != 2) {
    puts("Check " PCB_DOS_UID_PACK_INTENT " before stamp recovery");
    status = PCB_STAMP_REDO_IO;
  } else if (_dos_getfileattr(PCB_DOS_UID_RETIRE_INTENT, &attributes) != 2) {
    puts("Check " PCB_DOS_UID_RETIRE_INTENT " before stamp recovery");
    status = PCB_STAMP_REDO_IO;
  } else if (node &&
      pcb_dos_stamp_load("DEFER.TMP", single) != PCB_DOS_STAMP_MISSING) {
    puts("Single-node journal requires reconciliation");
    status = PCB_STAMP_REDO_IO;
  } else if (node) {
    status = recover_ordered(ordered ? 1 : (unsigned)node, (unsigned)node);
    if (ordered && status == PCB_DOS_STAMP_MISSING)
      status = PCB_STAMP_MATCH;
  } else
    status = recover(name, "DEFER.TMP");
  if (node)
    report_node_failures(ordered ? 1 : (unsigned)node, (unsigned)node);
  if (!pcb_user_unlock(handle)) {
    puts("Lifecycle unlock failed");
    status = PCB_STAMP_REDO_IO;
  }
  if (presence >= 0 && !pcb_user_unlock_nodes(presence, 0)) {
    puts("Node presence unlock failed");
    status = PCB_STAMP_REDO_IO;
  }
  if (status == PCB_DOS_STAMP_MISSING && argc == 1) {
    puts("No pending journal");
    return 0;
  }
  if (status != PCB_STAMP_MATCH) {
    printf("Recovery failed (%d)\n", status);
    return 1;
  }
  puts("Recovery complete");
  return 0;
}
