#include "PCBDSIO.H"
#include <string.h>
static const unsigned char hdr[8]={'P','C','B','H',1,0,0,0};
static unsigned get16(const unsigned char *p) {return (unsigned)p[0]|((unsigned)p[1]<<8);}
static unsigned long get32(const unsigned char *p) {
 return (unsigned long)p[0]|((unsigned long)p[1]<<8)|((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);
}
static void put16(unsigned char *p,unsigned v) {p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void put32(unsigned char *p,unsigned long v) {
 p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);p[2]=(unsigned char)(v>>16);p[3]=(unsigned char)(v>>24);
}
static unsigned long hash(const unsigned char *p) {
 unsigned i;unsigned long c=2166136261UL;
 for(i=0;i<8;i++){c^=p[i];c=(c*16777619UL)&0xFFFFFFFFUL;}
 return c;
}
static int valid(const unsigned char *p) {
 unsigned y,m,d;
 return get16(p)!=0 && get16(p+2)!=0 && get32(p+8)==hash(p) &&
 get32(p+12)==0x31444E45UL && pcb_date32_decode(get32(p+4),&y,&m,&d);
}
static int callbacks(PCB_DS_IO *io,int writing) {
 return io && io->lock && io->unlock && io->size && io->read &&
 (!writing || (io->write && io->sync));
}
static int scan(PCB_DS_IO *io,unsigned event,unsigned node,PCB_DATE32 *date,
 unsigned long *end) {
 unsigned long size,pos;unsigned char b[16],h[8];int found=0;
 if(!io->size(io->ctx,&size))return PCB_DS_IOERR;
 if(size<8 || (size-8)%16!=0)return PCB_DS_CORRUPT;
 if(!io->read(io->ctx,0,h,8))return PCB_DS_IOERR;
 if(memcmp(h,hdr,8)!=0)return PCB_DS_CORRUPT;
 for(pos=8;pos<size;pos+=16) {
  if(!io->read(io->ctx,pos,b,16))return PCB_DS_IOERR;
  if(!valid(b))return PCB_DS_CORRUPT;
  if(date && get16(b)==event && get16(b+2)==node){*date=get32(b+4);found=1;}
 }
 if(end)*end=size;
 return date && !found ? PCB_DS_MISSING : PCB_DS_OK;
}
int pcb_ds_init(PCB_DS_IO *io) {
 unsigned long size;int r=PCB_DS_IOERR;
 if(!callbacks(io,1))return PCB_DS_BAD;
 if(!io->lock(io->ctx))return PCB_DS_LOCK;
 if(io->size(io->ctx,&size)) {
  if(size!=0)r=PCB_DS_BAD;
  else if(io->write(io->ctx,0,hdr,8) && io->sync(io->ctx))r=PCB_DS_OK;
 }
 if(!io->unlock(io->ctx))return PCB_DS_UNLOCK;
 return r;
}
int pcb_ds_read(PCB_DS_IO *io,unsigned event,unsigned node,PCB_DATE32 *date) {
 int r; PCB_DATE32 candidate;
 if(!callbacks(io,0)||!event||!node||!date)return PCB_DS_BAD;
 if(!io->lock(io->ctx))return PCB_DS_LOCK;
 r=scan(io,event,node,&candidate,(unsigned long *)0);
 if(!io->unlock(io->ctx))return PCB_DS_UNLOCK;
 if(r==PCB_DS_OK)*date=candidate;
 return r;
}
int pcb_ds_append(PCB_DS_IO *io,unsigned event,unsigned node,PCB_DATE32 date) {
 int r;unsigned y,m,d;unsigned long end;unsigned char b[16];
 if(!callbacks(io,1)||!event||!node||!pcb_date32_decode(date,&y,&m,&d))return PCB_DS_BAD;
 if(!io->lock(io->ctx))return PCB_DS_LOCK;
 r=scan(io,0,0,(PCB_DATE32 *)0,&end);
 if(r==PCB_DS_OK) {
  put16(b,event);put16(b+2,node);put32(b+4,date);
  put32(b+8,hash(b));put32(b+12,0x31444E45UL);
  if(!io->write(io->ctx,end,b,16)||!io->sync(io->ctx))r=PCB_DS_IOERR;
 }
 if(!io->unlock(io->ctx))return PCB_DS_UNLOCK;
 return r;
}
