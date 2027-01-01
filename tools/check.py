"""Checks the toolkit and the test cart. Needs the firmware project (AP30_SDK), built, and a Python with Pillow and Unicorn: its own .venv.
The parts run side by side: check.py, or check.py PART for one."""
import ctypes as C, os, pathlib, random, re, struct, subprocess, sys, tempfile, time, zlib
root = pathlib.Path(__file__).resolve().parent.parent
sdk = pathlib.Path(os.environ.get("AP30_SDK", pathlib.Path.home() / "ap30-saves"))
sys.path[:0] = [str(root / "tools"), str(sdk / "tools"), str(sdk / "carts/player")]
RIGHT, LEFT, UP, DOWN, B, A, START = 4, 8, 16, 32, 64, 128, 256
PRESS, HOLD, REPEAT, TAP = (n << 28 for n in (1, 2, 3, 4))
CART = root / "build/KITTEST.GAM"
GAPS = (0, 2, 4, 6, 8, 10, 14, 20)
def extra_at(b):
    code, data = struct.unpack_from("<2I", b, 16); return 512 + code + data + 511 & ~511
def sealed(b):
    """A file damaged on purpose, with its outer sums put right: only the toolkit's own are left to notice."""
    b = bytearray(b); e = extra_at(b); n = struct.unpack_from("<I", b, 28)[0]
    struct.pack_into("<I", b, 36, zlib.crc32(b[e:e + n])); struct.pack_into("<I", b, 508, zlib.crc32(b[:508])); return bytes(b)
def symbols(name="kittest"):
    from toolchain import tool
    out = subprocess.run([tool("llvm-nm"), str(root / f"build/obj/{name}/{name}/cart.elf")], capture_output=True, text=True, check=True).stdout
    return {p[2]: int(p[0], 16) for p in map(str.split, out.splitlines()) if len(p) == 3}

def kit():
    with tempfile.TemporaryDirectory() as d:
        subprocess.run(["cc", "-std=gnu11", "-O1", "-Wall", "-Wextra", "-Wno-unused-function", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-I" + str(root / "kit"),
                        "-I" + str(root / "build/src/kittest"), "-I" + str(sdk / "carts"), "-o", d + "/t", str(root / "tools/check_host.c")], check=True)
        return subprocess.run([d + "/t"], check=True, capture_output=True, text=True).stdout.strip()

