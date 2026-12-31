sudo apt-get install -y clang-20 lld-20 llvm-20 libclang-rt-20-dev libgcc-14-dev > /dev/null 2>&1; export PATH=/usr/lib/llvm-20/bin:$PATH
sudo fallocate -l 16G /mnt/room2 && sudo chmod 600 /mnt/room2 && sudo mkswap -q /mnt/room2 && sudo swapon /mnt/room2
cat > /tmp/part.py <<'P'
import sys, pathlib, subprocess
sys.path.insert(0, 'tools')
sys.argv = ['train.py', '--help']
text = pathlib.Path('tools/train.py').read_text()
ns = {'__name__': 'x', '__file__': str(pathlib.Path('tools/train.py').resolve())}
exec(compile(text.rsplit('\nmain()', 1)[0], 'tools/train.py', 'exec'), ns)
for name, old, new in ns['CHANGES']:
    p = pathlib.Path(name); t = p.read_text(); assert t.count(old) == 1, name; p.write_text(t.replace(old, new))
P
python3 /tmp/part.py && git diff --stat | tail -5
time blood build hemo.main --lto thin --pgo generate=/tmp/counts -o /tmp/hemo 2>&1 | grep -v "ld.lld: warning" | tail -5
S="(() => { const f = n => { let s = 0; for (let i = 0; i < n; i++) s += i & 7; return s }; const t = performance.now(); f(2e7); return (performance.now() - t).toFixed(0) + ' ms' })()"
HEMO_CODE=1 /tmp/hemo --session t --once open about:blank then eval "$S" 2>&1 | tail -6
ls -la /tmp/counts | head; for f in /tmp/counts/*.profraw; do llvm-profdata merge -o /tmp/one $f; llvm-profdata show --all-functions /tmp/one | grep -c "engine_jit"; done
HEMO_CODE=1 strace -f -e trace=memfd_create,mprotect,ftruncate,write /tmp/hemo --once open about:blank then eval 1 2>&1 | grep -i "memfd\|PROT_EXEC\|machine code" | tail -20
