#include <stdio.h>
#include <unistd.h>
int main(void){
    const char *tree[]={
"        *        ",
"       ***       ",
"      *****      ",
"     *******     ",
"    *********    ",
"   ***********   ",
"  *************  ",
" *************** ",
"       |||       ",
"       |||       ",
    };
    for(int i=0;i<10;i++){ printf("%s\n",tree[i]); fflush(stdout); usleep(80000); }
    const char *m="Qnu 0.2-christmas";
    for(const char*p=m;*p;p++){ putchar(*p); fflush(stdout); usleep(60000); }
    putchar('\n');
    return 0;
}
