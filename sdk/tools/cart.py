#!/usr/bin/env python3
"""Build and check game carts (docs/carts.md).

    cart.py build carts/hello [carts/cove ...] [--out build/carts]
    cart.py check FILE.GAM [...]

A cart's folder holds cart.json and its C sources. cart.json:
    file      the file's name without .GAM, up to 8 letters and digits
    name      shown in the Game menu, up to 23 characters
    version, author
    icon      8 strings of 8 characters; anything but a dot or a space is lit
    sources   C files, from the cart's folder
    defines   names to define, if any
    optimize  "Os" draws faster and takes more code space; else "Oz", as small as possible
    in_dark   true if tick() goes on while the screen is off
    api       the version of the functions it needs: 3 with parts, else 2, unless you say so
    extra     a file of pictures or levels that AP30->read() reads, or
    extra_tool  a script here that writes it: script.py OUTPUT
    parts     more programs in the same file, each with all of the room for code
              and variables: [{"name": "CAVE", "sources": ["cave.c"], "defines": []}].
              AP30->part(1, ...) goes to the first of them. Every program is
              built with CART_PART as its own number (0 is the cart's own
              sources) and PART_CAVE and so on for the others.
    broken    true for a test cart that is wrong on purpose: it is built although it fails the checks
"""
import argparse, json, os, re, struct, subprocess, sys, tempfile, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from toolchain import command

HEADER = open(os.path.join(ROOT, "carts", "cart.h"), encoding="utf-8").read()
LIMITS = {k: int(n, 0) for k, n in re.findall(r"^#define (CART_\w+)\s+(\w+?)u?(?:\s|$)", HEADER, re.M)}
HEAD = "<8s4H4I2I24x24s12s28s8s372xI"      # parts and parts_at are the first 8 of the 24
PARTS_AT = 40
assert struct.calcsize(HEAD) == 512
IN_DARK = 1
NAMES = b"NAME"              # behind the extra data: the functions' names, for the Cart Player's reports
LIST_SIZE = {1: 76, 2: 84, 3: 92}          # bytes of function list in each version
CODE_ROOM = LIMITS["CART_CODE_END"] - LIMITS["CART_CODE"]
PART_MAX = int(re.search(r"CART_PARTS = (\d+)", HEADER)[1])
DATA_ROOM = LIMITS["CART_DATA_END"] - LIMITS["CART_DATA"]


def pad(data, to):
    return data + bytes(-len(data) % to)


def text(s, size, what):
    if not s.isascii() or not s.isprintable() or not s or len(s) >= size:
        sys.exit(f"{what} {s!r}: 1 to {size - 1} plain characters")
    return s.encode()


def read_elf(path):
    """The linker's file: {section: (bytes, size)} and [(address, type as nm shows it, name)]."""
    b = open(path, "rb").read()
    at, size, n, names = struct.unpack_from("<I", b, 32)[0], *struct.unpack_from("<3H", b, 46)
    heads = [struct.unpack_from("<10I", b, at + i * size) for i in range(n)]
    word = lambda table, i: b[table[4] + i:b.index(0, table[4] + i)].decode()
    sections = {word(heads[names], h[0]): (b"" if h[1] == 8 else b[h[4]:h[4] + h[5]], h[5]) for h in heads}
    symbols = []
    for h in heads:
        if h[1] == 2:                       # the symbol table; its names are in section h[6]
            for i in range(h[4] + 16, h[4] + h[5], 16):
                name, value, _, info, _, where = struct.unpack_from("<3I2BH", b, i)
                if name and info & 15 < 3 and where:
                    code = 0 < where < n and heads[where][2] & 4
                    symbols.append((value, "w" if info >> 4 == 2 else "t" if code else "d", word(heads[h[6]], name)))
    return sections, symbols


