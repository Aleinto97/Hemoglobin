# Which certificate of a chain has Windows fetch a root that it doesn't have yet. Goes away again.
import ctypes, socket, ssl, subprocess, time
from ctypes import wintypes as w
crypt = ctypes.WinDLL('crypt32', use_last_error=True)
crypt.CertCreateCertificateContext.restype = ctypes.c_void_p
crypt.CertCreateCertificateContext.argtypes = [w.DWORD, ctypes.c_char_p, w.DWORD]
crypt.CertGetCertificateChain.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
crypt.CertFreeCertificateChain.argtypes = [ctypes.c_void_p]

def ask(der, flags):
    c = crypt.CertCreateCertificateContext(1, der, len(der))
    para = (ctypes.c_uint64 * 4)(32, 0, 0, 0)
    chain = ctypes.c_void_p()
    t = time.time()
    ok = crypt.CertGetCertificateChain(None, c, None, None, para, flags, None, ctypes.byref(chain))
    if not ok: return 'failed %d' % ctypes.get_last_error()
    err, info = (ctypes.c_uint32 * 3).from_address(chain.value)[1:3]
    crypt.CertFreeCertificateChain(chain)
    return 'status %08x info %08x in %.2f s' % (err, info, time.time() - t)

def ps(s): return subprocess.run(['powershell', '-NoProfile', '-Command', s], capture_output=True, text=True).stdout.strip()
def remove(what): return ps("Get-ChildItem Cert:\\LocalMachine\\Root, Cert:\\LocalMachine\\AuthRoot | Where-Object Subject -match '%s' | ForEach-Object { Remove-Item $_.PSPath; 1 } | Measure-Object | ForEach-Object Count" % what)
def there(what): return ps("(Get-ChildItem Cert:\\LocalMachine\\Root, Cert:\\LocalMachine\\AuthRoot, Cert:\\CurrentUser\\Root | Where-Object Subject -match '%s' | ForEach-Object { $_.PSParentPath.Split('\\\\')[-1] + ' ' + $_.Subject.Substring(0, 40) }) -join '; '" % what)

print(subprocess.run('reg query HKLM\\SOFTWARE\\Policies\\Microsoft\\SystemCertificates /s & reg query HKLM\\SOFTWARE\\Microsoft\\SystemCertificates\\AuthRoot\\AutoUpdate', shell=True, capture_output=True, text=True).stdout[:1500])
ctx = ssl.create_default_context(); ctx.check_hostname = False; ctx.verify_mode = ssl.CERT_NONE
s = ctx.wrap_socket(socket.create_connection(('www.ssl.com', 443)), server_hostname='www.ssl.com')
chain = [c.public_bytes(1) if hasattr(c, 'public_bytes') else c for c in (s.get_unverified_chain() if hasattr(s, 'get_unverified_chain') else s._sslobj.get_unverified_chain())]
import _ssl
chain = [c if isinstance(c, bytes) else c.public_bytes(_ssl.ENCODING_DER) for c in (s.get_unverified_chain() if hasattr(s, 'get_unverified_chain') else s._sslobj.get_unverified_chain())]
print(len(chain), 'certificates', [len(c) for c in chain])
for flags in (0x2000, 0):
    for i in reversed(range(len(chain))):
        print('removed', remove('SSL Corp'), '| before:', there('SSL Corp'))
        print('  certificate', i, 'flags %x' % flags, ask(chain[i], flags)); time.sleep(1)
        print('  again', ask(chain[i], flags), '| after:', there('SSL Corp'))
print('removed', remove('SSL Corp'))
print('curl:', subprocess.run(['C:\\Windows\\System32\\curl.exe', '-sS', '-o', 'NUL', '-w', '%{http_code}', 'https://www.ssl.com/'], capture_output=True, text=True))
print('after:', there('SSL Corp'))
