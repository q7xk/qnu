// kernel/core/shell.c: built-in kernel shell commands (streq, starts, scp).
#include <qnu/shell.h>
#include <qnu/log.h>
#include <qnu/mm.h>
#include <qnu/boot.h>
#include <qnu/acpi.h>
#include <qnu/cpu.h>
#include <qnu/io.h>
#include <qnu/pci.h>
#include <qnu/boot_internal.h>
#include <limine.h>
#include <qnu/vfs.h>
#include <qnu/sched.h>
#include <qnu/proc.h>
#include <qnu/part.h>
#include <qnu/mount.h>
#include <qnu/console.h>
#include <qnu/rtc.h>
#include <qnu/gui.h>

extern int qnu_tables_selftest(void);
extern u32 qnu_crc32c(const u8*, u64);
extern const char *qnu_syscall_name(u64);
extern u32 qnu_unicode_upper(u32);

static char buf[160];
static int len = 0;
static bool ready = false;
static char cwd[128] = "/";

static int streq(const char *a,const char*b){while(*a&&*b){if(*a!=*b)return 0;a++;b++;}return *a==*b;}
static int starts(const char *s,const char*p){while(*p){if(*s++!=*p++)return 0;}return 1;}
static void scp(char*d,const char*s,int m){int i=0;for(;s[i]&&i<m-1;i++)d[i]=s[i];d[i]=0;}
static const char *arg1(const char *cmd){ while(*cmd && *cmd!=' ') cmd++; while(*cmd==' ') cmd++; return cmd; }
static void next_arg(const char **p, char *out, int m){ int i=0; while(**p==' ') (*p)++; while(**p && **p!=' ' && i<m-1) out[i++]=*(*p)++; out[i]=0; }
static void resolve_path(const char *in, char *out, int m){
    if(!in || !*in){ scp(out,cwd,m); return; }
    if(in[0]=='/'){ scp(out,in,m); return; }
    int i=0; for(;cwd[i] && i<m-1;i++) out[i]=cwd[i];
    if(i>1 && out[i-1]!='/') out[i++]='/';
    for(int j=0; in[j] && i<m-1; j++) out[i++]=in[j];
    out[i]=0;
}

static void prompt(void){ log_printf("qnu:%s# ", cwd); }

