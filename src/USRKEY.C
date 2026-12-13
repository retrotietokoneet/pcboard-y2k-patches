#include "USRKEY.H"
#include "USRID.H"
#include "PCBLKIO.H"
#include <dos.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <stddef.h>

static int registry_size(void *context, unsigned long *size) {
  long length = filelength(((PCB_LK_CTX *)context)->handle);
  if (length < 0)
    return 0;
  *size = (unsigned long)length;
  return 1;
}

static int registry_read(void *context, unsigned long offset,
                         unsigned char *bytes, unsigned size) {
  int handle = ((PCB_LK_CTX *)context)->handle;
  return lseek(handle, (long)offset, SEEK_SET) == (long)offset &&
         read(handle, bytes, size) == size;
}

static int registry_write(void *context, unsigned long offset,
                          const unsigned char *bytes, unsigned size) {
  int handle = ((PCB_LK_CTX *)context)->handle;
  return lseek(handle, (long)offset, SEEK_SET) == (long)offset &&
         write(handle, bytes, size) == size;
}

static int registry_commit(void *context) {
  union REGS regs;

  regs.x.ax = 0x6800;
  regs.x.bx = ((PCB_LK_CTX *)context)->handle;
  int86(0x21, &regs, &regs);
  return !regs.x.cflag;
}

static int registry_open(PCB_DS_IO *registry, PCB_LK_CTX *context,
                         const char *path) {
  context->held = context->failed = 0;
  context->handle = sopen(path, O_RDWR | O_BINARY, SH_DENYNO);
  registry->ctx = context;
  registry->lock = pcb_lk_acquire;
  registry->unlock = pcb_lk_release;
  registry->size = registry_size;
  registry->read = registry_read;
  registry->write = registry_write;
  registry->sync = registry_commit;
  return context->handle >= 0;
}

static int user_uid(const char *path, const char *name, unsigned long *uid,
                    int ensure, int available) {
  PCB_LK_CTX context;
  PCB_DS_IO registry;
  unsigned long value, size;
  int status;

  if (!uid && !available)
    return 0;
  if (!registry_open(&registry, &context, path))
    return 0;
  status = usrid(&registry, UID_FIND, name, NULL, &value);
  if (available) {
    int vacant = status == PCB_DS_MISSING && registry_size(&context, &size) && size;
    return close(context.handle) == 0 && vacant;
  }
  if (ensure) {
    if (status == PCB_DS_MISSING && registry_size(&context, &size) && size)
      status = usrid(&registry, UID_CREATE, name, NULL, &value);
    else if (status == PCB_DS_OK && !registry_commit(&context))
      status = PCB_DS_IOERR;
  }
  if (close(context.handle) != 0 || status != PCB_DS_OK)
    return 0;
  *uid = value;
  return 1;
}

int pcb_user_uid(const char *path, const char *name, unsigned long *uid) {
  return user_uid(path, name, uid, 0, 0);
}

int pcb_user_ensure_uid(const char *path, const char *name, unsigned long *uid) {
  return user_uid(path, name, uid, 1, 0);
}

int pcb_user_uid_available(const char *path, const char *name) {
  return user_uid(path, name, NULL, 0, 1);
}

int pcb_user_rename_uid(const char *path, const char *old_name,
                        const char *new_name, unsigned long expected_uid) {
  PCB_LK_CTX context;
  PCB_DS_IO registry;
  unsigned long value;
  int status, renamed = 0;

  if (!expected_uid || !registry_open(&registry, &context, path))
    return 0;
  status = usrid(&registry, UID_FIND, old_name, NULL, &value);
  if (status == PCB_DS_OK && value == expected_uid) {
    renamed = usrid(&registry, UID_RENAME, old_name, new_name, &value) == PCB_DS_OK &&
              value == expected_uid;
  } else if (status == PCB_DS_MISSING) {
    /* A retry can follow an ambiguous commit or close outcome. */
    renamed = usrid(&registry, UID_FIND, new_name, NULL, &value) == PCB_DS_OK &&
              value == expected_uid && registry_commit(&context);
  }
  return close(context.handle) == 0 && renamed;
}
