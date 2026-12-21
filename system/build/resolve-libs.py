#!/usr/bin/env python3
"""解析目标二进制的动态依赖，输出需要拷贝的库文件路径（递归，含符号链接目标）。

用法: python3 resolve-libs.py <target_root> <binary1> [binary2 ...]
输出: 每行一个库的绝对路径（相对 target_root 的路径形式，如 /lib/libc.so.6）
"""
import os
import re
import subprocess
import sys

READELF = "aarch64-linux-gnu-readelf"


def needed(path):
    try:
        out = subprocess.run([READELF, "-d", path], capture_output=True, text=True).stdout
    except Exception:
        return []
    return re.findall(r"Shared library: \[(.+?)\]", out)


def find_lib(root, name):
    for d in ("/lib", "/usr/lib", "/lib64", "/usr/lib64"):
        p = os.path.join(root + d, name)
        if os.path.exists(p):
            return d + "/" + name
    # 兜底：全盘找
    for dp, _, files in os.walk(root):
        if name in files:
            rel = os.path.join(dp, name)[len(root):]
            return rel
    return None


def main():
    root = sys.argv[1]
    queue = list(sys.argv[2:])
    seen = set()
    result = []
    while queue:
        binp = queue.pop(0)
        for lib in needed(binp):
            if lib in seen:
                continue
            seen.add(lib)
            rel = find_lib(root, lib)
            if rel:
                result.append(rel)
                queue.append(root + rel)
            else:
                print(f"!! 未找到 {lib}（被 {os.path.basename(binp)} 需要）", file=sys.stderr)
    for r in sorted(set(result)):
        print(r)


if __name__ == "__main__":
    main()
