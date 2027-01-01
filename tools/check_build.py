"""Checks build.py and that MAKE-A-GAME.md tells the truth: its examples, and every mistake it describes with what the build then says.
Needs only requirements.txt. About half a minute."""
import concurrent.futures as F, json, os, pathlib, re, shutil, subprocess, sys, tempfile
root = pathlib.Path(__file__).resolve().parent.parent
doc = (root / "MAKE-A-GAME.md").read_text(encoding="utf-8")
ICON = ["#......#"] * 8
def game(body, draw="AP30->fill(0, 0, 295, 239, n++);", key="(void)how; n += button == CART_A; return 0;", top="", tick="AP30->redraw(0);", file="T", **about):
    return "/* CART\n" + json.dumps({"file": file, "name": "Test", "icon": ICON, **about}) + f"""\n*/\n#include "kit.h"\nstatic int n; {top}
static void start(void) {{ {body} AP30->redraw(1); }}
static void tick(unsigned passed) {{ (void)passed; {tick} }}
static void draw(int all) {{ (void)all; {draw} }}
static int key(unsigned button, unsigned how) {{ {key} }}
CART = {{ start, tick, draw, key, 0 }};\n"""
def png(path, size, colour=(200, 90, 40, 255), frames=1):
    from PIL import Image, ImageDraw
    im = Image.new("RGBA", size, (0, 0, 0, 0)); d = ImageDraw.Draw(im); w = size[0] // frames
    for i in range(frames): d.rectangle((i * w + 2, 2, i * w + w - 3, size[1] - 3), fill=(colour[0], colour[1], min(255, colour[2] + 60 * i), 255))
    im.save(path)
def cave(p):
    (p / "cave.c").write_text('#include "kit.h"\nstatic int bag;\nstatic void start(void) { AP30->given(&bag, sizeof bag); AP30->redraw(1); }\nstatic void draw(int all) { (void)all; AP30->fill(0, 0, 295, 239, 0x1234 + bag); }\nstatic int key(unsigned b, unsigned how) { if (how == CART_PRESS && b == CART_A) AP30->part(0, &bag, sizeof bag); return b == CART_B; }\nCART = { start, 0, draw, key, 0 };\n')
