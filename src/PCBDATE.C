#include "PCBDATE.H"
#include <stdio.h>
#include <string.h>

static int leap(unsigned y) { return (y%4==0 && (y%100!=0 || y%400==0)); }
static unsigned mdays(unsigned y,unsigned m) {
  static const unsigned char days[12]={31,28,31,30,31,30,31,31,30,31,30,31};
  if(m<1 || m>12) return 0;
  return days[m-1]+(m==2 && leap(y));
}
int pcb_date32_encode(unsigned y,unsigned m,unsigned d,PCB_DATE32 *out) {
  unsigned i; PCB_DATE32 n=0;
  if(!out || y<1900 || y>2199 || m<1 || m>12 || d<1 || d>mdays(y,m)) return 0;
  for(i=1900;i<y;i++) n+=365UL+(unsigned long)leap(i);
  for(i=1;i<m;i++) n+=mdays(y,i);
  *out=n+d; /* 1900-01-01 = 1; zero means no date */
  return 1;
}
int pcb_date32_decode(PCB_DATE32 n,unsigned *y,unsigned *m,unsigned *d) {
  unsigned yy=1900,mm=1; PCB_DATE32 len;
  if(!n || !y || !m || !d) return 0;
  while(yy<=2199) { len=365UL+(unsigned long)leap(yy); if(n<=len) break; n-=len; yy++; }
  if(yy>2199) return 0;
  while(mm<=12) { len=mdays(yy,mm); if(n<=len) break; n-=len; mm++; }
  *y=yy; *m=mm; *d=(unsigned)n; return 1;
}
int pcb_date32_parse(const char *s,PCB_DATE32 *out) {
  unsigned m,d,y; char tail;
  if(!s || sscanf(s,"%u-%u-%u%c",&m,&d,&y,&tail)!=3) return 0;
  if(y<100) y+=(y<79?2000:1900); /* legacy PCBoard pivot */
  return pcb_date32_encode(y,m,d,out);
}
int pcb_date32_format(PCB_DATE32 n,char *buf,unsigned cap) {
  unsigned y,m,d;
  if(!buf || cap<11 || !pcb_date32_decode(n,&y,&m,&d)) return 0;
  sprintf(buf,"%02u-%02u-%04u",m,d,y);
  return 1;
}

int pcb_date32_user_serial(PCB_DATE32 serial, unsigned short *out) {
  /* The DOS calendar starts in 1980. PCBoard's YY pivot maps 79 to 1979. */
  if (!out || serial < 29220UL || serial > 65379UL)
    return 0;
  *out = (unsigned short) serial;
  return 1;
}
