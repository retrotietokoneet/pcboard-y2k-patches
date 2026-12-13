#include "HISTINIT.H"
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <dos.h>
int hist_create(const char *path) {
 static const char header[8]={'P','C','B','H',1,0,0,0};
 union REGS in,out;
 int h,r=0;
 if(!path || !*path)return 1;
 h=open(path,O_WRONLY|O_CREAT|O_EXCL|O_BINARY,S_IREAD|S_IWRITE);
 if(h<0)return 1;
 if(write(h,header,8)!=8)r=2;
 if(!r){in.h.ah=0x68;in.x.bx=h;int86(0x21,&in,&out);if(out.x.cflag)r=2;}
 if(close(h)!=0)r=2;
 /* On failure retain file for inspection; never delete or overwrite it. */
 return r;
}
