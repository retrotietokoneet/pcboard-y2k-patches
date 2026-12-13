#include "PPLD32.H"
#include <stdio.h>
int ppl_date_parts(PCB_DATE32 n,unsigned *y,unsigned *m,unsigned *d) {
 return pcb_date32_decode(n,y,m,d);
}
int ppl_date_text(PCB_DATE32 n,char *s,unsigned cap) {
 unsigned y,m,d;
 if(!s || cap<9 || !ppl_date_parts(n,&y,&m,&d)) return 0;
 sprintf(s,"%02u/%02u/%02u",m,d,y%100); return 1;
}
int ppl_date_wire(PCB_DATE32 n,unsigned short *wire) {
 if(!wire || n>65535UL) return 0;
 *wire=(unsigned short)n; return 1;
}
