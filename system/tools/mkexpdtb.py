#!/usr/bin/env python3
"""给当前正式 DTB 的 DTS 追加实验频率档（2016/2040/2064/2088），用于 PLL 指纹测试。
用法: mkexpdtb.py <in.dts> <out.dts>
"""
import sys

src, dst = sys.argv[1], sys.argv[2]
s = open(src, encoding='utf-8', errors='replace').read()

EXTRA = [
    # (hz, base_uv, L2_uv) —— 都用 1992 那档的 1.125V，保证只有频率是变量
    (2016000000, 0x118c30, 0x112a88),
    (2040000000, 0x112a88, 0x112a88),
    (2064000000, 0x112a88, 0x112a88),
    (2088000000, 0x112a88, 0x112a88),
]

anchor = 'opp-1992000000 {'
i = s.find(anchor)
if i < 0:
    print('!! 找不到 1992 档，无法定位插入点')
    sys.exit(1)
end = s.find('\n\t\t};', i) + len('\n\t\t};')

blocks = []
for hz, base, l2 in EXTRA:
    name = 'opp-%d' % hz
    if name in s:
        continue
    hi, lo = hz >> 32, hz & 0xFFFFFFFF
    lines = ['\n\t\t%s {' % name,
             '\t\t\topp-supported-hw = <0xf9 0xffff>;',
             '\t\t\topp-hz = <0x%x 0x%x>;' % (hi, lo),
             '\t\t\topp-microvolt = <0x%x 0x%x 0x118c30>;' % (base, base)]
    for k in range(5):
        uv = l2 if k == 2 else base
        lines.append('\t\t\topp-microvolt-L%d = <0x%x 0x%x 0x118c30>;' % (k, uv, uv))
    lines += ['\t\t\tclock-latency-ns = <0x9c40>;', '\t\t};']
    blocks.append('\n'.join(lines))

s = s[:end] + ''.join(blocks) + s[end:]
open(dst, 'w', encoding='utf-8').write(s)
print('已追加实验档: 2016/2040/2064/2088')
