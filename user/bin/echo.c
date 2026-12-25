// user/bin/echo.c: defines main.
#include "../lib/syscall.h"
int main(int argc,char**argv){ for(int i=1;i<argc;i++){ int l=0; while(argv[i][l]) l++; write(1,argv[i],l); if(i+1<argc) write(1," ",1); } write(1,"\n",1); return 0; }
