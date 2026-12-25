#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void){
    const char *logo[]={
"   ____  _   _ _   _ ",
"  / __ \\| | | | \\ | |",
" | |  | | | | |  \\| |",
" | |  | | | | | . ` |",
" | |__| | |_| | |\\  |",
"  \\___\\_\\\\___/|_| \\_|",
    };
    char host[256]; gethostname(host,sizeof host);
    for(int i=0;i<6;i++) printf("%s\n",logo[i]);
    printf("OS: QNU 0.2-christmas\nHost: %s\nShell: fish\n",host);
    return 0;
}
