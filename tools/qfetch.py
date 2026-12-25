#!/usr/bin/env python3
import os, platform, socket, shutil

logo = r'''
   ____  _   _ _   _ 
  / __ \| | | | \ | |
 | |  | | | | |  \| |
 | |  | | | | | . ` |
 | |__| | |_| | |\  |
  \___\_\\___/|_| \_|
'''

def info():
    return [
        ("OS", "QNU 0.2-christmas"),
        ("Host", socket.gethostname()),
        ("Kernel", platform.release()),
        ("Arch", platform.machine()),
        ("CPU", platform.processor() or "unknown"),
        ("Shell", os.environ.get("SHELL","fish")),
        ("Terminal", os.environ.get("TERM","xterm")),
        ("Uptime", "now"),
        ("Packages", "coreutils"),
        ("Memory", "n/a"),
    ]

def main():
    lines = logo.strip("\n").splitlines()
    data = info()
    width = max(len(l) for l in lines)
    n = max(len(lines), len(data))
    for i in range(n):
        left = lines[i] if i < len(lines) else " " * width
        if i < len(data):
            k,v = data[i]
            right = f"\x1b[1;36m{k}\x1b[0m: {v}"
        else:
            right = ""
        print(f"{left.ljust(width)}   {right}")

if __name__ == "__main__":
    main()
