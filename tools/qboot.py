#!/usr/bin/env python3
import time, sys

tree = [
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
]
for line in tree:
    print(line)
    time.sleep(0.08)
print()
msg = "Qnu 0.2-christmas"
for ch in msg:
    sys.stdout.write(ch); sys.stdout.flush(); time.sleep(0.06)
print()
