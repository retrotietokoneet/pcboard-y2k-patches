/* Offline recovery: copy valid prefix to a NEW file. Never edit source.
   Only incomplete final records are recoverable; full corrupt records fail. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <dos.h>
#include "PCBDATE.H"
static unsigned long get(unsigned char *p,int n){unsigned long v=0;while(n)v=(v<<8)|p[--n];return v;}
int main(int argc,char **argv){
 FILE *f; unsigned char b[16]; unsigned i,y,m,d,n; unsigned long hash,count=0; int h,err=0; union REGS a,z;
 if(argc!=3){puts("H32REC damaged.H32 new.H32");return 1;}
 f=fopen(argv[1],"rb");if(!f)return 2;
 if(fread(b,1,8,f)!=8||memcmp(b,"PCBH\1\0\0\0",8)){fclose(f);return 2;}
 while((n=fread(b,1,16,f))==16){
 hash=2166136261UL;for(i=0;i<8;i++)hash=(hash^b[i])*16777619UL;
 if(!get(b,2)||!get(b+2,2)||get(b+8,4)!=hash||get(b+12,4)!=0x31444E45UL||!pcb_date32_decode(get(b+4,4),&y,&m,&d)){fclose(f);puts("FAIL corrupt record");return 2;}count++;
 }
 if(ferror(f)||!n){fclose(f);puts("FAIL no recoverable partial tail");return 2;}
 if(fseek(f,0,SEEK_SET)){fclose(f);return 2;}
 h=open(argv[2],O_WRONLY|O_CREAT|O_EXCL|O_BINARY,S_IREAD|S_IWRITE);if(h<0){fclose(f);return 3;}
 if(fread(b,1,8,f)!=8||write(h,b,8)!=8)err=1;
 while(count--&&!err)if(fread(b,1,16,f)!=16||write(h,b,16)!=16)err=1;
 if(!err){a.h.ah=0x68;a.x.bx=h;int86(0x21,&a,&z);if(z.x.cflag)err=1;}
 if(close(h))err=1;fclose(f);
 if(err){puts("FAIL quarantine output");return 4;}
 printf("PASS RECOVER discarded %u bytes; verify before use\n",n);return 0;
}
