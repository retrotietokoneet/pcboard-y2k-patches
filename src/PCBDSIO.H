#ifndef PCBDSIO_H
#define PCBDSIO_H
#include "PCBDATE.H"
/* DOSFILE-neutral, callback-based sidecar store. Callbacks operate on an
   already-open handle. Lock must cover the entire transaction. */
typedef struct {
 void *ctx;
 int (*lock)(void *);
 int (*unlock)(void *);
 int (*size)(void *, unsigned long *);
 int (*read)(void *, unsigned long, unsigned char *, unsigned);
 int (*write)(void *, unsigned long, const unsigned char *, unsigned);
 int (*sync)(void *);
} PCB_DS_IO;
#define PCB_DS_OK 0
#define PCB_DS_MISSING 1
#define PCB_DS_BAD (-1)
#define PCB_DS_LOCK (-2)
#define PCB_DS_CORRUPT (-3)
#define PCB_DS_IOERR (-4)
#define PCB_DS_UNLOCK (-5)
int pcb_ds_init(PCB_DS_IO *io);
int pcb_ds_read(PCB_DS_IO *io,unsigned event,unsigned node,PCB_DATE32 *date);
int pcb_ds_append(PCB_DS_IO *io,unsigned event,unsigned node,PCB_DATE32 date);
#endif
