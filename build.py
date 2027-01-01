#!/usr/bin/env python3
"""Builds the games in games/ for the AP30, plays each one a little to find crashes, and makes a page to try it in.

    pip install -r requirements.txt          once
    python build.py                          all of games/
    python build.py games/firefly.c          only this one

For each game, out/ then has NAME.GAM (for the player's GAMES folder), NAME.html (open it in a browser to play),
NAME-1.png and so on (what the screen showed), and report.md (what was found). MAKE-A-GAME.md explains the rest."""
import base64, json, os, pathlib, random, re, shutil, struct, sys, traceback
root = pathlib.Path(__file__).resolve().parent; out = root / "out"; work = root / "build"
os.environ["AP30_SDK"] = str(root / "sdk"); os.environ.setdefault("AP30_ZIG", "1")        # the same compiler everywhere, so the same file everywhere
sys.path[:0] = [str(root / "tools"), str(root / "preview")]

class Wrong(Exception):
    """Something the game's author can put right."""

def about(path):
    """The CART block at the top of a game's C file, or cart.json in its folder."""
    source = path
    if path.is_dir():
        if (path / "cart.json").exists(): return json.loads((path / "cart.json").read_text(encoding="utf-8")), path
        found = [p for p in sorted(path.glob("*.c")) if "/* CART" in p.read_text(encoding="utf-8")]
        if len(found) != 1: raise Wrong(f"{path.name}: one of its .c files must begin with a /* CART {{ ... }} */ block; {len(found)} do")
        source = found[0]
    text = source.read_text(encoding="utf-8"); m = re.search(r"/\* CART\s*(\{.*?\})\s*\*/", text, re.S)
    if not m: raise Wrong(f"{source.name}: it must begin with a /* CART {{ ... }} */ block")
    try: a = json.loads(m[1])
    except json.JSONDecodeError as e: raise Wrong(f"{source.name}: the CART block isn't correct JSON, line {e.lineno} of it: {e.msg}")
    a.setdefault("sources", [source.name]); return a, path

def check_about(a, name):
    a.setdefault("file", re.sub(r"[^A-Z0-9]", "", name.upper())[:8]); a.setdefault("version", "1.0"); a.setdefault("author", "AP30 community")
    if "name" not in a: raise Wrong('the CART block needs a "name"')
    if not re.fullmatch(r"[A-Z0-9]{1,8}", a["file"].upper()): raise Wrong('"file" must be 1 to 8 letters and digits')
    if not re.fullmatch(r"[ -~]{1,23}", a["name"]): raise Wrong('"name" must be 1 to 23 plain letters')
    if not re.fullmatch(r"[ -~]{1,11}", a["version"]): raise Wrong('"version" must be 1 to 11 plain letters')
    if not re.fullmatch(r"[ -~]{1,27}", a["author"]): raise Wrong('"author" must be 1 to 27 plain letters')
    i = a.get("icon", [])
    if len(i) != 8 or any(len(r) != 8 for r in i): raise Wrong(f'"icon" must be 8 rows of 8 characters; it has rows of {[len(r) for r in i]}')

def dots(im):
    def one(p):
        r, g, b, a = p
        if a < 128: return 0xf81f
        v = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
        return v - 1 if v == 0xf81f else v
    return struct.pack(f"<{im.width * im.height}H", *map(one, zip(*[iter(im.convert("RGBA").tobytes())] * 4)))

def pictures(a, folder):
    """PNG files as the toolkit reads them: kit_picture() and kit_backdrop() in kit/kit_draw.h."""
    from PIL import Image
    made = {}
    def load(name, file):
        if not re.fullmatch(r"[A-Z][A-Z0-9_]*", name): raise Wrong(f"picture {name}: its name must be in capitals, like FOX")
        if not folder.is_dir() or not (folder / file).is_file(): raise Wrong(f"picture {name}: {file} isn't in the game's folder")
        return Image.open(folder / file)
    for name, p in a.pop("pictures", {}).items():
        p = {"file": p} if isinstance(p, str) else p; im = load(name, p["file"]).convert("RGBA"); n = p.get("frames", 1)
        if im.width % n or im.width // n > 296 or im.height > 240: raise Wrong(f"picture {name}: {im.width} x {im.height} with {n} frames side by side doesn't work out")
        w = im.width // n; made[name] = struct.pack("<4H", w, im.height, n, 0) + b"".join(dots(im.crop((i * w, 0, i * w + w, im.height))) for i in range(n))
    for name, file in a.pop("backdrops", {}).items():
        im = load(name, file).convert("RGBA")
        if im.size != (296, 240): raise Wrong(f"backdrop {name}: it must be 296 x 240, not {im.width} x {im.height}")
        for i in range(15): made[name + (f"_{i}" if i else "")] = dots(im.crop((0, i * 16, 296, i * 16 + 16)))
    return made