static void run_cmd(const char *cmd) {
    char a[32]; int i=0; while(cmd[i] && cmd[i]!=' ' && i<31){a[i]=cmd[i];i++;} a[i]=0;
    const char *rest = arg1(cmd);
    char p1[128], p2[128], r1[128], r2[128]; const char *rp=rest; next_arg(&rp,p1,128); next_arg(&rp,p2,128); resolve_path(p1,r1,128); resolve_path(p2,r2,128);

    if (streq(a,"help")) {
        log_write("Builtins: help uname echo pwd cd ls cat touch mkdir rm cp mv ps df mount umount env id whoami date uptime free sysctl info subvol snap wifi bluetooth pci acpi cpu mem heap memmap ticks exec tables layout version reboot shutdown clear\n");
    } else if (streq(a,"uname")) {
        if(streq(p1,"-a")) log_write("QNU qnu 0.2 QNU Kernel x86_64\n");
        else log_write("QNU\n");
    } else if (streq(a,"echo")) { log_write(rest); log_write("\n"); }
    else if (streq(a,"pwd")) { log_write(cwd); log_write("\n"); }
    else if (streq(a,"cd")) { const char *t = *p1? r1 : "/"; vfs_node_t*n=vfs_lookup(t); if(n && n->type==VFS_DIR) scp(cwd,t,128); else log_write("cd: not found\n"); }
    else if (streq(a,"ls")) { vfs_ls(*p1?r1:cwd); }
    else if (streq(a,"cat")) { vfs_node_t*n=vfs_lookup(*p1?r1:"/hello.txt"); if(n){ char b[256]; int r=vfs_read(n,0,b,255); if(r>0){b[r]=0; log_write(b);} else log_write("\n"); } else log_write("cat: not found\n"); }
    else if (streq(a,"touch")) { if(*p1){ vfs_node_t*n=vfs_create(r1,VFS_FILE); if(n) log_write(""); else log_write("touch: err\n"); } }
    else if (streq(a,"mkdir")) { if(*p1){ if(vfs_mkdir(r1)){} else log_write("mkdir: err\n"); } }
    else if (streq(a,"rm")) { if(*p1){ if(vfs_remove(r1)==0){} else log_write("rm: err\n"); } }
    else if (streq(a,"cp")) { if(*p1&&*p2){ if(vfs_copy(r1,r2)==0){} else log_write("cp: err\n"); } }
    else if (streq(a,"mv")) { if(*p1&&*p2){ if(vfs_rename(r1,r2)==0){} else log_write("mv: err\n"); } }
    else if (streq(a,"ps")) { sched_ps(); }
    else if (streq(a,"df")) { const struct qnu_boot_info*bi=boot_info_get(); log_printf("Filesystem 1K-blocks Used Available Use%% Mounted\nramfs %lu %lu %lu 0%% /\n", bi->total_memory/1024, (bi->total_memory-bi->usable_memory)/1024, bi->usable_memory/1024); }
    else if (streq(a,"mount")) {
        if(*p1 && streq(p1,"-t")){
            /* mount -t fat32 <source> <target> */
            char dummy[16], fs[16], src[32], tgt[64]; const char *r=rest; next_arg(&r,dummy,16); next_arg(&r,fs,16); next_arg(&r,src,32); next_arg(&r,tgt,64);
            if(streq(fs,"fat32")){
                const char *blkname = src; if(starts(blkname,"/dev/")) blkname=src+5;
                extern int fat32_fsck(const char*, unsigned long long);
                /* Find the first FAT32 partition (MBR type 0B/0C or any GPT entry). */
                partition_t parts[4]; u64 first=0;
                int np=part_scan_gpt(blkname,parts,4);
                if(np<=0) np=part_scan_mbr(blkname,parts,4);
                for(int pi=0;pi<np;pi++){
                    if(parts[pi].gpt || parts[pi].type==0x0B || parts[pi].type==0x0C){ first=parts[pi].first_lba; break; }
                }
                extern int vfs_mount_fat32(const char*,unsigned long long,const char*);
                int mn=vfs_mount_fat32(blkname,first,*tgt?tgt:"/mnt"); if(mn>=0){ fat32_fsck(blkname,first); log_printf("mount: fat32 mounted, %d files\n", mn); } else { if(mount_add(src,*tgt?tgt:"/mnt","fat32",first)==0){fat32_fsck(blkname,first);log_write("mount: fat32 registered (no files)\n");} else log_write("mount: err\n"); }
            } else log_write("mount: only -t fat32 supported currently\n");
        } else { log_write("ramfs on / type ramfs (rw,subvol,cow,checksum)\n"); mount_list(); }
    }
    else if (streq(a,"umount")) {
        char target[128];
        resolve_path(*p1 ? r1 : "/mnt", target, 128);
        if (streq(target,"/")) { log_write("umount: cannot unmount root\n"); }
        else if (mount_lookup(target)) {
            if (mount_remove(target)==0) log_printf("umount: %s unmounted\n", target);
            else log_write("umount: err\n");
        } else log_write("umount: not mounted\n");
    }
    else if (streq(a,"fsck")) {
        extern int fat32_fsck(const char*,unsigned long long);
        const char *blkname=*p1?p1:"vda"; if(starts(blkname,"/dev/")) blkname=p1+5;
        partition_t parts[4]; u64 first=0;
        int np=part_scan_gpt(blkname,parts,4);
        if(np<=0) np=part_scan_mbr(blkname,parts,4);
        for(int pi=0;pi<np;pi++){
            if(parts[pi].gpt || parts[pi].type==0x0B || parts[pi].type==0x0C){ first=parts[pi].first_lba; break; }
        }
        if(fat32_fsck(blkname,first)==0) log_write("fsck: ok\n"); else log_write("fsck: err\n");
    }
    else if (streq(a,"env")) { log_write("PATH=/bin\nHOME=/home/kullanici\nSHELL=/bin/qsh\nOS=QNU\n"); }
    else if (streq(a,"id")||streq(a,"whoami")) { log_write("kullanici uid=0 gid=0\n"); }
    else if (streq(a,"date")) { rtc_time_t rt; rtc_get_display_time(&rt); log_printf("%u-%u-%u %u:%u:%u\n", (u32)rt.year, (u32)rt.month, (u32)rt.day, (u32)rt.hour, (u32)rt.minute, (u32)rt.second); }
    else if (streq(a,"uptime")) { extern u64 pit_get_ticks(void); u64 t=pit_get_ticks(); log_printf("uptime %lu seconds\n", t/100); }
    else if (streq(a,"free")) { const struct qnu_boot_info*bi=boot_info_get(); u64 t=0,u=0; heap_stats(&t,&u); log_printf("mem total=%luMB usable=%luMB free_pages=%lu heap_used=%lu\n", bi->total_memory/1024/1024, bi->usable_memory/1024/1024, pmm_free_pages(), u); }
    else if (streq(a,"sysctl")) { log_write("kernel.name=QNU\nkernel.version=0.1\nkernel.arch=x86_64\nvm.heap=free-list\nfs.root=ramfs\n"); }
    else if (streq(a,"info")) { vfs_info(*p1?r1:cwd); }
    else if (streq(a,"subvol")) { if(*p1){ if(vfs_subvol_create(r1)){} else log_write("subvol: err\n"); } }
    else if (streq(a,"snap")) { if(*p1&&*p2){ if(vfs_snapshot(r1,r2)==0){} else log_write("snap: err\n"); } else log_write("usage: snap <src> <dst>\n"); }
    else if (streq(a,"wifi")) { pci_wireless_dump(); log_write("WiFi stack: not implemented\n"); }
    else if (streq(a,"bluetooth")) { pci_wireless_dump(); log_write("BLE stack: not implemented\n"); }
    else if (streq(a,"pci")) { pci_dump(); }
    else if (streq(a,"acpi")) { acpi_dump(); }
    else if (streq(a,"cpu")) { cpu_info_dump(); }
    else if (streq(a,"mem")) { const struct qnu_boot_info*bi=boot_info_get(); log_printf("total=%luMB usable=%luMB free_pages=%lu\n", bi->total_memory/1024/1024, bi->usable_memory/1024/1024, pmm_free_pages()); }
    else if (streq(a,"heap")) { u64 t=0,u=0; heap_stats(&t,&u); log_printf("heap total=%lu used=%lu free=%lu\n", t,u,t-u); }
    else if (streq(a,"memmap")) { struct limine_memmap_response *mm=boot_memmap(); if(!mm) log_write("no memmap\n"); else for(u64 i2=0;i2<mm->entry_count;i2++){ struct limine_memmap_entry*e=mm->entries[i2]; log_printf(" %x base=%lx len=%lx\n", e->type,e->base,e->length);} }
    else if (streq(a,"ticks")) { extern u64 pit_get_ticks(void); log_printf("ticks=%lu sched=%lu\n", pit_get_ticks(), sched_get_ticks()); }
    else if (streq(a,"tables")) {
        int ok = qnu_tables_selftest();
        log_printf("tables kat=%s crc32c(123456789)=%08x sys_write=%s unicode_upper(a)=%c\n",
                   ok == 0 ? "PASS" : "FAIL", qnu_crc32c((const u8*)"123456789", 9),
                   qnu_syscall_name(1), (char)qnu_unicode_upper('a'));
    }
    else if (streq(a,"layout")) {
        if (*p1 && p1[0] >= '0' && p1[0] <= '7' && p1[1] == 0) {
            u32 idx = (u32)(p1[0] - '0');
            kbd_set_layout(idx);
            log_printf("layout: %s\n", kbd_layout_label(idx));
        } else {
            log_printf("active layout: %s (0-7 to switch)\n", kbd_layout_label(kbd_get_layout()));
        }
    }
    else if (streq(a,"reboot")) { log_write("Rebooting...\n"); acpi_reboot(); }
    else if (streq(a,"shutdown")||streq(a,"poweroff")) { log_write("Shutting down...\n"); acpi_shutdown(); }
    else if (streq(a,"clear")) { console_buf_clear(); console_clear(); }
    else if (streq(a,"exec")) { if(*p1){ /* parse simple argv */ char *exec_argv[16]; int ai=0; const char *r=rest; char tmp[32]; /* first token already p1; parse rest */ exec_argv[ai++]=r1; { char skip[32]; next_arg(&r,skip,32); } while(ai<15){ next_arg(&r,tmp,32); if(!*tmp) break; char *arg=(char*)kmalloc(32); if(!arg) break; int k=0; while(tmp[k]&&k<31){arg[k]=tmp[k];k++;} arg[k]=0; exec_argv[ai++]=arg; } exec_argv[ai]=0; int rc=proc_exec(r1,exec_argv,NULL); for(int k=1;k<ai;k++) kfree(exec_argv[k]); log_printf("[exec] rc=%d\n", rc); } else log_write("usage: exec /bin/hello\n"); }
    else if (streq(a,"version")) { log_write("QNU Kernel 0.2\n"); }
    else if (len>0) { log_printf("sh: command not found: %s\n", a); }
}

