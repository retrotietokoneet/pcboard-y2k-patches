#ifndef USRLAST_H
#define USRLAST_H

#include "PCBDATE.H"

/* Both calls require the lifecycle lock and a verified fresh creation.
   Finish only after committing the legacy records and updating the index. */
int pcb_user_begin_creation(const char *users, const char *name);
int pcb_user_finish_creation(const char *users, long slot, const char *name);

/* Caller holds the lifecycle lock and supplies the name read from the slot.
   Soft-deleted records retain their UID. Pending UID operations block lookup. */
int pcb_user_maintenance_uid(const char *users, const char *name, unsigned long *uid);

void pcb_user_clear_stamp_identity(void);
void pcb_user_capture_stamp_identity(const char *users, long slot, const char *name);

/* A participating node needs its private staging path available. */
int pcb_user_node_can_admit(const char *users, unsigned node);
/* DOS ERRORLEVEL for a latched experimental network staging failure. */
#define PCB_NODE_STAGING_EXIT 42
int pcb_user_node_staging_failed(void);

/* Latch the failure and try to commit a persistent node marker. */
int pcb_user_mark_node_staging_failed(const char *users, unsigned node);

/* Stage the captured identity after legacy save. Node zero is single-node. */
int pcb_user_defer_stamp(const char *users, long slot, const char *name,
                         PCB_DATE32 day, unsigned minute, unsigned node);

/* Caller holds the lifecycle lock and has saved the legacy record. */
int pcb_user_save_stamp(const char *users, long slot, const char *name,
                        PCB_DATE32 day, unsigned minute);

int pcb_user_read_stamp(const char *users, long slot, const char *name,
                        PCB_DATE32 *day, unsigned *minute);

#endif
