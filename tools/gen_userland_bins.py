#!/usr/bin/env python3
"""Regenerate kernel/core/userland_bins.c from scripts/build_userland.sh output."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN_DIR = os.path.join(ROOT, 'build', 'user')
OUT = os.path.join(ROOT, 'kernel', 'core', 'userland_bins.c')
NAMES = ['hello', 'uname', 'echo', 'cat', 'init', 'ls', 'sh',
         'testfork', 'testsig', 'testabi', 'qnu_appdemo']

lines = [
    '#include <qnu/vfs.h>',
    '#include <qnu/log.h>',
    '#include <qnu/types.h>',
]
for name in NAMES:
    data = open(os.path.join(BIN_DIR, name + '.elf'), 'rb').read()
    lines.append(f'static const u8 bin_{name}[] = {{')
    for i in range(0, len(data), 12):
        lines.append('' + ','.join('0x%02x' % b for b in data[i:i + 12]) + ',')
    lines.append('};')
    lines.append(f'static const u32 bin_{name}_size = {len(data)};')
lines.append('void userland_install(void){')
for name in NAMES:
    lines.append(f'  {{ vfs_node_t*n=vfs_create("/bin/{name}",VFS_FILE); if(n) vfs_write(n,0,bin_{name},bin_{name}_size); }}')
lines.append('}')
lines.append('')
with open(OUT, 'w') as f:
    f.write('\n'.join(lines))
print('wrote', OUT, '(%d bytes, %d binaries)' % (os.path.getsize(OUT), len(NAMES)))
