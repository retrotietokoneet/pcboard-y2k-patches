#include "USRLIFE.H"
#include <dos.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <string.h>
#include <sys/stat.h>

static int open_lockfile(const char *users_path, const char *lock_name) {
  char path[128];
  size_t prefix;

  if (!users_path || !*users_path)
    return -1;
  prefix = strlen(users_path);
  while (prefix && users_path[prefix - 1] != '\\' &&
         users_path[prefix - 1] != '/' && users_path[prefix - 1] != ':')
    --prefix;
  if (!users_path[prefix] || prefix + strlen(lock_name) + 1 > sizeof path)
    return -1;
  memcpy(path, users_path, prefix);
  strcpy(path + prefix, lock_name);
  return sopen(path, O_RDWR | O_CREAT | O_BINARY, SH_DENYNO, S_IREAD | S_IWRITE);
}

int pcb_user_lock_wait(const char *users_path, unsigned retries) {
  int handle = open_lockfile(users_path, "USRLIFE.LCK");
  if (handle < 0)
    return -1;
  for (;;) {
    if (lock(handle, 0L, 1L) == 0)
      return handle;
    if (!retries || errno != EACCES)
      break;
    --retries;
    delay(50);
  }
  close(handle);
  return -1;
}

int pcb_user_lock(const char *users_path) {
  return pcb_user_lock_wait(users_path, 0);
}

int pcb_user_unlock(int handle) {
  int unlocked;
  if (handle < 0)
    return 0;
  unlocked = unlock(handle, 0L, 1L) == 0;
  return close(handle) == 0 && unlocked;
}

int pcb_user_lock_nodes(const char *users_path, unsigned node) {
  int handle;
  if (node > 65534U)
    return -1;
  handle = open_lockfile(users_path, "USRNODE.LCK");
  if (handle >= 0 && lock(handle, node ? (long)node : 1L, node ? 1L : 65534L) != 0) {
    close(handle);
    return -1;
  }
  return handle;
}

int pcb_user_unlock_nodes(int handle, unsigned node) {
  int unlocked;
  if (handle < 0 || node > 65534U)
    return 0;
  unlocked = unlock(handle, node ? (long)node : 1L, node ? 1L : 65534L) == 0;
  return close(handle) == 0 && unlocked;
}
