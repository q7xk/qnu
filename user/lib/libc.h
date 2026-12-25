// user/lib/libc.h: defines strlen, puts, strncmp.
#ifndef QNU_LIBC_H
#define QNU_LIBC_H
#include "syscall.h"
typedef unsigned long size_t; typedef long ssize_t;
size_t strlen(const char*s); int strcmp(const char*a,const char*b); void *memset(void*d,int c,size_t n); void *memcpy(void*d,const void*s,size_t n);
int puts(const char*s); int putchar(int c); void printf(const char *fmt,...); /* minimal */
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, size_t n);
const char *strchr(const char *s, int c);
int memcmp(const void *a, const void *b, size_t n);
int atoi(const char *s);
#endif
