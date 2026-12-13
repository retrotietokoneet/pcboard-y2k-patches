#ifndef PCBDOSIO_H
#define PCBDOSIO_H
#include "PCBDSIO.H"
#include "DOSFUNC.H"
/* Caller owns an open DOSFILE. No implicit lock or unlock is provided. */
typedef struct {
 DOSFILE *file;
 int (*acquire)(void *);
 int (*release)(void *);
 void *lock_ctx;
} PCB_DOS_CTX;
int pcb_dos_bind(PCB_DS_IO *io, PCB_DOS_CTX *ctx);
#endif
