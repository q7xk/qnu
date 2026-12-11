#ifndef QNU_LIBC_H
#define QNU_LIBC_H
#include "syscall.h"
typedef unsigned long size_t; typedef long ssize_t;
size_t strlen(const char*s); int strcmp(const char*a,const char*b); void *memset(void*d,int c,size_t n); void *memcpy(void*d,const void*s,size_t n);
int puts(const char*s); int putchar(int c); void printf(const char *fmt,...); /* minimal */
#endif
