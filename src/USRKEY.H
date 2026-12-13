#ifndef USRKEY_H
#define USRKEY_H

int pcb_user_uid(const char *path, const char *name, unsigned long *uid);

/* Caller holds the shared lifecycle lock and has verified this persisted
   identity or its retry. A name alone cannot prove identity after reuse.
   The registry must already be initialized. Returns the committed UID. */
int pcb_user_ensure_uid(const char *path, const char *name, unsigned long *uid);

/* True only for an unassigned name in an initialized registry. */
int pcb_user_uid_available(const char *path, const char *name);

/* Caller holds the lifecycle lock and supplies the UID captured before the
   verified legacy rename. An already committed rename can be retried. */
int pcb_user_rename_uid(const char *path, const char *old_name,
                        const char *new_name, unsigned long expected_uid);

#endif