def compile_game(a, folder, name):
    import contextlib, io, subprocess
    import kit
    src = work / "game" / name; shutil.rmtree(src, ignore_errors=True)
    if folder.is_dir(): shutil.copytree(folder, src)
    else: src.mkdir(parents=True); shutil.copy(folder, src)
    made = pictures(a, folder)
    for n, data in made.items(): (src / f"{n}.dots").write_bytes(data)
    a["assets"] = {**a.get("assets", {}), **{n: f"{n}.dots" for n in made}}; (src / "cart.json").write_text(json.dumps(a))
    # The compiler writes its complaints straight to the error stream: catch them for the report.
    log = work / "compiler.txt"; said = io.StringIO(); keep = os.dup(2)
    try:
        with open(log, "wb") as f: os.dup2(f.fileno(), 2)
        with contextlib.redirect_stdout(said): gam = kit.build(src, out, name, measure=True)
    except subprocess.CalledProcessError:
        raise Wrong("the compiler can't build it:\n\n```\n" + log.read_text(errors="replace").replace(str(work / "src" / name) + os.sep, "").strip()[:6000] + "\n```")
    except SystemExit as e: raise Wrong(str(e).replace(str(root), ""))
    finally: os.dup2(keep, 2); os.close(keep)
    return gam, said.getvalue().replace("[cart      ] ", "").strip()

def script(words):
    """"play" in the CART block: what the trial run does before it presses buttons at random."""
    import core
    for w in words:
        p = w.upper().split(); ok = p and (p[0] in core.BUTTONS and len(p) == 1 or p[0] == "HOLD" and len(p) == 3 and p[1] in core.BUTTONS and p[2].isdigit() or p[0] == "WAIT" and len(p) == 2 and p[1].isdigit() or p == ["SHOT"] or p in (["MUSIC", "ON"], ["MUSIC", "OFF"]))
        if not ok: raise Wrong(f'"play" doesn\'t know {w!r}. It knows: A, B, LEFT, RIGHT, UP, DOWN, START, "hold LEFT 50", "wait 50", "shot", "music on", "music off"')
        yield p

