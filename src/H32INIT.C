#include "HISTINIT.H"
#include <stdio.h>
int main(int argc,char **argv) {
 int r;
 if(argc!=2){puts("Usage: H32INIT path.H32");return 3;}
 r=hist_create(argv[1]);
 if(r==0)puts("Created empty history.");
 else puts("Creation failed; inspect file. Existing files are not overwritten.");
 return r;
}
