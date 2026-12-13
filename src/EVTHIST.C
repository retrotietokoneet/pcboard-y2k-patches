#include "EVTHIST.H"
#include "PCBDOSIO.H"
#include "PCBLKIO.H"
#include <string.h>
/* Existing, provisioned sidecar only. Never truncate on open failure. */
static int access_hist(const char *path,unsigned event,unsigned node,PCB_DATE32 *date,int writing) {
 DOSFILE f; PCB_DS_IO io; PCB_DOS_CTX ctx; PCB_LK_CTX lock; int r; PCB_DATE32 candidate=0;
 memset(&f,0,sizeof(f)); memset(&lock,0,sizeof(lock));
 if(dosfopen((char *)path,OPEN_RDWR|OPEN_DENYRDWR,&f)==-1)return PCB_DS_IOERR;
 lock.handle=f.handle; ctx.file=&f; ctx.acquire=pcb_lk_acquire;
 ctx.release=pcb_lk_release; ctx.lock_ctx=&lock;
 r=pcb_dos_bind(&io,&ctx);
 if(r==PCB_DS_OK) r=writing?pcb_ds_append(&io,event,node,*date):pcb_ds_read(&io,event,node,&candidate);
 if(dosfclose(&f)==-1)return PCB_DS_IOERR;
 if(r==PCB_DS_OK && !writing) *date=candidate;
 return r;
}
int evhist_read(const char *p,unsigned e,unsigned n,PCB_DATE32 *d) {return access_hist(p,e,n,d,0);}
int evhist_write(const char *p,unsigned e,unsigned n,PCB_DATE32 d) {return access_hist(p,e,n,&d,1);}
/* Same directory and basename, reserved H32 extension. */
int evhist_path(const char *src,char *dst,unsigned cap) {
 unsigned i=0,base=0,dot=0;
 if(!src||!dst||!cap)return 0;
 while(src[i]) {
  if(i>=cap-1)return 0;
  if(src[i]=='\\'||src[i]=='/'||src[i]==':'){base=i+1;dot=0;}
  else if(src[i]=='.')dot=i;
  i++;
 }
 if(!dot||dot<=base||i-dot!=4||dot-base>8||dot+5>cap)return 0;
 if(stricmp(src+dot,".DAT")!=0)return 0;
 memcpy(dst,src,dot);memcpy(dst+dot,".H32",5);return 1;
}
