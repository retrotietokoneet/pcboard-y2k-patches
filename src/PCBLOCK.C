#include "PCBLock.H"
#include <dos.h>
/* 5Ch AL=0 lock, AL=1 unlock; CX:DX offset, SI:DI length. */
static int region(int h,unsigned long start,unsigned long length,int release) {
 union REGS in,out;
 if(h<0 || length==0UL || start>0xFFFFFFFFUL-length)return 0;
 in.h.ah=0x5c;in.h.al=(unsigned char)(release?1:0);
 in.x.bx=(unsigned)h;
 in.x.cx=(unsigned)(start>>16);in.x.dx=(unsigned)start;
 in.x.si=(unsigned)(length>>16);in.x.di=(unsigned)length;
 int86(0x21,&in,&out);
 return !out.x.cflag;
}
int pcb_lock(int h,unsigned long s,unsigned long n){return region(h,s,n,0);}
int pcb_unlock(int h,unsigned long s,unsigned long n){return region(h,s,n,1);}
