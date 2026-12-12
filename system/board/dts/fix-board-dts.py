#!/usr/bin/env python3
"""对反编译得到的板级 DTS 做定点修正（vendor DTB 里带着的问题）。

修正项：
1. eMMC(mm c@ff870000) max-frequency 52MHz → 200MHz（vendor live DTB 是 200MHz）
2. rk628@50 里 status="okay" 的那个节点 → disabled（它占着 gpio3-10，导致 I2S MCLK 抢不到、音频注册失败）

用法: python3 fix-board-dts.py <dts 文件>
"""
import re
import sys
from pathlib import Path

path = Path(sys.argv[1])
s = path.read_text(encoding="utf-8", errors="replace")
changes = []


def block_span(text, header):
    """返回 header 之后 {...} 的 (起, 止) 下标；找不到返回 None。"""
    i = text.find(header)
    if i < 0:
        return None
    b = text.find("{", i)
    if b < 0:
        return None
    depth = 0
    for j in range(b, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return b, j
    return None


# ── 1. eMMC 频率 ────────────────────────────────────────────
span = block_span(s, "mmc@ff870000 {")
if span:
    b, e = span
    block = s[b:e]
    m = re.search(r"max-frequency = <(0x[0-9a-fA-F]+)>;", block)
    if m:
        old = m.group(1)
        block = block.replace(m.group(0), "max-frequency = <0xBEBC200>;", 1)  # 200,000,000
        s = s[:b] + block + s[e:]
        changes.append(f"eMMC max-frequency {old} -> 0xBEBC200 (200MHz)")
else:
    changes.append("!! 未找到 mmc@ff870000 节点")

# ── 2. RK628：**【实验开关，默认关闭】** 去掉它的 pinctrl 申请以释放 gpio3-10 ──
#    ⚠️ 实测：这样会让 rockchip-rgb 找不到 bridge（-517），整个 display-subsystem 不绑定 → 黑屏。
#    仅在做音频实验时用环境变量开启：Z4OS_AUDIO_FIX=1 python3 fix-board-dts.py xxx.dts
import os
if os.environ.get("Z4OS_AUDIO_FIX") == "1":
    count = 0
    pos = 0
    while True:
        idx = s.find("rk628@50 {", pos)
        if idx < 0:
            break
        span = block_span(s[idx:], "rk628@50 {")
        if not span:
            break
        b = idx + span[0]
        e = idx + span[1]
        block = s[b:e]
        if 'status = "okay";' in block and "pinctrl-0" in block:
            new = re.sub(r'\n\t+pinctrl-names = "default";', "", block, count=1)
            new = re.sub(r"\n\t+pinctrl-0 = <[^;]+>;", "", new, count=1)
            s = s[:b] + new + s[e:]
            changes.append("[实验] rk628@50 移除 pinctrl（会导致黑屏，仅供音频测试）")
            count += 1
        pos = e + 1
    if count == 0:
        changes.append("!! 未找到带 pinctrl 的 rk628@50 节点")
else:
    changes.append("rk628@50 保持原样（音频实验需 Z4OS_AUDIO_FIX=1）")

# ── 3. 电源指示灯（红/蓝）：厂商 DTB 里没有，从 ROCKNIX 仓库版 DTS 补上 ──
#    blue = gpio3_17 (RK_PC1) → 全局 113
#    red  = gpio3_18 (RK_PC2) → 全局 114
if "power-leds {" not in s:
    # 3a. 根节点末尾插入 gpio-leds 设备（蓝灯 default-state=on：内核一探测就亮）
    try:
        root = s.index("\n/ {")
        rb = s.index("{", root)
        span = block_span(s[rb:], "{")
        # 直接在根块末尾（闭合大括号前）插入，满足"属性先于子节点"
        depth_end = rb
        d = 0
        for j in range(rb, len(s)):
            if s[j] == "{":
                d += 1
            elif s[j] == "}":
                d -= 1
                if d == 0:
                    depth_end = j
                    break
        led_node = (
            "\n\tpower-leds {\n"
            "\t\tcompatible = \"gpio-leds\";\n"
            "\t\tpinctrl-names = \"default\";\n"
            "\t\tpinctrl-0 = <0x2c0>;\n"
            "\n"
            "\t\tled-blue {\n"
            "\t\t\tlabel = \"power:blue\";\n"
            "\t\t\tgpios = <0x48 0x11 0x00>;\n"
            "\t\t\tdefault-state = \"on\";\n"
            "\t\t};\n"
            "\n"
            "\t\tled-red {\n"
            "\t\t\tlabel = \"power:red\";\n"
            "\t\t\tgpios = <0x48 0x12 0x00>;\n"
            "\t\t\tdefault-state = \"off\";\n"
            "\t\t};\n"
            "\t};\n"
        )
        s = s[:depth_end] + led_node + s[depth_end:]
        changes.append("注入 power-leds（blue=gpio3_17 / red=gpio3_18，蓝灯默认亮）")
    except ValueError:
        changes.append("!! 未找到根节点，无法注入 LED")

    # 3b. pinctrl 块末尾插入引脚组（0xce = pcfg-pull-none）
    try:
        pin = s.index("\tpinctrl {")
        pb = s.index("{", pin)
        d = 0
        pend = pb
        for j in range(pb, len(s)):
            if s[j] == "{":
                d += 1
            elif s[j] == "}":
                d -= 1
                if d == 0:
                    pend = j
                    break
        pin_node = (
            "\n\t\tpower-led {\n"
            "\t\t\tpower-led-pins {\n"
            "\t\t\t\trockchip,pins = <0x03 0x11 0x00 0xce>, <0x03 0x12 0x00 0xce>;\n"
            "\t\t\t\tphandle = <0x2c0>;\n"
            "\t\t\t};\n"
            "\t\t};\n"
        )
        s = s[:pend] + pin_node + s[pend:]
        changes.append("注入 power-led-pins pinctrl")
    except ValueError:
        changes.append("!! 未找到 pinctrl 节点")
else:
    changes.append("power-leds 已存在，跳过")

# ── 4. OTG 口工作模式──
#    默认 host：OTG 口可接键盘/U 盘（需内核开 CONFIG_USB_DWC3_DUAL_ROLE 或 HOST）
#    跑 USB 反向网卡时用：Z4OS_OTG_MODE=peripheral
#    双角色（需 extcon 能正确检测）：Z4OS_OTG_MODE=otg
#    只改 usbdrd 里的 dwc3 节点（fe500000），不影响 EHCI 上的 USB Wi-Fi
import re as _re
_otg = os.environ.get("Z4OS_OTG_MODE", "host").strip().lower()
m = _re.search(r'(usb@fe500000\s*\{[^}]*?)dr_mode = "host";', s, _re.S)
if m:
    if _otg in ("peripheral", "device"):
        s = s[:m.start()] + m.group(1) + 'dr_mode = "peripheral";' + s[m.end():]
        changes.append("usb@fe500000 dr_mode: host -> peripheral（USB 反向网卡）")
    else:
        if _otg == "otg":
            s = s[:m.start()] + m.group(1) + 'dr_mode = "otg";' + s[m.end():]
            changes.append("usb@fe500000 dr_mode: host -> otg（双角色）")
        else:
            changes.append("usb@fe500000 dr_mode: host（默认，OTG 口可接键盘/U 盘）")
        # host/otg 模式必须让内核重新初始化 PHY：
        # 厂商 DTS 的 quirk-skip-phy-init 假设 U-Boot 已按 peripheral 配好 PHY，
        # 切 host 后会导致枚举 EPROTO(-71)。
        _nb = _re.search(r'(usb@fe500000\s*\{)(.*?)(\n\t\t\};)', s, _re.S)
        if _nb and 'quirk-skip-phy-init' in _nb.group(2):
            _body = _re.sub(r'\n\t*quirk-skip-phy-init;', '', _nb.group(2), count=1)
            s = s[:_nb.start()] + _nb.group(1) + _body + _nb.group(3) + s[_nb.end():]
            changes.append("usb@fe500000 移除 quirk-skip-phy-init（host 模式需内核初始化 PHY）")
else:
    changes.append("!! 未找到 usb@fe500000 的 dr_mode")

# -- 4b. CPU OPP table (final, 2026-12-07) --
# The ATF discrete rate table lists 2016MHz as 2016000063, not 2016000000.
# cpufreq works in kHz so it requests 2016000000; the firmware then fails an
# exact match, falls back to ~505MHz and poisons later high-rate requests.
# Kernel patches fix the general case (snap to nearest + relaxed max_rate);
# here we also use the exact firmware value so the OPP framework cannot
# escalate to another entry.
# Modes kept: 1800 / 2016 (@1.2V). 2208 is not in the firmware table; real
# overclocking needs a higher rail voltage on the same rate (future work).
_opp_hz = 2016000063
_uv = 1200000
_blk = (
    "\n\t\topp-%d {\n" % _opp_hz
    + "\t\t\topp-supported-hw = <0xf9 0xffff>;\n"
    + "\t\t\topp-hz = <0x%x 0x%x>;\n" % (_opp_hz >> 32, _opp_hz & 0xFFFFFFFF)
    + "\t\t\topp-microvolt = <0x%x 0x%x 0x%x>;\n" % (_uv, _uv, _uv)
    + "".join("\t\t\topp-microvolt-L%d = <0x%x 0x%x 0x%x>;\n" % (i, _uv, _uv, _uv) for i in range(5))
    + "\t\t\tclock-latency-ns = <0x9c40>;\n"
    + "\t\t};"
)
_i = s.find("opp-2016000000 {")
if _i > 0:
    _end = s.find("\n\t\t};", _i)
    if _end > 0:
        s = s[:_i] + s[_end + len("\n\t\t};"):]
        changes.append("CPU OPP: drop vendor 2016 entry")
_i18 = s.find("opp-1800000000 {")
if _i18 > 0:
    _e18 = s.find("\n\t\t};", _i18)
    if _e18 > 0:
        _pos = _e18 + len("\n\t\t};")
        s = s[:_pos] + _blk + s[_pos:]
        changes.append("CPU OPP: add 2016MHz (firmware exact 2016000063 @1.2V)")
    else:
        changes.append("!! CPU OPP: 1800 block end not found")
else:
    changes.append("!! CPU OPP: 1800 block not found")

# -- 4z. SD UHS-I support (2026-12-07) --
# Vendor tree limits SD slots to high speed (50MHz) and pins vccio_sd to 3.3V,
# so UHS is never negotiated. Both slots share that IO rail, hence UHS must be
# enabled on both at once: the rail drops to 1.8V and both cards switch
# signalling together. Measured here: 22 MB/s -> 58 MB/s sequential read.
_ldo = s.find("LDO_REG5 {")
if _ldo > 0:
    _end = s.find("\n\t\t\t\t};", _ldo)
    if _end > 0:
        _blk = s[_ldo:_end]
        _new = _blk.replace("regulator-min-microvolt = <0x325aa0>;",
                            "regulator-min-microvolt = <0x1b7740>;")
        if _new != _blk:
            s = s[:_ldo] + _new + s[_end:]
            changes.append("SD: vccio_sd min 1.8V (UHS capable)")

def _add_uhs(node):
    global s
    _i = s.find(node + " {")
    if _i < 0:
        return False
    _e = s.find("\n\t};", _i)
    if _e < 0:
        return False
    _blk = s[:_e][_i:]
    if "sd-uhs-sdr104" in _blk:
        return True
    _mark = "\n\t\tcap-sd-highspeed;"
    _m = _blk.find(_mark)
    if _m < 0:
        return False
    _pos = _i + _m + len(_mark)
    s = s[:_pos] + "\n\t\tsd-uhs-sdr104;" + s[_pos:]
    return True

_u0 = _add_uhs("mmc@ff880000")
_u1 = _add_uhs("mmc@ff890000")
changes.append("SD: sd-uhs-sdr104 both slots: %s/%s" % (_u0, _u1))


# AUDIO_FIX_A：删 rk817-sound 的 rockchip,audio-routing ─────────
# 6.1 的 rk817_codec.c 没有任何 DAPM widget（控制改成 "Playback Path" 枚举），
# DTS 里的 audio-routing 指向 5.10 时代的 HPOL/HPOR widget，
# DAPM 加路由时找不到源 widget → 返回 -ENODEV(-19) → 声卡注册失败。
span = block_span(s, "rk817-sound {")
if span:
    b, e = span
    block = s[b:e + 1]
    new = re.sub(r"\n\t*rockchip,audio-routing = [^;]*;", "", block, count=1)
    if new != block:
        s = s[:b] + new + s[e + 1:]
        changes.append("AUDIO_FIX_A: rk817-sound 删除 rockchip,audio-routing")
    else:
        changes.append("AUDIO_FIX_A: !! 没找到 rockchip,audio-routing")
else:
    changes.append("AUDIO_FIX_A: !! 没找到 rk817-sound 节点")

# ── 6. AUDIO_FIX_B2：关闭 HDMI-in 音频通路 ─────────────────────
# 更正：SAI1(ff810000) 只被 rk628-sound 引用（HDMI 输入音频），
# 扬声器走 SAI0(ff800000) + rk817-codec。SAI1 的引脚与 RK628 reset(gpio3_10)、
# SPI0/摇杆 WS2812(gpio3_12/13) 天然冲突 —— 这块板子的 HDMI-in 音频不可能工作。
# 与其做 pinctrl 手术（只会把 -22 挪到下一个引脚），不如整条通路关掉。
for node in ("sai@ff810000 {", "rk628-sound {"):
    span = block_span(s, node)
    if span:
        b, e = span
        block = s[b:e + 1]
        if 'status = "disabled";' not in block:
            new_block = re.sub(r'status = "[^"]*";', 'status = "disabled";', block, count=1)
            if new_block == block:
                new_block = block[:-1].rstrip() + '\n\t\tstatus = "disabled";\n\t'
            s = s[:b] + new_block + s[e + 1:]
            changes.append(node[:-2] + ': status -> disabled')
        else:
            changes.append(node[:-2] + ': 已是 disabled')
    else:
        changes.append('!! 未找到 ' + node)

# ── 7. adc-keys：删掉 mute-key ────────────────────────────
# 实测（2026-11-25）：这颗键没有对应物理按键 —— 按"菜单"时 ADC 通道 1 始终是
# 满量程 1023（电压不变），不会产生任何 adc-keys 事件。
# 真正的"菜单"键是手柄的 BTN_MODE(316)，走 /dev/input/event3。
def _drop_node(text, header):
    i = text.find(header)
    if i < 0:
        return text, False
    b = text.find("{", i)
    if b < 0:
        return text, False
    depth = 0
    e = -1
    for j in range(b, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                e = j
                break
    if e < 0:
        return text, False
    end = e + 1
    if end < len(text) and text[end] == ";":
        end += 1
    while end < len(text) and text[end] in " \t":
        end += 1
    if end < len(text) and text[end] == "\n":
        end += 1
    start = text.rfind("\n", 0, i) + 1
    return text[:start] + text[end:], True

base = s.find("adc-keys {")
if base >= 0:
    s, dropped = _drop_node(s, "mute-key")
    changes.append("adc-keys: " + ("删除 mute-key（无物理按键）" if dropped else "无 mute-key"))
else:
    changes.append("!! 未找到 adc-keys 节点")

# -- 4y. GPU OPP: 用固件的 900MHz 精确值（2026-12-09）--
# 固件（ATF）GPU 频率表的最后一项是 900000063（表尾项被 OR 了 0x3F，与 CPU 2016 同源）。
# 内核 clk-scmi 会把 900000000 对齐成 900000063，而 mali 拿对齐值查 OPP 表会失败：
#   mali ff320000.gpu: dev_pm_opp_set_rate: failed to find OPP for freq 900000063 (-34)
# 因此把 GPU OPP 的 900 档也改成固件精确值，与 CPU 2016 档同法。
_g = s.find("gpu-opp-table {")
if _g > 0:
    _gend = s.find("\n\t};", _g)
    _blk = s[_g:_gend]

    def _fix_gpu_opp(blk, old, new):
        i = blk.find("\n\t\t" + old + " {")
        if i < 0:
            return blk, False
        e = blk.find("\n\t\t};", i)
        if e < 0:
            return blk, False
        seg = blk[i:e]
        seg = seg.replace(old + " {", new + " {", 1)
        seg = seg.replace("opp-hz = <0x00 0x35a4e900>;",
                          "opp-hz = <0x00 0x35a4e93f>;", 1)
        return blk[:i] + seg + blk[e:], True

    _blk, _ok1 = _fix_gpu_opp(_blk, "opp-900000000", "opp-900000063")
    _blk, _ok2 = _fix_gpu_opp(_blk, "opp-j-od-900000000", "opp-j-od-900000063")
    s = s[:_g] + _blk + s[_gend:]
    changes.append("GPU OPP: 900MHz -> 900000063 (normal=%s, j-od=%s)" % (_ok1, _ok2))
    # 900 档原来 min=target=max=1.0V（零余量）→ 温度升高时 PVTM 补偿无处可去，
    # 驱动会静默退回 800。给上限留 50mV 余量（1.05V）。
    def _relax_max(blk, node):
        i = blk.find("\n\t\t" + node + " {")
        if i < 0:
            return blk, False
        e = blk.find("\n\t\t};", i)
        if e < 0:
            return blk, False
        seg = blk[i:e]
        import re as _re
        # 把该档每个 opp-microvolt(-Lx) 的"上限"（第三个数）从 0xf4240 放宽到 0x100590
        seg2, n = _re.subn(r"(opp-microvolt(?:-L\d)? = <0x[0-9a-f]+ 0x[0-9a-f]+ )0xf4240(>;)",
                           r"\g<1>0x100590\g<2>", seg)
        return blk[:i] + seg2 + blk[e:], n > 0

    _blk, _r1 = _relax_max(_blk, "opp-900000063")
    _blk, _r2 = _relax_max(_blk, "opp-j-od-900000063")
    s = s[:_g] + _blk + s[_gend:]
    changes.append("GPU OPP: 900 gear max-microvolt -> 1.05V (headroom %s/%s)" % (_r1, _r2))
else:
    changes.append("!! GPU OPP: 找不到 gpu-opp-table")

path.write_text(s, encoding="utf-8")
print("DTS 修正:")
for c in changes:
    print("  -", c)