def compile_cart(folder, about, work):
    flags = ["--target=thumbv7m-none-eabi", "-mcpu=cortex-m3", "-mthumb", "-" + about.get("optimize", "Oz"), "-std=c99", "-ffreestanding", "-fno-builtin",
             "-nostdlib", "-ffunction-sections", "-fdata-sections", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
             # Addresses are then plain words in the code, where check() finds them.
             "-mno-movt", "-w", "-I" + os.path.join(ROOT, "common", "libc"), "-I" + os.path.join(ROOT, "carts"), "-I" + folder]
    flags += ["-D" + d for d in about.get("defines", [])]
    objs = []
    for i, src in enumerate([os.path.join(folder, s) for s in about["sources"]] + [os.path.join(ROOT, "carts", "mem.c")]):
        objs.append(os.path.join(work, f"{i}_{os.path.splitext(os.path.basename(src))[0]}.o"))
        subprocess.run([*command("clang"), *flags, "-c", src, "-o", objs[-1]], check=True)
    elf = os.path.join(work, "cart.elf")
    subprocess.run([*command("ld.lld"), "-T", os.path.join(ROOT, "carts", "cart.ld"), "--gc-sections", "-o", elf, *objs,
                    "-Map=" + os.path.join(work, "cart.map")], check=True)
    sections, symbols = read_elf(elf)
    at = {n: a for a, _, n in symbols}
    parts = [sections.get(s, (b"", 0))[0] for s in (".text", ".data")]
    assert at["cart"] == LIMITS["CART_CODE"], "the CART must come first"
    names = sorted((a & ~1, n) for a, kind, n in symbols if kind == "t" and n[0] != "$")
    names = b"".join(struct.pack("<I", a) + n.encode()[:60] + b"\0" for a, n in names if a < LIMITS["CART_CODE_END"])
    return parts[0], parts[1], at["__bss_end"] - at["__data_end"], NAMES + struct.pack("<I", len(names)) + names


def build(folder, out_dir, work_dir=None):
    """Build one cart. Returns the path of its .GAM file. The compiler's files
    stay in work_dir, if given (cart.map and cart.elf help to find a bug), and
    never beside the cart: that folder is copied to the player."""
    if work_dir is None:
        with tempfile.TemporaryDirectory() as d:
            return build(folder, out_dir, d)
    about = json.load(open(os.path.join(folder, "cart.json"), encoding="utf-8"))
    name = about["file"].upper()
    if not re.fullmatch(r"[A-Z0-9]{1,8}", name):
        sys.exit(f"{folder}: file must be 1 to 8 letters and digits")
    work = os.path.join(work_dir, name.lower())
    os.makedirs(work, exist_ok=True)
    os.makedirs(out_dir, exist_ok=True)
    parts = about.get("parts", [])
    if len(parts) > PART_MAX or any(not re.fullmatch(r"[A-Z][A-Z0-9_]*", p["name"]) for p in parts) or len({p["name"] for p in parts}) != len(parts):
        sys.exit(f"{folder}: up to {PART_MAX} parts, each with a name of its own in capitals")
    if parts and about.get("api", 3) < 3:
        sys.exit(f"{folder}: parts need version 3 of the functions")
    known = [f"PART_{p['name']}={i + 1}" for i, p in enumerate(parts)]
    def program(what, about, number, work):
        code, data, bss, names = compile_cart(folder, {**about, "defines": about.get("defines", []) + known + [f"CART_PART={number}"] * bool(parts)}, work)
        code, data = pad(code, 4), pad(data, 4)
        if len(code) > CODE_ROOM:
            sys.exit(f"{what}: {len(code) - CODE_ROOM} bytes too much code and constants (room for {CODE_ROOM})")
        if len(data) + bss > DATA_ROOM:
            sys.exit(f"{what}: {len(data) + bss - DATA_ROOM} bytes too many variables (room for {DATA_ROOM})")
        return code, data, bss, names
    code, data, bss, names = program(name, about, 0, work)
    extra = b""
    if "extra_tool" in about:
        path = os.path.join(work, "extra.bin")
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", about["extra_tool"]), path], check=True, stdout=subprocess.DEVNULL)
        extra = open(path, "rb").read()
    elif "extra" in about:
        extra = open(os.path.join(folder, about["extra"]), "rb").read()
    rows = about["icon"]
    if len(rows) != 8 or any(len(r) != 8 for r in rows):
        sys.exit(f"{folder}: the icon is 8 rows of 8")
    icon = bytes(sum((c not in ". ") << 7 - x for x, c in enumerate(r)) for r in rows)
    api = about.get("api", 3 if parts else 2)
    def header(code, data, bss, extra=b"", parts=0, parts_at=0):
        head = bytearray(struct.pack(HEAD, b"AP30CART", LIMITS["CART_FORMAT"], api, IN_DARK * bool(about.get("in_dark")), 0,
                         len(code), len(data), bss, len(extra), zlib.crc32(code + data), zlib.crc32(extra),
                         text(about["name"], 24, "name"), text(about["version"], 12, "version"), text(about["author"], 28, "author"), icon, 0))
        struct.pack_into("<2I", head, PARTS_AT, parts, parts_at)
        struct.pack_into("<I", head, 508, zlib.crc32(head[:508]))
        return bytes(head)
    # Behind the pictures and levels, so that those stay where they are: the list of parts, then each of them.
    lines, parts_at = [], 0
    if parts:
        extra = pad(extra, 4)
        parts_at, places, images = len(extra), [], b""
        for i, p in enumerate(parts):
            at = os.path.join(work, p["name"].lower())
            os.makedirs(at, exist_ok=True)
            c, d, b, n = program(f"{name}, {p['name']}", p, i + 1, at)
            places.append(parts_at + 4 * len(parts) + len(images))
            images += pad(header(c, d, b) + c + d + n, 4)
            lines.append(f"[cart      ]   part {i + 1}, {p['name']}: code {len(c)}/{CODE_ROOM} B, variables {len(d) + b}/{DATA_ROOM} B")
        extra += struct.pack(f"<{len(places)}I", *places) + images
    head = header(code, data, bss, extra, len(parts), parts_at)
    blob = pad(head + code + data, 512) + extra + names
    path = os.path.join(out_dir, name + ".GAM")
    open(path, "wb").write(blob)
    print(f"[cart      ] {name}.GAM: code {len(code)}/{CODE_ROOM} B, variables {len(data) + bss}/{DATA_ROOM} B, "
          f"extra {len(extra)} B, file {len(blob)} B")
    for line in lines:
        print(line)
    problems = check(blob)
    if problems and not about.get("broken"):
        sys.exit(f"{path}:\n  " + "\n  ".join(problems))
    return path


