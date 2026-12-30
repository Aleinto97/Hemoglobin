export BLOOD_TEST_TIMEOUT_MS=300000
sed -i 's/^priv fn wrong(what: str, n: u64) { /priv fn wrong(what: str, n: u64) { let _ = dbg("$what ${std.text.fmt_hex_u64(n, 1)}"); /' engine/jit/mimic.blood
sed -i 's/^const ALL_MIMIC: bool = false/const ALL_MIMIC: bool = true/' engine/page/page.blood
sed -i 's/pub hot: u16 = 30/pub hot: u16 = 1/; s/pub hot_loop: u64 = 1000/pub hot_loop: u64 = 3/' engine/jit/room.blood
sed -i 's/pub warm: u16 = 300/pub warm: u16 = 2/; s/pub leaves: u32 = 60/pub leaves: u32 = 3/' engine/jit/room.blood; sed -i 's/^    a.cmp32_n(11, lay.each)$/    a.cmp32_n(11, 99)/' engine/jit/stubs.blood
for t in 'web.lines have a length, and points on them' 'web.the parts of a drawing have a size and a place' 'js.arrays with much room take little memory, and become ordinary when they fill up' 'js.objects that are made alike share a shape, however many kinds a page has' 'web.what nobody can reach of WebAssembly goes, and all else stays' 'js.a program does the same whether its arrays come apart or not'; do echo "=== $t"; ( time timeout 1000 blood test "$t" ) 2>&1 | grep -v "^query\|^user\|^sys\|^$" | cut -c1-600 | tee -a lab-out/six.txt; done
