#ifndef PPLD32_H
#define PPLD32_H
#include "PCBDATE.H"
#ifdef __cplusplus
extern "C" {
#endif
int ppl_date_parts(PCB_DATE32 n,unsigned *y,unsigned *m,unsigned *d);
int ppl_date_text(PCB_DATE32 n,char *s,unsigned cap);
int ppl_date_wire(PCB_DATE32 n,unsigned short *wire);
#ifdef __cplusplus
}
#endif
#endif
