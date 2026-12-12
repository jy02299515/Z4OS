#!/usr/bin/env python3
"""把 rocknix-joypad.c 从 input_polled_dev 旧 API 移植到 6.1 的 input_setup_polling 新 API。

顺序很重要：先整体替换 probe 里的分配/注册块，再做回调签名与取 drvdata 的替换。
用法: python3 port-to-6.1.py rocknix-joypad.c rocknix-joypad-6.1.c
"""
import re
import sys
from pathlib import Path

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
s = src.read_text(encoding="utf-8", errors="replace")


def sub(old, new):
    global s
    if old not in s:
        raise SystemExit("未找到片段：\n" + old[:200])
    s = s.replace(old, new, 1)


# 1) 头文件：6.1 移除了 input-polldev.h；它原本顺带引入 input.h，这里显式补上
sub("#include <linux/input-polldev.h>\n", "#include <linux/input.h>\n")

# 2) 结构体自带 input 成员，poll_dev 字段直接删除
s, n1 = re.subn(r"\tstruct input_polled_dev\s*\*poll_dev;\n", "", s, count=1)
if n1 != 1:
    raise SystemExit("结构体字段删除失败")

# 2b) 函数内的局部 poll_dev 声明：删掉，保留 input 那一行
s, n2 = re.subn(r"\n\tstruct input_polled_dev\s*\*poll_dev;\n", "\n", s, count=1)
if n2 != 1:
    raise SystemExit("局部声明替换失败")

# 3) probe 里的分配 + 注册（原始 5.10 写法）
sub("""\tpoll_dev = devm_input_allocate_polled_device(dev);
\tif (!poll_dev) {
\t\tdev_err(dev, "no memory for polled device\\n");
\t\treturn -ENOMEM;
\t}

\tpoll_dev->private\t= joypad;
\tpoll_dev->poll\t\t= joypad_poll;
\tpoll_dev->poll_interval\t= joypad->poll_interval;
\tpoll_dev->open\t\t= joypad_open;
\tpoll_dev->close\t\t= joypad_close;

\tinput = poll_dev->input;""",
"""\tinput = devm_input_allocate_device(dev);
\tif (!input) {
\t\tdev_err(dev, "no memory for input device\\n");
\t\treturn -ENOMEM;
\t}

\tinput_set_drvdata(input, joypad);
\tinput->open  = joypad_open;
\tinput->close = joypad_close;
\tinput_setup_polling(input, joypad_poll);
\tinput_set_poll_interval(input, joypad->poll_interval);""")

# 4) 注册调用
sub("input_register_polled_device(poll_dev)", "input_register_device(input)")

# 5) 保存句柄
s = s.replace("joypad->poll_dev = poll_dev;", "joypad->input = input;")

# 6) 回调签名
s = re.sub(r"struct input_polled_dev\s*\*poll_dev", "struct input_dev *input", s)
s = s.replace("poll_dev->private", "joypad_from_input(input)")
s = s.replace("poll_dev->input", "input")
# 回调内部把 poll_dev 当参数传递的地方
s = s.replace("(poll_dev)", "(input)")

# 7) open 需要返回 int
sub("static void joypad_open(struct input_dev *input)",
    "static int joypad_open(struct input_dev *input)")
sub("""\tdev_info(joypad->dev, "%s : opened\\n", __func__);
}""",
"""\tdev_info(joypad->dev, "%s : opened\\n", __func__);
\treturn 0;
}""")

# 8) 轮询间隔：旧版直接改字段
sub("""\tif (poll_dev->poll_interval != joypad->poll_interval) {
\t\tmutex_lock(&joypad->lock);
\t\tpoll_dev->poll_interval = joypad->poll_interval;
\t\tmutex_unlock(&joypad->lock);
\t}""",
"""\tif (joypad->applied_poll_interval != joypad->poll_interval) {
\t\tmutex_lock(&joypad->lock);
\t\tjoypad->applied_poll_interval = joypad->poll_interval;
\t\tinput_set_poll_interval(input, joypad->poll_interval);
\t\tmutex_unlock(&joypad->lock);
\t}""")

# 9) 辅助函数 + 结构体字段
sub("/*----------------------------------------------------------------------------*/\nstatic void joypad_gpio_check",
"""/*----------------------------------------------------------------------------*/
static inline struct joypad *joypad_from_input(struct input_dev *input)
{
\treturn input_get_drvdata(input);
}

/*----------------------------------------------------------------------------*/
static void joypad_gpio_check""")

sub("\tint poll_interval;", "\tint poll_interval;\n\tint applied_poll_interval;")

dst.write_text(s, encoding="utf-8")
print(f"written {dst} ({len(s.splitlines())} lines)")
