"""Builds a cart with the toolkit: kit.py build carts/NAME [--out DIR]. AP30_SDK: the firmware project, built.

Besides what the firmware's tools/cart.py knows, cart.json may hold
    "assets": {"TREES": "trees.bin", ...}    files from the cart's folder, or
    "assets_tool": "art.py"                  a script there with assets() -> {name: bytes}
They go into the cart's file, and assets.h names them A_TREES and so on."""
import argparse, importlib.util, json, os, pathlib, shutil, sys
root = pathlib.Path(__file__).resolve().parent.parent
sdk = pathlib.Path(os.environ.get("AP30_SDK", pathlib.Path.home() / "ap30-saves"))
if not (sdk / "tools/cart.py").exists(): sdk = root / "sdk"                # everything needed is there, except the letters' widths

def kit_sum(data):
    s = len(data)
    for b in data: s = (s * 31 + b + 1) & 0xffffffff
    return s

def widths(suite=None):
    """Of the letters from space to ~, small and large, as the player has them."""
    suite = pathlib.Path(suite or sdk / "build/suite_orange"); out = []
    for large, stride, high in ((0, 32, 12), (1, 33, 16)):
        font = (suite / f"work/font{large}.bin").read_bytes()
        out.append([font[c * stride + 2 * high] & 127 for c in range(32, 127)])
    return out

def pack(assets):
    blob, rows, names = b"", [], []
    for name, data in assets.items():
        assert name.isidentifier() and name.isupper() and data, name
        blob += bytes(-len(blob) % 4)
        names.append("A_" + name); rows.append(f"{{{len(blob)}, {len(data)}, {kit_sum(data)}u}}"); blob += data
    head = "#ifndef KIT_ASSETS_H\n#define KIT_ASSETS_H\n#include <stdint.h>\n"
    return blob, head + "enum { " + ", ".join(names + ["KIT_ASSETS"]) + " };\nstatic const struct { uint32_t at, bytes, sum; } kit_assets[] = {\n" + ",\n".join(rows) + "\n};\n#endif\n"

def build(folder, out=None, name=None, defines=(), measure=False):
    sys.path.insert(0, str(sdk / "tools"))
    import cart
    folder = pathlib.Path(folder).resolve(); about = json.loads((folder / "cart.json").read_text())
    measure = measure or not (sdk / "build/suite_orange/work/font1.bin").exists()
    name = name or folder.name; work = root / "build/src" / name
    assets = {k: (folder / v).read_bytes() for k, v in about.pop("assets", {}).items()}
    if "assets_tool" in about:
        spec = importlib.util.spec_from_file_location("assets_tool", folder / about.pop("assets_tool")); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
        assets.update(m.assets())
    shutil.rmtree(work, ignore_errors=True); shutil.copytree(folder, work)           # build/ is ours
    for h in (root / "kit").glob("*.h"): shutil.copy(h, work)
    if measure: (work / "kit_widths.h").write_text("#define KIT_MEASURE 1\n")
    else:
      for w, kind in zip(widths(), ("small", "large")):
        with open(work / "kit_widths.h", "a") as f: f.write(f"static const uint8_t kit_wide_{kind}[95] = {{{','.join(map(str, w))}}};\n")
    if assets:
        blob, head = pack(assets); (work / "assets.bin").write_bytes(blob); (work / "assets.h").write_text(head); about["extra"] = "assets.bin"
    about["defines"] = about.get("defines", []) + list(defines)
    (work / "cart.json").write_text(json.dumps(about))
    return pathlib.Path(cart.build(str(work), str(out or root / "build"), str(root / "build/obj" / name)))

if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("what", choices=["build"]); a.add_argument("folder", nargs="+"); a.add_argument("--out")
    a = a.parse_args()
    for f in a.folder: build(f, a.out)
