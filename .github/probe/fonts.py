# What fonts of Windows say of themselves. Goes away again.
import glob, os, struct

def starts(d):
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
        if p == 3 and l == 0x409: best[k] = d[off + start + at:off + start + at + size].decode("utf-16-be", "replace")
    return best

def cmaps(d, off):
    n = struct.unpack(">H", d[off + 2:off + 4])[0]
    out = []
    for i in range(n):
        p, e, at = struct.unpack(">HHI", d[off + 4 + 8 * i:off + 12 + 8 * i])
        f = struct.unpack(">H", d[off + at:off + at + 2])[0]
        out.append((p, e, f, off + at))
    return out

def has(d, at, f, c):
    if f == 4:
        n = struct.unpack(">H", d[at + 6:at + 8])[0] // 2
        for i in range(n):
            e = struct.unpack(">H", d[at + 14 + 2 * i:at + 16 + 2 * i])[0]
            s = struct.unpack(">H", d[at + 16 + 2 * n + 2 * i:at + 18 + 2 * n + 2 * i])[0]
            if s <= c <= e: return True
    if f == 12:
        n = struct.unpack(">I", d[at + 12:at + 16])[0]
        for i in range(n):
            s, e, g = struct.unpack(">III", d[at + 16 + 12 * i:at + 28 + 12 * i])
            if s <= c <= e: return True
    return False

for path in sorted(glob.glob(r"C:\Windows\Fonts\*.tt?")):
    d = open(path, "rb").read()
    for at in starts(d):
        t = tables(d, at)
        n = names(d, t["name"][0])
        o = t["OS/2"][0]
        cs = cmaps(d, t["cmap"][0])
        if not any(has(d, a, f, 0x65E5) for p, e, f, a in cs) and "Emoji" not in n.get(1, ""): continue
        print("%-34s w %d fixed %d panose %s avg %d hhea %s os2 %s win %s | %s" % (n.get(1), struct.unpack(">H", d[o + 4:o + 6])[0], struct.unpack(">I", d[t["post"][0] + 12:t["post"][0] + 16])[0], list(d[o + 32:o + 42]), struct.unpack(">h", d[o + 2:o + 4])[0], struct.unpack(">hhh", d[t["hhea"][0] + 4:t["hhea"][0] + 10]), struct.unpack(">hhh", d[o + 68:o + 74]), struct.unpack(">HH", d[o + 74:o + 78]), [(p, e, f, has(d, a, f, 0x65E5)) for p, e, f, a in cs]))
