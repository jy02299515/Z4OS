#!/usr/bin/env python3
"""按批次把 z4os-shell 单文件函数搬到模块（分批拆分用）。
用法: python3 tools/split_batch.py tools/batch1.json
"""
import io, json, re, sys, os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
APP = os.path.join(ROOT, "src", "app.c")
HDR = os.path.join(ROOT, "include", "z4os.h")

FN = re.compile(r"^(static\s+)?[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\(")
SEC = re.compile(r"^/\* -+ (.+?) -+ \*/$")
PROTO_LINE = re.compile(r"^(static\s+)?[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\([^;]*\)\s*;\s*$")

def read(path): return io.open(path, encoding="utf-8").read()
def write(path, s): io.open(path, "w", encoding="utf-8", newline="\n").write(s)

def before_endif(h, block):
    idx = h.rfind("#endif")
    if idx < 0:
        return h + "\n" + block + "\n"
    return h[:idx] + block + "\n" + h[idx:]

def count_elems(init):
    depth = 0; n = 0; started = False; cur = False
    for ch in init:
        if ch == "{":
            depth += 1
            if depth == 1: started = True; cur = False
        elif ch == "}":
            depth -= 1
            if depth == 0 and started:
                if cur or n: n += 1
                break
        elif depth == 1:
            if ch == ",": n += 1
            elif not ch.isspace(): cur = True
    return n

def extern_of(decl):
    s = decl.strip()[len("static "):]
    s = re.sub(r"/\*.*?\*/", "", s).strip().rstrip(";")
    parts, depth, cur = [], 0, ""
    for ch in s:
        if ch in "([{": depth += 1
        if ch in ")]}": depth -= 1
        if ch == "," and depth == 0:
            parts.append(cur); cur = ""
        else:
            cur += ch
    parts.append(cur)
    out = [p.split("=")[0].strip() for p in parts if p.split("=")[0].strip()]
    return "extern " + ", ".join(out) + ";"

def main():
    spec = json.load(io.open(sys.argv[1], encoding="utf-8"))
    lines = read(APP).split("\n")
    g = next(i for i, l in enumerate(lines) if "全局变量" in l and l.startswith("/*"))
    p0 = next(i for i, l in enumerate(lines) if i > g and l.startswith("/* ---------------- 函数原型"))
    p1 = next(i for i, l in enumerate(lines) if i > p0 and l.startswith("/* ----------------"))

    head = lines[:g+1]
    globals_block = lines[g+1:p0]
    protos = lines[p0+1:p1]
    body = lines[p1:]

    # 收集函数块
    starts = []
    for i, l in enumerate(body):
        m = FN.match(l)
        if m and not l.rstrip().endswith(";"):
            if any("{" in body[k] for k in range(i, min(i+6, len(body)))):
                starts.append((i, m.group(2)))
    blocks = {}
    for k, (i, name) in enumerate(starts):
        end = starts[k+1][0] if k+1 < len(starts) else len(body)
        blocks[name] = body[i:end]

    moved = {}
    missing = []
    for mod, fns in spec["modules"].items():
        for f in fns:
            if f not in blocks: missing.append(f); continue
            moved[f] = mod
    if missing:
        print("缺少函数:", missing); sys.exit(2)

    h = read(HDR)
    new_blocks = []      # 追加到 z4os.h 的内容

    # --- 全局变量共享（每批都可以追加新出现的） ---
    if spec.get("share_globals"):
        new_globals, ext_lines = [], []
        for l in globals_block:
            if l.startswith("static "):
                if "struct {" in l and "icc" in l:
                    continue
                new_globals.append(l[len("static "):])
                ext_lines.append(extern_of(l))
            else:
                new_globals.append(l)
        # icc
        if not any("IccEnt" in x for x in ext_lines):
            new_globals.append("IccEnt icc[24];")
            ext_lines.append("extern IccEnt icc[24];")
        # 数组补真实长度
        app_text = "\n".join(new_globals)
        for m in re.finditer(r"^([A-Za-z_][\w \*]*?)\b([A-Za-z_]\w*)\[\]\s*=\s*\{(.*?)\};", app_text, re.M | re.S):
            n = count_elems("{" + m.group(3) + "}")
            ext_lines = [re.sub(rf"extern ([^;]*?\b{m.group(2)})\[[^\]]*\]\s*;", rf"extern \1[{n}];", e) for e in ext_lines]
        globals_block = new_globals
        if "IccEnt" not in h:
            new_blocks.append("typedef struct { char path[256]; SDL_Texture *t; } IccEnt;\n")
        new_blocks.append("/* ---------------- 全局变量（定义在 app.c） ---------------- */\n" + "\n".join(ext_lines))
        print(f"  全局 extern: {len(ext_lines)} 条")

    # --- 搬走的函数：模块文件 + 原型迁移 ---
    for mod, fns in spec["modules"].items():
        out = [f"/* {mod} —— 拆分自 z4os-shell 单文件 */", '#include "z4os.h"', ""]
        for f in fns:
            blk = [l for l in blocks[f] if not PROTO_LINE.match(l) and not SEC.match(l)]
            while blk and not blk[0].strip(): blk.pop(0)
            if blk and blk[0].startswith("static "):
                blk[0] = blk[0][len("static "):]
            out.extend(blk); out.append("")
        write(os.path.join(ROOT, "src", mod + ".c"), "\n".join(out))
        print(f"  写出 src/{mod}.c（{len(fns)} 函数）")

    moved_protos, kept_protos = [], []
    for l in protos:
        m = PROTO_LINE.match(l)
        nm = m.group(2) if m else None
        if nm in moved:
            moved_protos.append(re.sub(r"^static\s+", "", l).rstrip())
        else:
            kept_protos.append(l)

    if spec.get("export_ccpy"):
        new_blocks.append("void ccpy(char *dst, size_t n, const char *src);")
        head = [l.replace("static void ccpy(", "void ccpy(", 1) if l.startswith("static void ccpy(") else l for l in head]
    if moved_protos:
        new_blocks.append("/* ---------------- 已拆模块的原型 ---------------- */\n" + "\n".join(moved_protos))
    if spec.get("share_globals") and '#include "stb_common.h"' not in h:
        new_blocks.append('#include "stb_common.h"')

    if new_blocks:
        h = before_endif(h, "\n".join(new_blocks) + "\n")
        write(HDR, h)

    # --- 重写 app.c（删除已搬走的块） ---
    new_body, cur = [], 0
    for k, (i, name) in enumerate(starts):
        new_body.extend(body[cur:i])
        end = starts[k+1][0] if k+1 < len(starts) else len(body)
        if name not in moved:
            new_body.extend(body[i:end])
        cur = end
    new_body.extend(body[cur:])

    app_out = list(head) + globals_block + ["/* ---------------- 函数原型 ---------------- */"] + kept_protos + new_body
    write(APP, "\n".join(app_out) + "\n")
    print(f"  app.c：保留 {len(blocks)-len(moved)} 函数，搬走 {len(moved)}")

if __name__ == "__main__":
    main()
