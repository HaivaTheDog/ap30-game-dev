"""The simulated AP30: the Cart Player's core from sdk/, with free letters, as WebAssembly. Used by build.py and by the page it makes."""
import pathlib, re, struct, subprocess, sys
root = pathlib.Path(__file__).resolve().parent.parent; here = root / "preview"; sdk = root / "sdk"
sys.path.insert(0, str(sdk / "tools"))

THEME = """#define TH_ACCENT 0xfd2au
#define TH_BRIGHT 0xfef2u
#define TH_MID 0x5617u
#define TH_DIM 0x53d1u
#define TH_BORDER 0x19c9u
#define TH_SEL_BG 0x1a2au
#define MENU_FOCUS 0x1a2au
#define MENU_BAND 0x08e5u
#define MENU_EDGE 0x19c9u
#define MENU_IMAGE 24
#define MENU_TOP 100
#define MENU_HEIGHT 24
"""

def letters(name, high):
    """95 letters as the core wants them: two bytes a row, then the width.
    They are not the player's own, which belong to Hidizs. Capitals get more room here, as most are wider there."""
    out = {}
    for c in (here / name).read_text().split("STARTCHAR")[1:]:
        n = int(re.search(r"ENCODING (\d+)", c)[1]); rows = re.search(r"BITMAP\n(.*?)ENDCHAR", c, re.S)[1].split()
        wide = (8 if high == 16 else 6) + (2 if chr(n).isupper() or chr(n) in "mw#&@%" else 0)
        assert len(rows) == high
        out[n] = b"".join(struct.pack(">H", int(r, 16) << 8) for r in rows) + bytes([wide])
    return [out[n] for n in range(32, 127)]

def title_bar():
    from PIL import Image, ImageDraw
    im = Image.new("RGB", (296, 24)); ImageDraw.Draw(im).rounded_rectangle((26, 0, 269, 23), 10, (12, 30, 41), (25, 56, 74))
    return [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for y in range(24) for x in range(296) for r, g, b in (im.getpixel((x, y)),)]

def make(work):
    """player.wasm, made again only if something in it changed."""
    from toolchain import command
    work.mkdir(parents=True, exist_ok=True); rows = lambda l: ",\n".join("{" + ",".join(map(str, r)) + "}" for r in l)
    head = THEME + "".join(f"static const u8 font_{n}[95][{2 * h + 1}]={{\n{rows(letters(f'letters-{h}.bdf', h))}}};\n" for n, h in (("small", 12), ("large", 16)))
    head += "static const u16 title_bar[]={" + ",".join(map(str, title_bar())) + "};\n"
    out = work / "player.wasm"; sources = [sdk / "carts/player/core/player.c", sdk / "carts/player/core/thumb.c"]
    stamp = head + "".join(p.read_text() for p in sources); note = work / "stamp"
    if out.exists() and note.exists() and note.read_text() == stamp: return out
    (work / "assets.h").write_text(head); objs = []
    for p in sources:
        objs.append(str(work / (p.stem + ".o")))
        subprocess.run([*command("clang"), "--target=wasm32-unknown-unknown", "-O2", "-ffreestanding", "-fno-builtin", "-fvisibility=hidden", "-w", f"-I{sdk / 'common/libc'}", f"-I{work}", "-c", str(p), "-o", objs[-1]], check=True)
    subprocess.run([*command("wasm-ld"), "--no-entry", "--export-dynamic", "-z", "stack-size=65536", *objs, "-o", str(out)], check=True)
    note.write_text(stamp); return out

FAULTS = {1: "It read memory that isn't its own", 2: "It wrote to memory that isn't its own", 3: "It jumped to a place that isn't code", 4: "It used an address that isn't a multiple of 4",
          5: "It ran an instruction the player doesn't have", 6: "It ran for too long without returning (an endless loop?)", 7: "It used more stack than a game may (big arrays inside functions? make them static)",
          8: "It gave the player a bad address", 10: "It gave the player a value that isn't allowed"}
BUTTONS = {"RIGHT": 4, "LEFT": 8, "UP": 16, "DOWN": 32, "B": 64, "A": 128, "START": 256}

class Fault(Exception): pass

class Player:
    def __init__(self, wasm):
        import wasmtime as w
        self.store = w.Store(); self.it = w.Instance(self.store, w.Module.from_file(self.store.engine, str(wasm)), []).exports(self.store); self.mem = self.it["memory"]; self.now = 1000; self.turn = 0; self.left = False
    def call(self, f, *a): v = self.it[f](self.store, *a); return v & 0xffffffff if isinstance(v, int) else v
    def put(self, at, data): self.mem.write(self.store, data, at)
    def get(self, at, n): return bytes(self.mem.read(self.store, at, at + n))
    def string(self, at): return self.get(at, 80).split(b"\0")[0].decode("ascii", "replace")
    def info(self, n): return self.call("cart_info", n)
    def begin(self, blob):
        self.blob = blob; self.left = False; self.call("power"); self.call("set_time", self.now); self.put(self.call("clock_in"), struct.pack("<4BH2B", 12, 30, 0, 0, 2027, 1, 1))
        self.put(self.call("cart_file"), blob); why = self.call("cart_open", len(blob))
        if why: raise Fault(f"the player would refuse this file (reason {why})")
        self.call("cart_start"); self.ok(); self.call("cart_paint"); self.ok()
    def ok(self):
        f = self.info(0)
        if f: raise Fault(f"{FAULTS.get(f, 'It stopped')}. In the function {self.string(self.call('where', self.info(2))) or '(unknown)'}, called from {self.string(self.call('where', self.info(3))) or '(unknown)'}. Address {self.info(1):#x}.")
    def music(self, on):
        self.call("set_music", int(on))
        if on: self.put(self.call("sound_in"), b"".join(struct.pack("<2h", v, v) for i in range(1024) for v in (int(12000 * ((i * 7 % 200) / 100 - 1)),))); self.call("sound", 1024)
        else: self.call("sound_off")
    def event(self, k):
        if self.left: return
        if self.call("cart_key", k) & 3: self.call("cart_stop"); self.left = True
        self.ok()
    def step(self, n=1):
        """n turns of the player's main loop, about 1/50 second each."""
        for _ in range(n):
            self.now += 2; self.call("every_tick", self.now)
            if self.left: return
            self.call("cart_pass", 1023); self.ok(); self.turn += 1
            if self.turn & 1: self.call("cart_paint"); self.ok()           # the player, too, draws about every other turn
    def tap(self, b): self.event(1 << 28 | b); self.step(3); self.event(4 << 28 | b); self.step(2)
    def hold(self, b, turns):
        self.event(1 << 28 | b)
        for i in range(turns):
            if i == 20: self.event(2 << 28 | b)
            elif i > 20 and not (i - 20) % 6: self.event(3 << 28 | b)
            self.step()
        self.event((5 if turns > 20 else 4) << 28 | b); self.step()
    def picture(self):
        from PIL import Image
        return Image.frombytes("RGBA", (296, 240), self.get(self.call("screen"), 296 * 240 * 4)).convert("RGB")
    def notes(self): n = self.info(15); return [(self.string(self.call("log_text", i)), self.call("log_number", i)) for i in range(max(0, n - 64), n)]
