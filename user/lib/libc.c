#include "libc.h"
size_t strlen(const char*s){size_t n=0;while(s[n])n++;return n;}
int strcmp(const char*a,const char*b){while(*a&&*b&&*a==*b){a++;b++;}return (unsigned char)*a-(unsigned char)*b;}
void *memset(void*d,int c,size_t n){unsigned char*p=d;for(size_t i=0;i<n;i++)p[i]=(unsigned char)c;return d;}
void *memcpy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;for(size_t i=0;i<n;i++)a[i]=b[i];return d;}
int putchar(int c){char ch=(char)c;write(1,&ch,1);return c;}
int puts(const char*s){int n=(int)strlen(s);write(1,s,n);write(1,"\n",1);return n+1;}
void printf(const char *fmt,...){ /* minimal no-format */ while(*fmt){ if(*fmt=='%'){ fmt++; if(*fmt=='s'){ } else if(*fmt=='d'){ } fmt++; continue; } putchar(*fmt++); } }
