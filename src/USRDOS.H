#ifndef USRDOS_H
#define USRDOS_H

#include "USRSTAMP.H"

/* All operations require the shared lifecycle lock. Use paths from one
   active generation. The destination path must already be mapped to uid. */
int pcb_dos_stamp_prepare(const char *path, unsigned long uid,
                          PCB_DATE32 day, unsigned minute, const char *legacy);
#define PCB_DOS_STAMP_MISSING 2
int pcb_dos_stamp_load(const char *path, unsigned char *journal);
int pcb_dos_stamp_replay(const char *path, unsigned long uid,
                         const char *legacy, PCB_STAMP_STORE store, void *context);
int pcb_dos_stamp_replace(const char *path, const unsigned char *record);

/* A single producer may use its private staging path without the
   lifecycle lock. Both paths must be in the same active generation
   and directory. Sharing either path requires external coordination. */
int pcb_dos_stamp_stage(const char *staging, unsigned long verified_uid,
                        PCB_DATE32 day, unsigned minute, const char *legacy);
int pcb_dos_stamp_publish(const char *staging, const char *pending);

int pcb_dos_stamp_mark_failed(const char *path);

/* Create before the first legacy write while holding the lifecycle lock.
   Any existing intent, even a partial one, requires reconciliation. */
#define PCB_DOS_UID_CREATE_INTENT "UIDADD.JRN"
int pcb_dos_uid_create_intent(const char *path, const char *name);

/* Caller holds the lifecycle lock and verifies that other UID intents are absent.
   The UID must be captured from the verified record before legacy writes. */
#define PCB_DOS_UID_RENAME_INTENT "UIDREN.JRN"
int pcb_dos_uid_rename_intent(const char *path, unsigned long uid,
                              const char *old_name, const char *new_name);

/* The offline pack tool publishes this before PCBSM can change user slots. */
#define PCB_DOS_UID_PACK_INTENT "UIDPACK.JRN"

/* The offline retirement tool holds this until the sidecar archive is durable. */
#define PCB_DOS_UID_RETIRE_INTENT "UIDOFF.JRN"

/* DOS 8.3 staging name for a logical node. Output needs 13 bytes. */
#define PCB_DOS_NODE_SLOTS 1000
#define PCB_DOS_NODE_STAGE_SLOT PCB_DOS_NODE_SLOTS
int pcb_dos_stamp_node_slot_name(unsigned node, unsigned slot, char *name);
int pcb_dos_stamp_node_name(unsigned node, char *name);

#endif
