/* Offline migration: all nodes stopped; explicit original node count. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <dos.h>
#include "PCBDATE.H"
static void put(unsigned char *p,unsigned long v,int n){while(n--){*p++=(unsigned char)v;v>>=8;}}
int main(int argc,char **argv){
 FILE *f; long size,off; unsigned e,n,ne,nn,d,i; unsigned long hash; unsigned char b[16]; char *end; int h,err=0; union REGS a,z;
 if(argc!=4){puts("H32MIG EVENT.DAT EVENT.H32 nodes");return 1;}
 nn=(unsigned)strtoul(argv[3],&end,10); if(*end||!nn||nn>255||strtoul(argv[3],0,10)!=nn)return 1;
 f=fopen(argv[1],"rb");if(!f)return 2;
 if(fread(b,1,2,f)!=2){fclose(f);return 2;} ne=b[0]+256U*b[1];
 if(!ne||ne>64){fclose(f);return 2;} off=2L+(ne+7)/8+33L*ne;
 if(fseek(f,0,SEEK_END)|| (size=ftell(f))!=off+2L*ne*nn || fseek(f,off,SEEK_SET)){fclose(f);return 2;}
 h=open(argv[2],O_WRONLY|O_CREAT|O_EXCL|O_BINARY,S_IREAD|S_IWRITE);if(h<0){fclose(f);return 3;}
 if(write(h,"PCBH\1\0\0\0",8)!=8)err=1;
 for(e=1;e<=ne&&!err;e++)for(n=1;n<=nn&&!err;n++){
 if(fread(b,1,2,f)!=2){err=1;break;}d=b[0]+256U*b[1];if(!d)continue;
 put(b,e,2);put(b+2,n,2);put(b+4,d,4);hash=2166136261UL;for(i=0;i<8;i++)hash=(hash^b[i])*16777619UL;
 put(b+8,hash,4);put(b+12,0x31444E45UL,4);if(write(h,b,16)!=16)err=1;
 }
 if(!err){a.h.ah=0x68;a.x.bx=h;int86(0x21,&a,&z);if(z.x.cflag)err=1;}
 if(close(h))err=1;fclose(f);if(err){puts("FAILED: quarantine output; do not use");return 4;}puts("PASS MIG");return 0;
}
