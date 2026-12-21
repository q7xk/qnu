/* Permission model test: create file (uid 0), chmod 0400, drop to
 * uid 1000, verify write-open denied (-13), read-open allowed,
 * setuid(0) denied (-1), getuid still 1000. */
#include "../lib/syscall.h"
static void puts_(const char*s){int l=0;while(s[l])l++;write(1,s,l);}
static void putn(long v){char b[24];int i=0;if(v<0){write(1,"-",1);v=-v;}if(v==0){write(1,"0",1);return;}while(v>0){b[i++]='0'+(v%10);v/=10;}while(i-->0)write(1,&b[i],1);}
int main(int argc,char**argv){(void)argc;(void)argv;
    long fd = open("/testperm.txt", 65 /* O_WRONLY|O_CREAT */);
    puts_("[tp] create fd="); putn(fd); puts_("\n");
    if(fd>=0){ write(fd,"data",4); close(fd); }
    long r = sys2(90, (long)"/testperm.txt", 0444);
    puts_("[tp] chmod0444 r="); putn(r); puts_("\n");
    r = sys1(105, 1000);
    puts_("[tp] setuid1000 r="); putn(r); puts_(" uid="); putn(sys0(102)); puts_("\n");
    long wfd = open("/testperm.txt", 1 /* O_WRONLY */);
    puts_("[tp] write-open as1000 fd="); putn(wfd); puts_(" (want -13)\n");
    long rfd = open("/testperm.txt", 0 /* O_RDONLY */);
    puts_("[tp] read-open as1000 fd="); putn(rfd); puts_("\n");
    if(rfd>=0){ char buf[8]; long n=read(rfd,buf,4); puts_("[tp] read n="); putn(n); puts_("\n"); close(rfd); }
    /* write via RDONLY fd must be denied by accmode */
    rfd = open("/hello.txt", 0);
    long wr = rfd>=0 ? write(rfd,"x",1) : -99;
    puts_("[tp] write-on-rdonly r="); putn(wr); puts_(" (want -9)\n");
    if(rfd>=0) close(rfd);
    r = sys1(105, 0);
    puts_("[tp] setuid0-back r="); putn(r); puts_(" uid="); putn(sys0(102)); puts_(" (want r=-1 uid=1000)\n");
    return 0;
}