def try_out(wasm, gam, a):
    """Plays it on the simulated player. Returns what is worth telling, and the number of pictures."""
    import core
    p = core.Player(wasm); blob = gam.read_bytes(); tell, shots, doing = [], [], "starting"
    def shot(): shots.append(p.picture()); shots[-1].save(out / f"{gam.stem}-{len(shots)}.png")
    for old in out.glob(f"{gam.stem}-*.png"): old.unlink()
    try:
        p.begin(blob); p.step(25); shot()
        if shots[0].getcolors(1): tell.append("The first picture is a single colour. Does start() ask for AP30->redraw(1), and does draw() draw?")
        for w in script(a.get("play", [])):
            doing = "doing " + " ".join(w).lower()
            if p.left: tell.append(f"The game was already left when \"play\" came to: {' '.join(w).lower()}"); break
            if w[0] == "WAIT": p.step(int(w[1]))
            elif w[0] == "HOLD": p.hold(core.BUTTONS[w[1]], int(w[2]))
            elif w[0] == "SHOT": shot()
            elif w[0] == "MUSIC": p.music(w[1] == "ON")
            else: p.tap(core.BUTTONS[w[0]])
        doing = "leaving and opening again"; p.left or (p.call("cart_stop"), p.ok()); p.begin(blob); p.step(10)
        rng = random.Random(1); heavy = 0; changed = 0; before = p.picture().tobytes()
        for i in range(700):
            doing = f"pressing buttons at random (press {i + 1})"
            if p.left: p.begin(blob)
            if not i % 100: p.music(i // 100 % 2); p.call("set_dark", int(i == 600)); p.step(3); p.call("set_dark", 0)
            b = rng.choice((4, 8, 16, 32, 128, 128, 4, 8, 16, 32, 128, 64 if i % 9 == 0 else 128, 256 if i % 50 == 0 else 128)); p.hold(b, rng.choice((1, 2, 3, 5, 8, 30))) if rng.random() < .5 else p.tap(b)
            p.step(rng.randrange(6))
            if i % 20 == 0: now = p.picture().tobytes(); changed += now != before; before = now
        if not changed: tell.append("Nothing on the screen ever changed, whatever was pressed.")
        heavy = p.info(5)
    except core.Fault as e: shot(); raise Wrong(f"it crashed while {doing}. {e}")
    if p.info(6) > 3000: tell.append(f"It uses {p.info(6)} of 4,096 bytes of stack. Make big arrays static.")
    if heavy > 8_000_000: tell.append(f"Its slowest function takes {heavy:,} steps, which will stutter on the player: about {100 * heavy // 65_000_000 / 100} seconds. Draw less at once.")
    for text, n in dict(p.notes()).items():
        if text.startswith(("Cut short", "Too wide", "Text outside", "read() refused", "load() refused", "save() refused", "part() refused", "given() refused")): tell.append(f"{text} ({n}). " + ("It didn't fit its box: use fewer words or a wider box." if text.startswith("Cut") else "Use kit_text(), which keeps text in its box." if "ext" in text or "wide" in text else "Only static variables can be used for this, and only as many bytes as allowed."))
    return tell, len(shots), heavy

def page(wasm, gam, a):
    html = (root / "preview/page.html").read_text(encoding="utf-8")
    for k, v in (("@@NAME@@", a["name"].replace("&", "&amp;").replace("<", "&lt;")), ("@@FILE@@", gam.name), ("@@WASM@@", base64.b64encode(wasm.read_bytes()).decode()), ("@@GAM@@", base64.b64encode(gam.read_bytes()).decode())): html = html.replace(k, v)
    (out / (gam.stem + ".html")).write_text(html, encoding="utf-8")

def main(args):
    try: import core, PIL, wasmtime, ziglang                                 # noqa: F401
    except ImportError as e: sys.exit(f"{e.name} is missing. First: {pathlib.Path(sys.executable).name} -m pip install -r requirements.txt")
    games = [pathlib.Path(x).resolve() for x in args] or sorted(p for p in (root / "games").iterdir() if p.suffix == ".c" or p.is_dir() and not p.name.startswith((".", "_")))
    if not games: sys.exit("There is no game in games/ yet. MAKE-A-GAME.md explains how to make one.")
    out.mkdir(exist_ok=True); wasm = core.make(work / "player"); report, bad, files, built = [], 0, {}, {}
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(max(1, min(len(games), (os.cpu_count() or 2) - 1))) as side_by_side:
      for g in games:                                                       # built one after another, played side by side
        try:
            if not g.exists(): raise Wrong("there is no such file")
            a, folder = about(g); check_about(a, g.stem)
            if a["file"].upper() in files: raise Wrong(f'"file" is {a["file"]}, the same as in {files[a["file"].upper()]}')
            files[a["file"].upper()] = g.stem; gam, said = compile_game(a, folder, g.stem); page(wasm, gam, a); built[g] = a, gam, said, side_by_side.submit(try_out, wasm, gam, a)
        except Exception as e: built[g] = e
      for g in games:
        name = g.stem
        try:
            if isinstance(built[g], Exception): raise built[g]
            a, gam, said, played = built[g]; tell, shots, heavy = played.result()
            report.append(f"## {a['name']}: it works\n\n- {said.splitlines()[0]}\n- It was played with about 700 random button presses and didn't crash.\n- Its heaviest moment takes {heavy:,} steps: very roughly {min(50, 100 * 650_000 // (4 * 650_000 + heavy))} pictures a second on a real AP30.\n- {shots} picture{'s' * (shots != 1)} of its screen: {gam.stem}-1.png{' and on' * (shots > 1)}\n" + "".join(f"- **Look at this:** {t}\n" for t in tell) + f"\n**{gam.name}** goes into the GAMES folder of the player. Open **{gam.stem}.html** in a browser to try it first.\n")
        except Wrong as e: bad += 1; report.append(f"## {name}: it doesn't work yet\n\n{str(e)[:1].upper() + str(e)[1:]}\n\nGive this whole text to your AI and ask it to fix the game.\n")
        except Exception: bad += 1; report.append(f"## {name}: the build itself failed\n\n```\n{traceback.format_exc()[-3000:]}\n```\n")
    text = "\n".join(report); (out / "report.md").write_text(text, encoding="utf-8"); print(text)
    if os.environ.get("GITHUB_STEP_SUMMARY"): open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8").write(text)
    return 1 if bad else 0

if __name__ == "__main__": sys.exit(print(__doc__) if {"-h", "--help"} & set(sys.argv[1:]) else main(sys.argv[1:]))