class Player:
    """The Cart Player's core: stops at any bad memory access, endless loop or full stack."""
    def __init__(self):
        import build as player
        d = tempfile.mkdtemp(); peek = pathlib.Path(d) / "peek.c"
        peek.write_text('unsigned cpu_read(void*,unsigned,int);\nvoid cpu_write(void*,unsigned,unsigned,int);\n__attribute__((visibility("default"),used)) void poke(unsigned at,unsigned v,int n){cpu_write(0,at,v,n);}\n__attribute__((visibility("default"),used)) unsigned peek(unsigned at,int n){return cpu_read(0,at,n);}\n')
        here = pathlib.Path(player.CORE[0]).parent; core = pathlib.Path(player.CORE[0]).read_text()
        core = re.sub(r'#include "([^"]+)"', lambda m: f'#include "{(here / m[1]).resolve()}"' if (here / m[1]).exists() else m[0], core)
        (pathlib.Path(d) / "player.c").write_text(core); player.CORE = [str(pathlib.Path(d) / "player.c")] + player.CORE[1:] + [str(peek)]
        L = self.L = C.CDLL(player.library(d)); self.at = symbols(); self.now = 1000
        for f in ("cart_file", "clock_in", "sound_in", "frame", "cart_saves"): getattr(L, f).restype = C.c_void_p
        for f in ("cart_info", "cart_key", "cart_open", "cart_start", "peek"): getattr(L, f).restype = C.c_uint32
        L.where.restype = C.c_char_p; self.fresh()
    def fresh(self): C.memset(self.L.cart_saves(), 255, self.L.cart_saves_size())
    def begin(self, blob):
        L = self.L; L.power(); L.set_time(self.now); C.memmove(L.clock_in(), bytes([12, 0, 0, 0]) + struct.pack("<H", 2027) + bytes([1, 1]), 8)
        L.set_music(0); L.sound_off(); C.memmove(L.cart_file(), blob, len(blob))
        assert not L.cart_open(len(blob)) and not L.cart_start(); L.cart_paint(); self.ok("start")
    def ok(self, what): assert not self.L.cart_info(0), (what, "fault", self.L.cart_info(0), self.L.where(self.L.cart_info(2)))
    def one(self, key=0):
        self.now += 2; L = self.L; L.every_tick(self.now); L.cart_pass(1023); out = L.cart_key(key); L.cart_paint(); self.ok(hex(key)); return out
    def tap(self, k): self.one(PRESS | k); self.one(); return self.one(TAP | k)
    def rest(self, n):
        for _ in range(n): self.one()
    def var(self, name, off=0, n=4):
        if name not in self.at: name, off = f"{name}.{off // 4}", off % 4                  # the compiler split the struct
        return self.L.peek(self.at[name] + off, n)
    def rows(self): b = C.string_at(self.L.frame(0), 190 * 592) + C.string_at(self.L.frame(1), 50 * 592); return lambda x, y: struct.unpack_from("<H", b, (y * 296 + (x ^ 1)) * 2)[0]
    def shot(self, name):
        from PIL import Image
        at = self.rows(); im = Image.new("RGB", (296, 240)); im.putdata([((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31) for y in range(240) for x in range(296) for v in (at(x, y),)])
        (root / "out").mkdir(exist_ok=True); im.save(root / f"out/{name}.png")

def cart():
    p = Player(); blob = CART.read_bytes(); p.begin(blob)
    for n in range(6): assert p.var("page") == n, n; p.rest(40); p.shot(f"page{n + 1}"); p.tap(RIGHT)
    assert p.var("page") == 0
    assert not p.var("kept", 2, 1), "a pause counts as looked at only after a few seconds"
    p.rest(200); assert p.var("kept", 2, 1) == 1; p.tap(RIGHT); p.begin(blob); assert p.var("kept", 2, 1) == 1, "and that is remembered"
    # No letter goes beyond its box on the text page: round each box is nothing but paper.
    for _ in range(3): p.tap(RIGHT)
    p.rest(5); at = p.rows(); paper = 0x10c4
    for x0, y0, x1, y1 in [(24, 38 + 19 * i, 115, 55 + 19 * i) for i in range(4)] + [(130, 38, 271, 107), (24, 118, 223, 133)]:
        for x in range(x0 - 1, x1 + 2): assert at(x, y0 - 1) == at(x, y1 + 1) == paper, (x, y0)
        for y in range(y0, y1 + 1): assert at(x0 - 1, y) == at(x1 + 1, y) == paper and at(x0, y) == at(x1, y) == 0x31a8, (x0, y)
    # Saves: kept over switching off, and refused by nobody.
    p.tap(LEFT); assert p.var("page") == 2; was = p.var("found")
    for i in range(3): p.tap(A); p.rest(4); assert p.var("kept", 4) == i + 1 and p.var("answer") == 1
    p.begin(blob); assert p.var("found") == 3; p.tap(UP)
    for _ in range(2): p.tap(UP)
    p.tap(A); p.begin(blob); assert p.var("kept", 1, 1) == 1 << 3, "a pause that was marked is remembered"
    # Reads: all right; then one word of the file is damaged, and one lies where another should.
    p.tap(RIGHT); p.rest(3000); assert p.var("tests") > 2900 and not p.var("wrong") and not p.var("refused")
    bad = bytearray(blob); e = extra_at(blob)
    for i in range(0, 320 * 1024, 2048): bad[e + i:e + i + 4] = blob[e + 4096:e + 4100] if i != 4096 else blob[e + i:e + i + 4]
    p.fresh(); p.begin(sealed(bad)); p.tap(RIGHT); p.rest(600); assert p.var("wrong") and not p.var("first", 0) % 2048 and p.var("first", 4) == 4096, "it tells where the wrong bytes came from"
    p.shot("wrong"); note = blob.index(b"This text was"); bad = bytearray(blob); bad[note] ^= 1
    p.begin(sealed(bad)); p.tap(RIGHT); p.rest(200); assert p.var("kit_reads", 8) > 0 and not p.var("kit_held", 4), "a damaged piece is never shown"
    rng = random.Random(3); p.begin(blob)
    for _ in range(6000): p.one(rng.choice((0, 0, 0, *(w | k for w in (PRESS, HOLD, REPEAT, TAP) for k in (RIGHT, LEFT, UP, DOWN, A, START)))))
    return "Test cart: every page, text in its boxes, saves over switching off, wrong reads found and explained, 6,000 random buttons"

def real(pieces, gaps=(), seed=0):
    """In the player's own cart host and display service; only the panel driver is stood in for."""
    os.chdir(sdk)
    import verify_carts as V
    from unicorn import UC_HOOK_CODE
    v, c = V.v, V.c
    blob = CART.read_bytes(); suite, tbl = "build/suite_orange", v.load_fw_table(); stubs = v.build_hifiyf23_stubs(tbl); c.load_fonts(suite)
    disk = V.fat_disk({"X.GAM": blob}); whole = disk
    if pieces: disk = V.in_pieces(disk, blob)
    m = V.Rig(suite, tbl, stubs, V.MENU, disk); m = V.Rig(suite, tbl, stubs, V.HOST, disk, arg=m.pick("Kit Test"))
    uc, CALLBACK, at = m.m.uc, 0x03002000, symbols(); panel, sends = bytearray(592 * 240), []
    uc.mem_write(0x030701e4 + 0x14, struct.pack("<I", CALLBACK | 1)); uc.mem_write(CALLBACK, struct.pack("<H", 0x4770))
    def put(*_):
        y0, y1 = uc.reg_read(v.UC_ARM_REG_R1), uc.reg_read(v.UC_ARM_REG_R3); source = struct.unpack("<I", uc.mem_read(uc.reg_read(v.UC_ARM_REG_SP), 4))[0]
        panel[y0 * 592:(y1 + 1) * 592] = uc.mem_read(source, (y1 - y0 + 1) * 592); sends.append((m.m.t, y0, y1))
    uc.hook_add(UC_HOOK_CODE, put, begin=CALLBACK, end=CALLBACK)
    def one(key=0): m.one(key); uc.mem_write(0x03024eb0, b"\0"); m.m.call(0x03065866)
    def tap(k): one(PRESS | k); one(); one(TAP | k)
    def rest(n):
        for _ in range(n): one()
    var = lambda n, off=0: struct.unpack("<I", uc.mem_read(at[n] + off, 4))[0]
    if pieces:
        uc.mem_write(at["luck"], struct.pack("<I", 1000003 * seed + 1)); tap(RIGHT); rest(375)
        assert var("tests") > 370 and not var("wrong") and not var("refused"), (var("tests"), var("wrong"), var("refused"))
        for _ in range(4): tap(RIGHT); rest(6); assert bytes(panel) == m.screen()
        return f"On the player's own code, with the file in pieces: {var('tests')} reads, all right"
    for _ in range(GAPS.index(gaps[0])): tap(UP)
    for g in gaps:
        assert GAPS[var("gap")] == g; rest(10); del sends[:]; rest(150)
        steps = [b[0] - a[0] for a, b in zip(sends, sends[1:]) if a[1] != b[1]]; near = [s for s in steps if s < 50]
        assert len(near) >= 3 and {y for _, *y in sends for y in [tuple(y)]} == {(0, 189), (190, 239)}, (g, sends[:6])
        assert all(s == g for s in near), (g, near)
        rest(40); tap(UP)
    return f"On the player's own code: pauses of {', '.join(map(str, gaps))} ticks on the screen page are exactly that long"

def letters():
    """The widths a game measures by itself are the player's own, in the player's own code."""
    import kit as K
    gam = K.build(root / "carts/letters", measure=True); os.chdir(sdk)
    import verify_carts as V
    v, c = V.v, V.c; suite, tbl = "build/suite_orange", v.load_fw_table(); stubs = v.build_hifiyf23_stubs(tbl); c.load_fonts(suite); disk = V.fat_disk({"X.GAM": gam.read_bytes()})
    m = V.Rig(suite, tbl, stubs, V.MENU, disk); m = V.Rig(suite, tbl, stubs, V.HOST, disk, arg=m.pick("Letters"), text=True); at = symbols("letters")
    for _ in range(4): m.one()
    assert m.m.uc.mem_read(at["done"], 1) == b"\1"; got = bytes(m.m.uc.mem_read(at["found"], 190)); want = bytes(sum(K.widths(), []))
    assert got == want, [(chr(32 + i % 95), i // 95, a, b) for i, (a, b) in enumerate(zip(got, want)) if a != b]
    return "On the player's own code: a game measures all 190 letters right"

PARTS = {"kit": kit, "letters": letters, "cart": cart, **{f"real {i}": lambda i=i: real(False, GAPS[2 * i:2 * i + 2]) for i in range(4)}, **{f"pieces {i}": lambda i=i: real(True, seed=i + 1) for i in range(4)}}
if __name__ == "__main__":
    if len(sys.argv) > 1: print(PARTS[sys.argv[1]]()); sys.exit()
    t = time.time(); jobs = {n: subprocess.Popen([sys.executable, __file__, n], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for n in PARTS}; bad = 0
    for n, j in jobs.items():
        out = j.communicate()[0].strip(); bad |= j.returncode; took = time.time() - t; print(out if not j.returncode else f"{n} FAILED\n{out[-1500:]}")
    print(f"{'FAILED' if bad else 'All passed'} in {time.time() - t:.0f} s"); sys.exit(bad)
