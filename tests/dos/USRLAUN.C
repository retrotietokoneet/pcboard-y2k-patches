/* Fixture launcher. Run from the selected node's working directory. */
#include "USRLIFE.H"
#ifdef PCB_NODE_LASTON
#include "USRDOS.H"
#include <dos.h>
#endif
#include <process.h>
#include <stdio.h>

#define USERS_DIR "D:\\PCB\\MAIN\\"

#ifdef PCB_NODE_LASTON
static int startup_path_absent(const char *name, const char *reason) {
  char path[sizeof USERS_DIR "DFR00000.NEW"];
  unsigned attributes, status;

  sprintf(path, USERS_DIR "%s", name);
  status = _dos_getfileattr(path, &attributes);
  if (status == 2) /* File not found. */
    return 1;
  if (status == 0)
    printf("Reconcile %s before startup: %s\n", reason, path);
  else
    printf("Cannot check %s path: %s (DOS %u)\n", reason, path, status);
  return 0;
}

static int startup_allowed(unsigned node) {
  static const char * const intents[] = {
    PCB_DOS_UID_CREATE_INTENT, PCB_DOS_UID_RENAME_INTENT,
    PCB_DOS_UID_PACK_INTENT, PCB_DOS_UID_RETIRE_INTENT
  };
  char slot[sizeof "DFR00000.NEW"];
  unsigned index;

  for (index = 0; index < sizeof intents / sizeof intents[0]; ++index)
    if (!startup_path_absent(intents[index], "UID maintenance"))
      return 0;

  sprintf(slot, "DFR%05u.ERR", node);
  if (!startup_path_absent(slot, "node staging"))
    return 0;
  sprintf(slot, "DFR%05u.NEW", node);
  return startup_path_absent(slot, "node staging");
}
#endif

int main(int argc, char **argv) {
  char option[8] = "/NODE:0";
  unsigned node;
  int handle, result;

  if (argc != 2 || (argv[1][0] != '1' && argv[1][0] != '2') || argv[1][1])
    return 1;
  node = argv[1][0] - '0';
  option[6] = argv[1][0];
  handle = pcb_user_lock_nodes(USERS_DIR "USERS", node);
  if (handle < 0) {
    puts("Node presence lock unavailable");
    return 1;
  }
  result = 1;
#ifdef PCB_NODE_LASTON
  if (startup_allowed(node))
#endif
    result = spawnl(P_WAIT, "PCBOARD.EXE", "PCBOARD.EXE", option, (char *)0);
  if (!pcb_user_unlock_nodes(handle, node))
    return 1;
  return result < 0 ? 1 : result;
}