void shell_init(void) {
    len=0; ready=true; scp(cwd,"/",128);
    log_write("\nQNU shell ready (GNU/FreeBSD-like builtins). Type 'help'.\n");
    prompt();
#ifdef QNU_TEST_AUTOEXEC
    run_cmd("exec /bin/hello");
#endif
#ifdef QNU_TEST_FORK
    run_cmd("exec /bin/testfork");
#endif
#ifdef QNU_TEST_SIG
    run_cmd("exec /bin/testsig");
#endif
#ifdef QNU_TEST_ABI
    run_cmd("exec /bin/testabi");
#endif
#ifdef QNU_TEST_APPDEMO
    run_cmd("exec /bin/qnu_appdemo");
#endif
}
void shell_input_char(char c) {
    if(!ready) return; if(c=='\r') c='\n';
    if(c=='\n'){ log_write("\n"); buf[len]=0; run_cmd(buf); len=0; prompt(); return; }
    if((c=='\b'||c==127)&&len>0){ len--; log_write("\b \b"); return; }
    if(c>=32 && c<127 && len<159){ buf[len++]=c; char s[2]={c,0}; log_write(s); }
}
void shell_poll(void) { if (inb(0x3FD) & 1) { char c=(char)inb(0x3F8); shell_input_char(c); } }
