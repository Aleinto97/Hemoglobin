# Which fonts macOS brings along, what they are called, and which tables they have. Goes away again.
import glob, os, struct, sys

def fonts(d):
    if d[:4] == b"ttcf":
        n = struct.unpack(">I", d[8:12])[0]
        return struct.unpack(">%dI" % n, d[12:12 + 4 * n])
    return [0]

def tables(d, at):
    n = struct.unpack(">H", d[at + 4:at + 6])[0]
    out = {}
    for i in range(n):
        tag, _, off, size = struct.unpack(">4sIII", d[at + 12 + 16 * i:at + 28 + 16 * i])
        out[tag.decode("latin1")] = (off, size)
    return out

def names(d, off):
    _, n, start = struct.unpack(">HHH", d[off:off + 6])
    best = {}
    for i in range(n):
        p, e, l, k, size, at = struct.unpack(">6H", d[off + 6 + 12 * i:off + 18 + 12 * i])
        raw = d[off + start + at:off + start + at + size]
        if p == 3 and l == 0x409: best[k] = raw.decode("utf-16-be", "replace")
        elif p == 1 and l == 0 and k not in best: best[k] = raw.decode("mac-roman", "replace")
        elif p == 0 and k not in best: best[k] = raw.decode("utf-16-be", "replace")
    return best

for folder in ["/System/Library/Fonts", "/Library/Fonts", os.path.expanduser("~/Library/Fonts"), "/System/Library/AssetsV2", "/System/Library/PrivateFrameworks/FontServices.framework"]:
    files = [os.path.join(r, f) for r, _, fs in os.walk(folder) for f in fs]
    print("==", folder, len(files), "files")
    for path in sorted(files):
        if path.rsplit(".", 1)[-1].lower() not in ("ttf", "otf", "ttc", "otc", "dfont"): continue
        d = open(path, "rb").read()
        print("%s  %.1f MB" % (path[len(folder) + 1:], len(d) / 1e6))
        if path.endswith(".dfont"): continue
        for at in fonts(d):
            try:
                t = tables(d, at)
                n = names(d, t["name"][0]) if "name" in t else {}
                w = struct.unpack(">H", d[t["OS/2"][0] + 4:t["OS/2"][0] + 6])[0] if "OS/2" in t else 0
                print("   ", n.get(1), "|", n.get(16), "|", n.get(17, n.get(2)), "|", n.get(6), "| w", w, "|", " ".join(sorted(t)))
            except Exception as e:
                print("    ?", e)
