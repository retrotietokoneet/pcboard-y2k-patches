#ifndef USRSTAMP_H
#define USRSTAMP_H

#include "PCBDATE.H"

#define PCB_STAMP_PAIR_SIZE 11
#define PCB_STAMP_SIZE 25
#define PCB_STAMP_INVALID (-1)
#define PCB_STAMP_STALE 0
#define PCB_STAMP_MATCH 1

/* A record belongs to one verified permanent user identity. The caller
   owns identity, synchronization and storage. The legacy pair is read-only. */
int pcb_stamp_encode(PCB_DATE32 day, unsigned minute, const char *legacy,
                     unsigned char *record);
int pcb_stamp_read(const unsigned char *record, unsigned size,
                   const char *legacy, PCB_DATE32 *day, unsigned *minute);

#define PCB_STAMP_REDO_SIZE (8 + PCB_STAMP_SIZE + 4)
#define PCB_STAMP_REDO_IO (-2)

/* The caller holds the shared lifecycle lock and supplies the current UID
   and legacy pair from the journal's active generation. Store replaces
   the UID's record and returns nonzero only after durable persistence. */
typedef int (*PCB_STAMP_STORE)(void *, unsigned long, const unsigned char *);
int pcb_stamp_prepare(unsigned long uid, PCB_DATE32 day, unsigned minute,
                      const char *legacy, unsigned char *journal);
/* Validate the journal envelope before using its UID for lookup. */
int pcb_stamp_journal_uid(const unsigned char *journal, unsigned size,
                          unsigned long *uid);
/* Validate both records and return the timestamp for ordering only. */
int pcb_stamp_journal_time(const unsigned char *journal, unsigned size,
                           PCB_DATE32 *day, unsigned *minute);
int pcb_stamp_replay(const unsigned char *journal, unsigned size,
                     unsigned long current_uid, const char *legacy,
                     PCB_STAMP_STORE store, void *context);

#endif
