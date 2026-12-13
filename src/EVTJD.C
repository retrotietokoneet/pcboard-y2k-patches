#include <dos.h>
#include "EVTJD.H"
#include "PCBDATE.H"
/* Gregorian serial matches legacy PCBoard through 2099, except 1900. */
unsigned long evjd(unsigned y,unsigned m,unsigned d) {
 PCB_DATE32 n;
 if(y<1980 || !pcb_date32_encode(y,m,d,&n)) return 0;
 return n;
}

unsigned long evjd_today(void) {
 struct date d;
 getdate(&d);
 return evjd(d.da_year,d.da_mon,d.da_day);
}
