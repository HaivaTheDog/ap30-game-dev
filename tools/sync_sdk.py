"""sdk/ is a copy of what building a cart needs from the firmware project, in the same places.
Change it there, never here:  sync_sdk.py [--check]   (AP30_FIRMWARE: where that project is)"""
import os, pathlib, sys
root = pathlib.Path(__file__).resolve().parent.parent
src = pathlib.Path(os.environ.get("AP30_FIRMWARE", pathlib.Path.home() / "ap30-saves"))
FILES = """LICENSE carts/cart.h carts/cart.ld carts/mem.c carts/cart_save.h carts/player/core/player.c carts/player/core/thumb.c carts/player/core/thumb.h
common/mem.h common/menu_style.h common/libc/stdlib.h common/libc/string.h common/libc/time.h dolphin/dolphin_core.h dolphin/shared.h tools/cart.py tools/toolchain.py""".split()
old = [f for f in FILES if not (root / "sdk" / f).exists() or (root / "sdk" / f).read_bytes() != (src / f).read_bytes()]
if "--check" in sys.argv: sys.exit("sdk/ differs: " + ", ".join(old) if old else 0)
for f in old: (root / "sdk" / f).parent.mkdir(parents=True, exist_ok=True); (root / "sdk" / f).write_bytes((src / f).read_bytes()); print("copied", f)
