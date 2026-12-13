#ifndef PCBLKIO_H
#define PCBLKIO_H
#include "PCBLOCK.H"
typedef struct {int handle; int held; int failed;} PCB_LK_CTX;
int pcb_lk_acquire(void *v);
int pcb_lk_release(void *v);
#endif
