#ifndef USRID_H
#define USRID_H
#include "PCBDSIO.H"
/* Registry operations require verified lifecycle events from caller.
   Names are canonical, uppercase, space-trimmed, 1..25 bytes. */
#define UID_FIND 0
#define UID_CREATE 1
#define UID_RENAME 2
#define UID_DELETE 3
int usrid(PCB_DS_IO *,int,const char *,const char *,unsigned long *);
#endif
