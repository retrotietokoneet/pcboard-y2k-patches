#ifndef PCBLOCK_H
#define PCBLOCK_H
/* DOS INT 21h AH=5Ch byte-range lock. Returns 1 only on success. */
int pcb_lock(int handle, unsigned long start, unsigned long length);
int pcb_unlock(int handle, unsigned long start, unsigned long length);
#endif