def check(blob, whole=None):
    """What is wrong with a cart, as far as its file can tell. An empty list
    is no promise that it behaves. With `whole`, blob is a part of that cart."""
    if len(blob) < 512 or blob[:8] != b"AP30CART":
        return ["not a cart"]
    (_, form, api, flags, spare, code_n, data_n, bss, extra_n, crc, extra_crc,
     name, version, author, icon, head_crc) = struct.unpack_from(HEAD, blob)
    if head_crc != zlib.crc32(blob[:508]):
        return ["the header is damaged"]
    if form != LIMITS["CART_FORMAT"] or not 1 <= api <= LIMITS["CART_API"]:
        return [f"format {form}, functions {api}: this tool knows {LIMITS['CART_FORMAT']} and {LIMITS['CART_API']}"]
    bad = []
    parts, parts_at = struct.unpack_from("<2I", blob, PARTS_AT)
    if any(blob[48:64]) or any(blob[136:508]) or spare or flags & ~IN_DARK:
        bad.append("the header uses fields that have no meaning yet")
    for what, field in (("name", name), ("version", version), ("author", author)):
        s = field.split(b"\0")[0]
        if not s or not s.isascii() or not s.decode("latin-1").isprintable() or any(field[len(s):]) or len(s) == len(field):
            bad.append(f"the {what} isn't plain text")
    if code_n % 4 or data_n % 4 or not 20 <= code_n <= CODE_ROOM or data_n + bss > DATA_ROOM:
        return bad + ["its code or variables don't fit"]
    if whole and (parts or parts_at or extra_n or blob[64:88] != whole[64:88] or api != struct.unpack_from("<H", whole, 10)[0]):
        return bad + ["its header isn't that of a part of this cart"]
    extra_at = 512 + code_n + data_n + (0 if whole else 511) & (~0 if whole else ~511)
    names = blob[extra_at + extra_n:]
    if whole:                                   # the next part follows, up to 3 bytes on
        names = names[:8 + struct.unpack_from("<I", names, 4)[0]] if names[:4] == NAMES else b""
    if len(blob) < extra_at + extra_n or names and (names[:4] != NAMES or len(names) < 8 or struct.unpack_from("<I", names, 4)[0] != len(names) - 8):
        return bad + ["the file is not as long as it should be"]
    if parts or parts_at:
        if api < 3 or not 1 <= parts <= PART_MAX or parts_at % 4 or parts_at + 4 * parts > extra_n:
            return bad + ["its list of parts is wrong"]
        for i, at in enumerate(struct.unpack_from(f"<{parts}I", blob, extra_at + parts_at)):
            if at % 4 or at + 512 > extra_n:
                bad.append(f"part {i + 1} isn't in the file")
            else:
                bad += [f"part {i + 1}: {problem}" for problem in check(blob[extra_at + at:extra_at + extra_n], blob)]
    code, data = blob[512:512 + code_n], blob[512 + code_n:512 + code_n + data_n]
    if crc != zlib.crc32(code + data):
        bad.append("the code is damaged")
    if extra_crc != zlib.crc32(blob[extra_at:extra_at + extra_n]):
        bad.append("the extra data is damaged")
    lo, end = LIMITS["CART_CODE"], LIMITS["CART_CODE"] + code_n
    calls = struct.unpack_from("<5I", code)
    if not calls[0] or any(p and not (p & 1 and lo < p < end) for p in calls):
        bad.append("start, tick, draw, key and stop must be in its code")
    # Addresses of the player that aren't the screen or the function list.
    ours = ((lo, end + 1), (LIMITS["CART_DATA"], LIMITS["CART_DATA_END"] + 1), (LIMITS["CART_CODE_END"], LIMITS["CART_CODE_END"] + LIST_SIZE[api]),
            (LIMITS["CART_FB_A"], LIMITS["CART_FB_A"] + 190 * 592 + 1), (LIMITS["CART_FB_B"], LIMITS["CART_FB_B"] + 50 * 592 + 1))
    half = struct.unpack(f"<{code_n // 2}H", code)
    # The constants the code loads (ldr from beside it), and every word of its data.
    words = {4 * i: w for i, w in enumerate(struct.unpack(f"<{data_n // 4}I", data))}
    found = [(LIMITS["CART_DATA"] + i, w) for i, w in words.items()]
    i, pool = 10, set()                         # the five pointers come first
    while i < len(half) - 1:
        if 2 * i in pool:                       # a constant, not code
            i += 2
            continue
        h, at, wide = half[i], None, half[i] >> 11 in (29, 30, 31)
        if h >> 11 == 9:
            at = (2 * i + 4 & ~3) + 4 * (h & 255)
        elif h & 0xff7f == 0xf85f:
            at = (2 * i + 4 & ~3) + (half[i + 1] & 0xfff) * (1 if h & 0x80 else -1)
        elif h == 0xf2c0 and half[i + 1] & 0xf000 == 0x3000 and half[i + 1] & 0xff < 10:
            bad.append(f"0x{lo + 2 * i:08x} makes an address in pieces; build with -mno-movt")
        if at is not None and 0 <= at <= code_n - 4 and at % 4 == 0:
            pool.add(at)
            found.append((lo + at, struct.unpack_from("<I", code, at)[0]))
        i += 1 + wide
    for at, w in sorted(set(found)):
        # For rows of the second block the compiler starts from where row 0 would be.
        row0 = LIMITS["CART_FB_B"] - 190 * 592
        if row0 <= w < LIMITS["CART_FB_B"] and (w - row0) % 592 == 0:
            continue
        if 0x03000000 <= w < 0x030a0000 and not any(a <= w < b for a, b in ours):
            bad.append(f"0x{at:08x} holds 0x{w:08x}, which belongs to the player")
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=("build", "check"))
    ap.add_argument("paths", nargs="+")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "carts"))
    a = ap.parse_args()
    if a.what == "build":
        for folder in a.paths:
            build(folder, a.out, os.path.join(ROOT, "build", "obj_carts"))
        return
    failed = False
    for path in a.paths:
        problems = check(open(path, "rb").read())
        failed |= bool(problems)
        print(f"{path}: " + ("passed the checks" if not problems else "\n  ".join(["NOT GOOD", *problems])))
    sys.exit(failed)


if __name__ == "__main__":
    main()
