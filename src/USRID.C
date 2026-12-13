#include "USRID.H"
#include <string.h>
static const unsigned char hdr[8]={'P','C','B','I',1,0,0,0};
static unsigned long get(const unsigned char *p){return (unsigned long)p[0]|((unsigned long)p[1]<<8)|((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);}
static void put(unsigned char *p,unsigned long v){unsigned i;for(i=0;i<4;i++){p[i]=(unsigned char)v;v>>=8;}}
static unsigned long sum(const unsigned char *p){unsigned i;unsigned long h=2166136261UL;for(i=0;i<60;i++)h=((h^p[i])*16777619UL)&0xffffffffUL;return h;}
static int name(const char *s,unsigned char *b){unsigned i,n;if(!s)return 0;n=strlen(s);if(!n||n>25||s[0]==' '||s[n-1]==' ')return 0;memset(b,0,26);for(i=0;i<n;i++){if((unsigned char)s[i]<32||(s[i]>='a'&&s[i]<='z'))return 0;b[i]=(unsigned char)s[i];}return 1;}
int usrid(PCB_DS_IO *io,int op,const char *old,const char *newname,unsigned long *out){
 unsigned char a[26],b[26],r[64];unsigned long size,pos,id=0,dst=0,max=0,v;int rc=PCB_DS_IOERR;
 if(!io||!io->lock||!io->unlock||!io->size||!io->read||!out||op<0||op>3||!name(old,a)||(op&&(!io->write||!io->sync)))return PCB_DS_BAD;
 memset(b,0,26);if(op==UID_RENAME&&(!name(newname,b)||!memcmp(a,b,26)))return PCB_DS_BAD;
 if(!io->lock(io->ctx))return PCB_DS_LOCK;
 if(!io->size(io->ctx,&size))goto done;
 if(!size){if(op!=UID_CREATE){rc=PCB_DS_MISSING;goto done;}if(!io->write(io->ctx,0,hdr,8)||!io->sync(io->ctx))goto done;size=8;}
 if(size<8||(size-8)%64||size>0x7fffffffUL){rc=PCB_DS_CORRUPT;goto done;}
 if(!io->read(io->ctx,0,r,8))goto done;
 if(memcmp(r,hdr,8)){rc=PCB_DS_CORRUPT;goto done;}
 for(pos=8;pos<size;pos+=64){if(!io->read(io->ctx,pos,r,64))goto done;v=get(r+4);
 if(!v||r[0]<1||r[0]>3||r[33]||r[59]||get(r+60)!=sum(r)){rc=PCB_DS_CORRUPT;goto done;}
 if(r[0]==1){if(v!=max+1){rc=PCB_DS_CORRUPT;goto done;}max=v;}else if(v>max){rc=PCB_DS_CORRUPT;goto done;}
 if(!memcmp(a,r+8,26))id=r[0]==1?v:0;
 if(!memcmp(b,r+8,26))dst=r[0]==1?v:0;
 if(r[0]==2){if(!memcmp(a,r+34,26))id=v;if(!memcmp(b,r+34,26))dst=v;}
 }
 if(op==UID_FIND){rc=id?0:PCB_DS_MISSING;goto done;}
 if(op==UID_CREATE){if(id||max==0xffffffffUL){rc=PCB_DS_BAD;goto done;}id=max+1;}
 else if(!id){rc=PCB_DS_MISSING;goto done;}else if(op==UID_RENAME&&dst){rc=PCB_DS_BAD;goto done;}
 memset(r,0,64);r[0]=(unsigned char)op;put(r+4,id);memcpy(r+8,a,26);memcpy(r+34,b,26);put(r+60,sum(r));
 if(size<=0x7fffffffUL-64&&io->write(io->ctx,size,r,64)&&io->sync(io->ctx))rc=0;
 done:if(!io->unlock(io->ctx))return PCB_DS_UNLOCK;if(!rc)*out=id;return rc;
}
