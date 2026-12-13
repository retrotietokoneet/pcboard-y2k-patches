#include "PCBDOSIO.H"
#include <stdio.h>
#include <limits.h>
/* DOSFILE uses signed 32-bit seek offsets in the original library. */
static int lk(void *v) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 return c->acquire && c->acquire(c->lock_ctx);
}
static int ul(void *v) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 return c->release && c->release(c->lock_ctx);
}
static int sz(void *v,unsigned long *n) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 long p=dosfseek(c->file,0L,SEEK_END);
 if(p<0)return 0;
 *n=(unsigned long)p;
 return 1;
}
static int seek_at(DOSFILE *f,unsigned long pos) {
 /* A conservative limit, independent of host long width. */
 if(pos>2147483647UL)return 0;
 return dosfseek(f,(long)pos,SEEK_SET)==(long)pos;
}
static int rd(void *v,unsigned long pos,unsigned char *b,unsigned n) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 if(!seek_at(c->file,pos))return 0;
 return dosfread(b,n,c->file)==(int)n;
}
static int wr(void *v,unsigned long pos,const unsigned char *b,unsigned n) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 if(!seek_at(c->file,pos))return 0;
 /* Original dosfwrite returns ZERO on success, not a byte count. */
 return dosfwrite((void *)b,n,c->file)==0;
}
static int sync_file(void *v) {
 PCB_DOS_CTX *c=(PCB_DOS_CTX *)v;
 if(dosflush(c->file)!=0)return 0;
 return doscommit(c->file->handle)==0;
}
int pcb_dos_bind(PCB_DS_IO *io,PCB_DOS_CTX *c) {
 if(!io||!c||!c->file||!c->acquire||!c->release)return PCB_DS_BAD;
 io->ctx=c;io->lock=lk;io->unlock=ul;io->size=sz;
 io->read=rd;io->write=wr;io->sync=sync_file;
 return PCB_DS_OK;
}
