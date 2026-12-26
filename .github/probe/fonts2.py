# How large the pictures in Apple's emoji font are, and what its own shaping tables and those of other fonts are made of.
import struct, zlib, collections
u16 = lambda d, a: struct.unpack(">H", d[a:a + 2])[0]
u32 = lambda d, a: struct.unpack(">I", d[a:a + 4])[0]

def faces(d): return [u32(d, 12 + 4 * i) for i in range(u32(d, 8))] if d[:4] == b"ttcf" else [0]
def tables(d, at): return {d[at + 12 + 16 * i:at + 16 + 16 * i].decode("latin1"): (u32(d, at + 20 + 16 * i), u32(d, at + 24 + 16 * i)) for i in range(u16(d, at + 4))}

d = open("/System/Library/Fonts/Apple Color Emoji.ttc", "rb").read()
for at in faces(d):
    t = tables(d, at)
    print("face at", at, {k: v for k, v in t.items()})
t = tables(d, faces(d)[0]); s, size = t["sbix"]; n = u16(d, t["maxp"][0] + 4)
print("sbix version", u16(d, s), "flags", u16(d, s + 2), "strikes", u32(d, s + 4), "glyphs", n)
for i in range(u32(d, s + 4)):
    k = s + u32(d, s + 8 + 4 * i); total = 0; kinds = collections.Counter(); png = collections.Counter()
    for g in range(n):
        a, b = u32(d, k + 4 + 4 * g), u32(d, k + 8 + 4 * g)
        if b > a:
            total += b - a; kinds[d[k + a + 4:k + a + 8]] += 1
            if d[k + a + 4:k + a + 8] == b"png ": png[(u32(d, k + a + 24), u32(d, k + a + 28), d[k + a + 32], d[k + a + 33], d[k + a + 36], d[k + a + 20 + 0:k + a + 24])] += 1
    print("  ppem", u16(d, k), "ppi", u16(d, k + 2), "%.1f MB" % (total / 1e6), dict(kinds), png.most_common(3))

def lookup(d, a):
    f = u16(d, a)
    return f
def morx(path, face=0):
    d = open(path, "rb").read(); t = tables(d, faces(d)[face])
    if "morx" not in t: return print(path, "has none")
    m = t["morx"][0]; at = m + 8
    print(path.split("/")[-1], "morx version", u16(d, m), "chains", u32(d, m + 4), "gdef" , "GDEF" in t)
    for c in range(u32(d, m + 4)):
        flags, length, nf, ns = u32(d, at), u32(d, at + 4), u32(d, at + 8), u32(d, at + 12)
        print("  chain", c, "default %08x" % flags, "features", [(u16(d, at + 16 + 12 * i), u16(d, at + 18 + 12 * i), "%x" % u32(d, at + 20 + 12 * i), "%x" % u32(d, at + 24 + 12 * i)) for i in range(nf)][:14])
        s = at + 16 + 12 * nf
        for i in range(ns):
            ln, cov, sub = u32(d, s), u32(d, s + 4), u32(d, s + 8); kind = cov & 0xFF
            more = ""
            if kind in (0, 1, 2, 5): more = "classes %d, class table format %d" % (u32(d, s + 12), u16(d, s + 12 + u32(d, s + 16)))
            elif kind == 4: more = "lookup format %d" % u16(d, s + 12)
            print("    subtable kind", kind, "coverage %02x" % (cov >> 24), "flags %x" % sub, ln, "bytes", more, "" if flags & sub else "(off)")
            s += ln
        at += length
for p in ["Apple Color Emoji.ttc", "Helvetica.ttc", "Times.ttc", "Menlo.ttc", "GeezaPro.ttc", "Supplemental/Thonburi.ttc", "Supplemental/DevanagariMT.ttc", "HelveticaNeue.ttc"]:
    try: morx("/System/Library/Fonts/" + p)
    except Exception as e: print(p, "?", repr(e))
