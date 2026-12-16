#include <qnu/uaccess.h>
#include <qnu/mm.h>

bool qnu_user_range_ok(const void *p, u64 len, u64 need) {
    u64 addr = (u64)p;
    if (len == 0) return true;
    if (addr >= 0x0000800000000000ULL ||
        addr + len < addr ||
        addr + len > 0x0000800000000000ULL) return false;
    return vmm_range_ok(vmm_current_cr3(), addr, len, need);
}
