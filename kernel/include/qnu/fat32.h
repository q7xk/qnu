// kernel/include/qnu/fat32.h: defines fat32_read_file, fat32_fsck, fat32_list_root.
#ifndef QNU_FAT32_H
#define QNU_FAT32_H
#include <qnu/types.h>
int fat32_read_file(const char *blk,u64 first_lba,const char *name,void *buf,u64 max,u64 *out_size);
int fat32_fsck(const char *blk,u64 first_lba);
int fat32_list_root(const char *blk,u64 first_lba,char names[][64],int max);
int fat32_write_file(const char *blk,u64 first_lba,const char *name,const void *buf,u64 len);
#endif
