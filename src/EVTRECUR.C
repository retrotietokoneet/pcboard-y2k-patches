#include "EVTRECUR.H"
#include "EVTJD.H"
#include "PCBDATE.H"
#include <string.h>
/* -1 wildcard, -2 malformed. Legacy 00 is a wildcard. */
static int field(const char *s) {
 if(!memcmp(s,"XX",2)||!memcmp(s,"  ",2)||!memcmp(s,"00",2))return -1;
 if(s[0]<'0'||s[0]>'9'||s[1]<'0'||s[1]>'9')return -2;
 return (s[0]-'0')*10+s[1]-'0';
}
unsigned long evrec(const char *s,unsigned long today,unsigned long last,unsigned mask) {
 unsigned y,m,d; int a,b,c; unsigned long n,limit=evjd(2199,12,31);
 if(!s||today<evjd(1980,1,1)||today>limit||last>=limit)return 0;
 if(!*s||!strcmp(s,"        "))a=b=c=-1;
 else {if(strlen(s)!=8||s[2]!='-'||s[5]!='-')return 0;
 a=field(s);b=field(s+3);c=field(s+6);}
 if(a<-1||b<-1||c<-1||a>12||b>31)return 0;
 if(c>=0)c+=(c<79?2000:1900);
 n=today>last?today:last+1UL;
 if(!pcb_date32_decode(n,&y,&m,&d))return 0;
 if(c>=0 && y>(unsigned)c)return 0;
 /* Legacy fixed year uses pivot; wildcard year follows actual calendar. */
 for(;n<=limit;n++) {
  if((c<0||y==(unsigned)c)&&(a<0||m==(unsigned)a)&&(b<0||d==(unsigned)b)
     &&(a>=0||(mask & (1U<<(unsigned)(n%7UL)))))return n;
  if(c>=0&&y>(unsigned)c)return 0;
  if(d < (unsigned)(m==2 ? 28+(y%4==0 && (y%100!=0 || y%400==0)) : (m==4||m==6||m==9||m==11 ? 30:31)))d++;
  else {d=1;if(++m>12){m=1;y++;}}
 }
 return 0;
}