PIC = 'kit_sky(0, 239, 0, 0xffff); if (!kit_picture(A_HOG, n / 9, n % 400 - 50, 90, n & 64)) bad++; n++;'
CASES = {                                                                  # name: (source, what the report must say, files beside it)
    "good": (game("", draw="kit_sky(0, 239, 0, 0xffff); kit_disc(n++ % 296, 90, 20, 0xf800);"), "it works", None),
    "compiler": (game("gone();"), "call to undeclared function 'gone'", None),
    "float": (game("static volatile float f = 1; f = f * 1.5f; n = (int)f;"), "__aeabi_f", None),
    "double": (game("static volatile double f = 1; f = f / 3; n = (int)f;"), "__aeabi_d", None),
    "long": (game("static volatile long long f = 99; f = f / 7; n = (int)f;"), "ldiv", None),
    "json": (game("").replace('"name"', 'name'), "isn't correct JSON", None),
    "block": ('#include "kit.h"\n', "must begin with a /* CART", None),
    "icon": (game("", icon=["#"] * 7), "8 rows of 8", None),
    "play": (game("", play=["jump"]), "\"play\" doesn't know 'jump'", None),
    "array": (game("", top="static volatile int grid[8];", key="(void)how; static volatile int far = 2000000; grid[far] = button; n++; return 0;"), "wrote to memory that isn't its own. In the function key", None),
    "loop": (game("", key="(void)how; (void)button; for (;;) __asm__(\"\");"), "endless loop?), In the function key".replace("), ", "). "), None),
    "stack": (game("", top="static void fill(volatile char *p) { for (int i = 0; i < 9000; i += 50) p[8999 - i] = 1; }", draw="volatile char big[9000]; fill(big); AP30->fill(0, 0, 295, 239, big[5] + n++);"), "more stack than a game may", None),
    "code": (game("n = big[n + 5];", top="static const volatile int big[9000] = {1};"), "too much code", None),
    "variables": (game("big[n] = 1;", top="static volatile int big[20000];"), "too many variables", None),
    "still": (game("", draw="AP30->fill(0, 0, 99, 99, 0xffff);"), "ever changed, whatever was pressed", None),
    "cut": (game("", draw='kit_text(20, 20, 90, "Far too long for its box", n++, CART_TEXT_CENTRE);'), "Cut short", None),
    "wide": (game("", draw='AP30->text(20, 20, 90, "Far too long for its box", n++, CART_TEXT_CENTRE);'), "Too wide", None),
    "pictures": (game("", draw=PIC, key="n += kit_key(button, how) == CART_A; return 0;", top="static int bad;", tick="AP30->redraw(0);", pictures={"HOG": {"file": "hog.png", "frames": 3}}, play=["wait 30", "shot"]), "it works", lambda p: png(p / "hog.png", (120, 40), frames=3)),
    "backdrop": (game("", draw="n += kit_backdrop(A_WOOD, 0, 239); kit_disc(n % 296, 100, 9, 0xffff);", backdrops={"WOOD": "wood.png"}), "it works", lambda p: png(p / "wood.png", (296, 240))),
    "small": (game("", backdrops={"WOOD": "wood.png"}), "must be 296 x 240", lambda p: png(p / "wood.png", (100, 100))),
    "parts": (game("AP30->given(&n, sizeof n);", key="if (how == CART_PRESS && button == CART_A) AP30->part(PART_CAVE, &n, sizeof n); return 0;", parts=[{"name": "CAVE", "sources": ["cave.c"]}], play=["A", "shot", "A", "shot"]), "it works", cave),
}
def one(name):
    source, says, beside = CASES[name]
    with tempfile.TemporaryDirectory() as d:
        d = pathlib.Path(d)                                               # a copy of the project as a stranger has it
        for f in ("build.py", "kit", "sdk", "preview", "tools"): (shutil.copytree if (root / f).is_dir() else shutil.copy)(root / f, d / f)
        (d / "games").mkdir(); (d / "build").mkdir(); shutil.copytree(root / "build/player", d / "build/player")
        if beside: (d / f"games/{name}").mkdir(); beside(d / f"games/{name}")
        (d / (f"games/{name}/{name}.c" if beside else f"games/{name}.c")).write_text(source)
        r = subprocess.run([sys.executable, "build.py"], cwd=d, capture_output=True, text=True); out = r.stdout + r.stderr
        assert says in out, (name, says, out[-1500:]); assert (r.returncode == 0) == (": it works" in out), (name, r.returncode, out[-800:])
        if r.returncode: assert "Give this whole text to your AI" in out, out
        if name == "good": assert "Look at this" not in out and (d / "out/T.GAM").exists() and (d / "out/T.html").stat().st_size > 50000, out
        if name in ("pictures", "backdrop", "parts"): assert "refused" not in out and "first picture is a single" not in out.replace("single colour", "single colour" if name != "parts" else ""), out
        if name == "pictures": from PIL import Image; im = Image.open(d / "out/T-2.png"); assert any(c == (200, 90, 41) or abs(c[0] - 200) < 9 and abs(c[1] - 90) < 9 for _, c in im.getcolors(99999)), "the picture is there"
        if name == "parts": from PIL import Image; assert Image.open(d / "out/T-2.png").getpixel((9, 99)) != Image.open(d / "out/T-3.png").getpixel((9, 99))
    return name
def document():
    for m in re.finditer(r"This is `(games/\w+\.c)`.*?```c\n(.*?)```", doc, re.S): assert m[2].strip() == (root / m[1]).read_text().strip(), m[1] + " in the document is an older one"
    assert len(re.findall(r"This is `games/", doc)) == 2
    kit = "".join(p.read_text() for p in (root / "kit").glob("*.h")); cart = (root / "sdk/carts/cart.h").read_text()
    for f in set(re.findall(r"\bkit_\w+|KIT_\w+", doc)) - {"kit_"}: assert re.search(rf"\b{f}\b", kit), f + " is in the document but not in the toolkit"
    for f in set(re.findall(r"AP30->(\w+)", doc)) - {"name"}: assert re.search(rf"\(\*{f}\)", cart), f + " is no function of the player"
    for f in set(re.findall(r"\bCART_[A-Z_]*[A-Z]\b", doc)): assert re.search(rf"\b{f}\b", cart), f
    return "document"
if __name__ == "__main__":
    print(document()); subprocess.run([sys.executable, "build.py"], cwd=root, check=True, stdout=subprocess.DEVNULL); names = sys.argv[1:] or list(CASES); bad = 0
    with F.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as pool:
        for n, f in {n: pool.submit(one, n) for n in names}.items():
            try: f.result()
            except AssertionError as e: bad += 1; print("FAILED", e)
    print(f"{len(names) - bad} of {len(names)} cases behave as the document says"); sys.exit(bool(bad))
