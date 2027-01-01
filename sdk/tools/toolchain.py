"""Find the LLVM tools (clang, ld.lld, llvm-objcopy, llvm-nm) on any OS.

Order: the LLVM_BIN environment variable, Homebrew's llvm and lld on macOS,
versioned packages in /usr/lib/llvm-* on Debian and Ubuntu, then whatever is
on PATH. Apple's own clang is not enough: it ships without
ld.lld and llvm-objcopy.
"""
import glob, os, re, shutil, subprocess, sys

# Older clang makes code a few bytes too big for the patched stock routines:
# 18 to 21 all fail to link. 22.1.8 and 23.1.7 build and pass every check.
MIN_LLVM = 22

_BREW = ["/opt/homebrew/opt/llvm/bin", "/opt/homebrew/opt/lld/bin", "/usr/local/opt/llvm/bin", "/usr/local/opt/lld/bin"]
HELP = """
  macOS:    brew install llvm lld
  Linux:    LLVM %d or newer; see docs/install.md, step 1
  Windows:  winget install LLVM.LLVM               (then open a new terminal)
Or set LLVM_BIN to the folder that contains clang, ld.lld, llvm-objcopy and llvm-nm.""" % MIN_LLVM


def _debian():
    """/usr/lib/llvm-N/bin folders that are new enough, newest first."""
    found = [(int(m.group(1)), d) for d in glob.glob("/usr/lib/llvm-*/bin")
             for m in [re.search(r"llvm-(\d+)/bin$", d)] if m]
    return [d for n, d in sorted(found, reverse=True) if n >= MIN_LLVM]


def zig():
    """The same LLVM from Python: pip install ziglang. Enough for game carts, on any OS; the firmware needs the real one."""
    try:
        import ziglang
    except ImportError:
        return None
    return os.path.dirname(ziglang.__file__)


def command(name):
    """clang or ld.lld as the start of a command: LLVM if there is a new enough one, or else zig's."""
    path = None if os.environ.get("AP30_ZIG") else tool(name, missing=True)
    if path:
        out = subprocess.run([path, "--version"], capture_output=True, text=True).stdout
        m = re.search(r"(?:version|LLD) (\d+)", out)
        if m and int(m.group(1)) >= MIN_LLVM:
            return [path]
    z = zig()
    if z:
        exe = os.path.join(z, "zig.exe" if os.name == "nt" else "zig")
        return [exe, name] + (["-isystem", os.path.join(z, "lib", "include")] if name == "clang" else [])
    sys.exit("No LLVM %d or newer here. The easiest way to get one: pip install ziglang%s" % (MIN_LLVM, HELP))


def tool(name, missing=False):
    exe = name + (".exe" if os.name == "nt" else "")
    dirs = ([os.environ["LLVM_BIN"]] if os.environ.get("LLVM_BIN") else []) + _BREW + _debian()
    if os.name == "nt":
        dirs.append(os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "LLVM", "bin"))
    for d in dirs:
        p = os.path.join(d, exe)
        if os.path.isfile(p):
            return p
    if name == "ld.lld" and os.environ.get("LLD"):
        return os.environ["LLD"]
    p = shutil.which(name)
    if p or missing:
        return p
    sys.exit("cannot find %s.%s" % (name, HELP))


def check():
    """Returns a list of (tool, path); exits with instructions if one is missing or too old."""
    tools = [(n, tool(n)) for n in ("clang", "ld.lld", "llvm-objcopy", "llvm-nm")]
    for name, path in tools[:2]:
        out = subprocess.run([path, "--version"], capture_output=True, text=True).stdout
        m = re.search(r"(?:version|LLD) (\d+)", out)
        if not m or int(m.group(1)) < MIN_LLVM:
            sys.exit("%s is %s, but this needs LLVM %d or newer: older versions make code too big to fit.%s"
                     % (path, "version " + m.group(1) if m else "an unknown version", MIN_LLVM, HELP))
    return tools
