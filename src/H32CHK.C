/* Offline exact migration verification; not for live append history. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long get(unsigned char *p,int n){unsigned long v=0;while(n)v=(v<<8)|p[--n];return v;}
int main(int argc,char **argv){
 FILE *f,*g; unsigned ne,nn,e,n,d,i,count=0; unsigned long hash,nodes; char *end; unsigned char b[16],a[2]; int ok=0;
 if(argc!=4)return 1;
 nodes=strtoul(argv[3],&end,10);if(*end||!nodes||nodes>255)return 1;nn=(unsigned)nodes;
 f=fopen(argv[1],"rb");if(!f)return 2;g=fopen(argv[2],"rb");if(!g){fclose(f);return 2;}
 if(fread(a,1,2,f)!=2)goto done;ne=(unsigned)get(a,2);if(!ne||ne>64)goto done;
 if(fseek(f,2L+(ne+7)/8+33L*ne,SEEK_SET))goto done;
 if(fread(b,1,8,g)!=8||memcmp(b,"PCBH\1\0\0\0",8))goto done;
 for(e=1;e<=ne;e++)for(n=1;n<=nn;n++){
 if(fread(a,1,2,f)!=2)goto done;d=(unsigned)get(a,2);if(!d)continue;
 if(fread(b,1,16,g)!=16)goto done;
 hash=2166136261UL;for(i=0;i<8;i++)hash=((hash^b[i])*16777619UL)&0xFFFFFFFFUL;
 if(get(b,2)!=e||get(b+2,2)!=n||get(b+4,4)!=d||get(b+8,4)!=hash||get(b+12,4)!=0x31444E45UL)goto done;count++;
 }
 if(fgetc(f)!=EOF||fgetc(g)!=EOF||ferror(f)||ferror(g))goto done;ok=1;
 done:fclose(f);fclose(g);if(ok){printf("PASS CHECK %u\n",count);return 0;}puts("FAIL CHECK");return 3;
}
