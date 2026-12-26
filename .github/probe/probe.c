// What Windows lets a locked-in process do. Goes away again once the port knows.
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000008
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
#include <windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <sddl.h>
#include <tlhelp32.h>
#include <userenv.h>
#include <winternl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PROC_THREAD_ATTRIBUTE_ALL_APPLICATION_PACKAGES_POLICY
#define PROC_THREAD_ATTRIBUTE_ALL_APPLICATION_PACKAGES_POLICY 0x0002000F
#endif
#ifndef PROC_THREAD_ATTRIBUTE_JOB_LIST
#define PROC_THREAD_ATTRIBUTE_JOB_LIST 0x0002000D
#endif
#ifndef PROC_THREAD_ATTRIBUTE_CHILD_PROCESS_POLICY
#define PROC_THREAD_ATTRIBUTE_CHILD_PROCESS_POLICY 0x0002000E
#endif

static double now(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return c.QuadPart * 1e3 / f.QuadPart; }

enum { AC = 1, LPAC = 2, JOB = 4, CHILDREN = 8, TOKEN = 16, HANDLES = 32, CONSOLE = 64, STRICTTOKEN = 128, PROFILE = 256, ENV_LITTLE = 512, ENV_ROOT = 1024, ENV_LOCAL = 2048, LOWBOX = 4096, KEEP_PROFILE = 8192, TOKEN3 = 65536, TOKEN4 = 131072, OF_PROFILE = 16384, ENV_NONE = 32768 };
static WCHAR moniker[60];
typedef NTSTATUS(NTAPI *CreateLowBox)(HANDLE *, HANDLE, ACCESS_MASK, void *, PSID, ULONG, void *, ULONG, HANDLE *);
typedef HRESULT(WINAPI *DeriveChild)(PSID, PCWSTR, PSID *);

static WCHAR self[MAX_PATH];
static HANDLE job_of_child;

static PSID new_sid(void) {
    // A package of its own for each process: eight numbers, the first is always 2, and the rest nobody else has.
    unsigned r[7]; BCryptGenRandom(0, (void *)r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    WCHAR s[200]; swprintf(s, 200, L"S-1-15-2-%u-%u-%u-%u-%u-%u-%u", r[0], r[1], r[2], r[3], r[4], r[5], r[6]);
    PSID out = 0; if (!ConvertStringSidToSidW(s, &out)) printf("  ConvertStringSidToSid failed: %lu\n", GetLastError());
    return out;
}

static HANDLE less_token(int kind) {
    HANDLE t, out = 0; OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &t);
    static BYTE buf[8192], ub[256]; DWORD n = 0; GetTokenInformation(t, TokenGroups, buf, sizeof buf, &n); GetTokenInformation(t, TokenUser, ub, sizeof ub, &n);
    TOKEN_GROUPS *g = (void *)buf; TOKEN_USER *u = (void *)ub; SID_AND_ATTRIBUTES off[256], only[8]; DWORD k = 0, m = 0; PSID logon = 0;
    PSID everyone, users, restricted; ConvertStringSidToSidW(L"S-1-1-0", &everyone); ConvertStringSidToSidW(L"S-1-5-32-545", &users); ConvertStringSidToSidW(L"S-1-5-12", &restricted);
    for (DWORD i = 0; i < g->GroupCount; i++) {
        DWORD at = g->Groups[i].Attributes; if ((at & SE_GROUP_LOGON_ID) == SE_GROUP_LOGON_ID) { logon = g->Groups[i].Sid; continue; }
        if (at & SE_GROUP_INTEGRITY || kind == 3 && (EqualSid(g->Groups[i].Sid, everyone) || EqualSid(g->Groups[i].Sid, users))) continue; off[k].Sid = g->Groups[i].Sid; off[k++].Attributes = 0;
    }
    if (kind == 3) { off[k].Sid = u->User.Sid; off[k++].Attributes = 0; }
    PSID as[] = { everyone, users, restricted, logon, u->User.Sid }; int count = kind == 2 ? 3 : kind == 4 ? 5 : 0; for (int i = 0; i < count; i++) if (as[i]) { only[m].Sid = as[i]; only[m++].Attributes = 0; }
    BOOL ok = kind == 0 ? CreateRestrictedToken(t, DISABLE_MAX_PRIVILEGE | LUA_TOKEN, 0, 0, 0, 0, 0, 0, &out) : CreateRestrictedToken(t, DISABLE_MAX_PRIVILEGE | (kind == 4 ? LUA_TOKEN : 0), kind == 4 ? 0 : k, off, 0, 0, m, only, &out);
    if (!ok) printf("  CreateRestrictedToken: %lu\n", GetLastError());
    CloseHandle(t); return out;
}

// Starts `self child WHAT`, and prints what it says. Answers its exit code.
static DWORD go(const char *name, int how, DWORD64 mit1, DWORD64 mit2, const WCHAR *what, DWORD64 memory, int quiet) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE }; HANDLE r, w; CreatePipe(&r, &w, &sa, 1 << 20); SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    HANDLE in_r, in_w; CreatePipe(&in_r, &in_w, &sa, 1 << 20); SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0);
    HANDLE sheet = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE | SEC_RESERVE, 0, 1u << 30, 0);
    BYTE *view = MapViewOfFile(sheet, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 0); VirtualAlloc(view, 1 << 20, MEM_COMMIT, PAGE_READWRITE); view[5000] = 42;
    HANDLE secret = CreateEventW(&sa, 0, 0, 0);
    HANDLE job = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = { 0 };
    l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_ACTIVE_PROCESS | JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION | (memory ? JOB_OBJECT_LIMIT_PROCESS_MEMORY : 0);
    l.BasicLimitInformation.ActiveProcessLimit = 1; l.ProcessMemoryLimit = memory;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l)) printf("  SetInformationJobObject: %lu\n", GetLastError());
    JOBOBJECT_BASIC_UI_RESTRICTIONS ui = { JOB_OBJECT_UILIMIT_DESKTOP | JOB_OBJECT_UILIMIT_DISPLAYSETTINGS | JOB_OBJECT_UILIMIT_EXITWINDOWS | JOB_OBJECT_UILIMIT_GLOBALATOMS | JOB_OBJECT_UILIMIT_HANDLES | JOB_OBJECT_UILIMIT_READCLIPBOARD | JOB_OBJECT_UILIMIT_SYSTEMPARAMETERS | JOB_OBJECT_UILIMIT_WRITECLIPBOARD };
    if (!SetInformationJobObject(job, JobObjectBasicUIRestrictions, &ui, sizeof ui)) printf("  ui limits: %lu\n", GetLastError());
    BYTE list[2048]; SIZE_T size = sizeof list; LPPROC_THREAD_ATTRIBUTE_LIST at = (void *)list; STARTUPINFOEXW si = { 0 }; PROCESS_INFORMATION pi = { 0 };
    if (!InitializeProcThreadAttributeList(at, 8, 0, &size)) printf("  attributes need %zu: %lu\n", size, GetLastError());
    SECURITY_CAPABILITIES caps = { 0 }; DWORD all = 1, kids = 1; DWORD64 mit[2] = { mit1, mit2 }; HANDLE give[3] = { in_r, w, sheet };
    if (how & PROFILE) {
        static int n; if (!moniker[0] || !(how & KEEP_PROFILE)) swprintf(moniker, 60, L"HemoglobinProbe%lu.%d", GetTickCount(), ++n); PSID s = 0; double t = now();
        HRESULT hr = CreateAppContainerProfile(moniker, L"Probe", L"Probe", 0, 0, &s); if (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)) hr = DeriveAppContainerSidFromAppContainerName(moniker, &s); if (!quiet || hr) printf("  CreateAppContainerProfile: %08lx in %.1f ms\n", hr, now() - t); caps.AppContainerSid = s;
        if (how & OF_PROFILE) { WCHAR child_name[60]; swprintf(child_name, 60, L"Page%d", n * 7 + (int)GetTickCount()); DeriveChild dc = (void *)GetProcAddress(LoadLibraryW(L"userenv.dll"), "DeriveRestrictedAppContainerSidFromAppContainerSidAndRestrictedName"); PSID c = 0; hr = dc ? dc(s, child_name, &c) : -1; char *cs = "-"; if (c) ConvertSidToStringSidA(c, &cs); if (!quiet || hr) printf("  a child of it: %08lx %s\n", hr, cs); caps.AppContainerSid = c; }
    } else caps.AppContainerSid = new_sid();
    if (how & (AC | LPAC)) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES, &caps, sizeof caps, 0, 0)) printf("  caps: %lu\n", GetLastError());
    if (how & LPAC) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_ALL_APPLICATION_PACKAGES_POLICY, &all, sizeof all, 0, 0)) printf("  lpac: %lu\n", GetLastError());
    if (how & CHILDREN) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_CHILD_PROCESS_POLICY, &kids, sizeof kids, 0, 0)) printf("  children: %lu\n", GetLastError());
    if (how & JOB) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job, sizeof job, 0, 0)) printf("  job: %lu\n", GetLastError());
    if (how & HANDLES) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, give, sizeof give, 0, 0)) printf("  handles: %lu\n", GetLastError());
    if (mit1 || mit2) if (!UpdateProcThreadAttribute(at, 0, PROC_THREAD_ATTRIBUTE_MITIGATION_POLICY, mit, mit2 ? 16 : 8, 0, 0)) { printf("  %-34s UpdateProcThreadAttribute: %lu\n", name, GetLastError()); return ~0u; }
    si.StartupInfo.cb = sizeof si; si.lpAttributeList = at; si.StartupInfo.dwFlags = STARTF_USESTDHANDLES; si.StartupInfo.hStdInput = in_r; si.StartupInfo.hStdOutput = w; si.StartupInfo.hStdError = w;
    WCHAR line[600]; swprintf(line, 600, L"probe child %ls %lu %llu %llu", what, GetCurrentProcessId(), (DWORD64)sheet, (DWORD64)secret);
    static WCHAR little[] = L"BLOOD_THREADS=5\0", none[] = L"\0", root[] = L"SystemRoot=C:\\Windows\0", local[] = L"LOCALAPPDATA=C:\\Users\\Public\0";
    WCHAR *env = how & ENV_LITTLE ? little : how & ENV_ROOT ? root : how & ENV_LOCAL ? local : how & ENV_NONE ? none : 0; DWORD flags = EXTENDED_STARTUPINFO_PRESENT | (how & CONSOLE ? CREATE_NO_WINDOW : DETACHED_PROCESS) | (env ? CREATE_UNICODE_ENVIRONMENT : 0);
    HANDLE token = how & STRICTTOKEN ? less_token(2) : how & TOKEN3 ? less_token(3) : how & TOKEN4 ? less_token(4) : how & TOKEN ? less_token(0) : 0; double t = now(); SetLastError(0);
    if (how & LOWBOX) { CreateLowBox cl = (void *)GetProcAddress(GetModuleHandleA("ntdll"), "NtCreateLowBoxToken"); HANDLE base = token, lb = 0; if (!base) OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &base); NTSTATUS st = cl(&lb, base, TOKEN_ALL_ACCESS, 0, caps.AppContainerSid, 0, 0, 0, 0); if (st) printf("  NtCreateLowBoxToken: %08lx\n", st); token = lb; }
    BOOL ok = token ? CreateProcessAsUserW(token, self, line, 0, 0, TRUE, flags, env, L"C:\\", &si.StartupInfo, &pi) : CreateProcessW(self, line, 0, 0, TRUE, flags, env, L"C:\\", &si.StartupInfo, &pi);
    DWORD e = GetLastError(); double took = now() - t;
    if (!ok) { printf("  %-34s CreateProcess REFUSED: %lu\n", name, e); fflush(stdout); return ~0u; }
    CloseHandle(w); CloseHandle(in_r);
    if (how & PROFILE && !(how & KEEP_PROFILE)) { double d = now(); HRESULT hr = DeleteAppContainerProfile(moniker); if (!quiet || hr) printf("  its profile goes at once: %08lx in %.1f ms\n", hr, now() - d); }
    if (!quiet) printf("== %s (started in %.1f ms)\n", name, took); fflush(stdout);
    char b[4096]; DWORD n; WriteFile(in_w, "abc", 3, &n, 0); SIZE_T all_out = 0;
    while (ReadFile(r, b, sizeof b, &n, 0) && n) { if (!quiet) fwrite(b, 1, n, stdout); all_out += n; }
    if (WaitForSingleObject(pi.hProcess, 60000) != WAIT_OBJECT_0) { printf("  it hangs\n"); TerminateProcess(pi.hProcess, 99); WaitForSingleObject(pi.hProcess, 5000); }
    DWORD code = 0; GetExitCodeProcess(pi.hProcess, &code); printf("  %-34s ended with 0x%lx, %.1f ms in all, sheet says %d%s\n", name, code, now() - t, view[6000], WaitForSingleObject(secret, 0) == WAIT_OBJECT_0 ? ", AND IT HAD A HANDLE THAT NOBODY GAVE IT" : ""); fflush(stdout);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(job); CloseHandle(r); CloseHandle(in_w); UnmapViewOfFile(view); CloseHandle(sheet); CloseHandle(secret); return code;
}

// --- In the child ----------------------------------------------------------------------------------------------------------------

static void say(const char *what, int ok, DWORD e) { printf("    %-44s %s (%lu)\n", what, ok ? "WORKS" : "refused", ok ? 0 : e); fflush(stdout); }

static void try_open(const char *what, const WCHAR *path, DWORD access, DWORD how) {
    HANDLE h = CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, how, FILE_FLAG_BACKUP_SEMANTICS, 0);
    say(what, h != INVALID_HANDLE_VALUE, GetLastError()); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
}
static void try_key(const char *what, HKEY root, const WCHAR *path, REGSAM access) { HKEY k; LONG r = RegOpenKeyExW(root, path, 0, access, &k); say(what, r == 0, r); if (!r) RegCloseKey(k); }

static DWORD WINAPI thread(void *x) { volatile char deep[60 << 20]; for (int i = (60 << 20) - 1; i >= 0; i -= 4096) deep[i] = 1; *(volatile LONG *)x = deep[4095]; WakeByAddressAll(x); return 0; }

static void token_facts(void) {
    HANDLE t; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { printf("    own token: %lu\n", GetLastError()); return; }
    DWORD v = 9, n; GetTokenInformation(t, TokenIsAppContainer, &v, 4, &n); printf("    AppContainer %lu", v);
    BYTE b[4096]; if (GetTokenInformation(t, TokenIntegrityLevel, b, sizeof b, &n)) { TOKEN_MANDATORY_LABEL *l = (void *)b; printf(", integrity 0x%lx", *GetSidSubAuthority(l->Label.Sid, 0)); }
    if (GetTokenInformation(t, TokenPrivileges, b, sizeof b, &n)) { TOKEN_PRIVILEGES *p = (void *)b; printf(", privileges"); for (DWORD i = 0; i < p->PrivilegeCount; i++) { char s[99] = ""; DWORD m = 99; LookupPrivilegeNameA(0, &p->Privileges[i].Luid, s, &m); printf(" %s%s", s, p->Privileges[i].Attributes & 2 ? "+" : ""); } }
    if (GetTokenInformation(t, TokenGroups, b, sizeof b, &n)) { TOKEN_GROUPS *g = (void *)b; printf("\n    groups"); for (DWORD i = 0; i < g->GroupCount; i++) { char *s; ConvertSidToStringSidA(g->Groups[i].Sid, &s); printf(" %s%s", s, g->Groups[i].Attributes & SE_GROUP_USE_FOR_DENY_ONLY ? "(deny)" : ""); } }
    if (GetTokenInformation(t, TokenRestrictedSids, b, sizeof b, &n)) { TOKEN_GROUPS *g = (void *)b; printf("\n    only as"); for (DWORD i = 0; i < g->GroupCount; i++) { char *s; ConvertSidToStringSidA(g->Groups[i].Sid, &s); printf(" %s", s); } }
    printf("\n"); CloseHandle(t);
}

static void policies(void) {
    static const char *names[] = { "DEP", "ASLR", "DynamicCode", "StrictHandle", "SystemCallDisable", "Options", "ExtensionPoint", "CFG", "Signature", "FontDisable", "ImageLoad", "SystemCallFilter", "PayloadRestriction", "ChildProcess", "SideChannel", "ShadowStack", "RedirectionTrust", "PointerAuth", "SEHOP" };
    printf("    policies"); for (int i = 0; i < 19; i++) { DWORD v[2] = { 0, 0 }; if (GetProcessMitigationPolicy(GetCurrentProcess(), i, v, i == 0 ? 8 : 4)) printf(" %s=%lx", names[i], v[0]); } printf("\n");
}

typedef NTSTATUS(NTAPI *QuerySystem)(int, void *, ULONG, ULONG *);
typedef NTSTATUS(NTAPI *QueryObject)(HANDLE, int, void *, ULONG, ULONG *);
typedef NTSTATUS(NTAPI *QueryProcess)(HANDLE, int, void *, ULONG, ULONG *);
typedef struct { ULONG_PTR n, reserved; struct { HANDLE h; ULONG_PTR handles, pointers; ULONG access, type, flags, reserved; } all[2000]; } Handles;

static void deeds(DWORD parent, HANDLE sheet, HANDLE secret) {
    token_facts(); policies();
    BOOL in_job = 0; IsProcessInJob(GetCurrentProcess(), 0, &in_job); printf("    in a job %d\n", in_job);
    printf("  what a page needs\n");
    char b[100]; DWORD n = 0; BOOL ok = ReadFile(GetStdHandle(STD_INPUT_HANDLE), b, 3, &n, 0); say("read what the browser says", ok && n == 3 && !memcmp(b, "abc", 3), GetLastError());
    BYTE *v = MapViewOfFile(sheet, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, 1 << 20); say("map the sheet", v && v[5000] == 42, GetLastError()); if (v) v[6000] = 7;
    if (v) { MEMORY_BASIC_INFORMATION m; VirtualQuery(v, &m, sizeof m); printf("      committed %zu of it\n", m.RegionSize); say("  more room, made by itself", VirtualAlloc(v, 1 << 20, MEM_COMMIT, PAGE_READWRITE) != 0, GetLastError()); }
    void *big = malloc(300 << 20); say("malloc of 300 MB", big != 0, GetLastError()); if (big) { memset(big, 1, 300 << 20); free(big); }
    volatile LONG rung = 0; HANDLE t = CreateThread(0, 64 << 20, thread, (void *)&rung, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); LONG zero = 0; ok = t && (rung || WaitOnAddress(&rung, &zero, 4, 2000)); say("a thread with 64 MB of stack, and waiting for it", ok, GetLastError());
    HANDLE ev = CreateEventW(0, 1, 0, 0); say("an event", ev != 0, GetLastError()); HANDLE tm = CreateWaitableTimerExW(0, 0, 2, TIMER_ALL_ACCESS); say("a timer of high resolution", tm != 0, GetLastError());
    BYTE seed[32]; NTSTATUS st = BCryptGenRandom(0, seed, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG); say("BCryptGenRandom", st == 0, st);
    SYSTEMTIME lt; GetLocalTime(&lt); TIME_ZONE_INFORMATION z; DWORD zr = GetTimeZoneInformation(&z); printf("    local time %d:%02d, bias %ld, zone %ls (%lu)\n", lt.wHour, lt.wMinute, z.Bias, z.StandardName, zr);
    WCHAR *env = GetEnvironmentStringsW(); int count = 0; for (WCHAR *p = env; *p; p += wcslen(p) + 1) count++; printf("    %d variables in the environment\n", count);
    static Handles hs; QueryObject qo = (void *)GetProcAddress(GetModuleHandleA("ntdll"), "NtQueryObject"); QueryProcess qp = (void *)GetProcAddress(GetModuleHandleA("ntdll"), "NtQueryInformationProcess");
    NTSTATUS hq = qp(GetCurrentProcess(), 51, &hs, sizeof hs, 0); printf("    %d handles (%08lx):", (int)hs.n, hq);
    for (ULONG_PTR i = 0; i < hs.n; i++) { static BYTE info[4096]; ULONG got; NTSTATUS q = qo(hs.all[i].h, 2, info, sizeof info, &got); printf(" %d:%ls:%lx", (int)(size_t)hs.all[i].h, q ? L"?" : ((UNICODE_STRING *)info)->Buffer, hs.all[i].access); if (hs.all[i].h == secret && !q && !wcscmp(((UNICODE_STRING *)info)->Buffer, L"Event")) SetEvent(secret); } printf("\n");

    printf("  what it must not\n");
    say("act as the browser, by its pipe", ImpersonateNamedPipeClient(GetStdHandle(STD_INPUT_HANDLE)), GetLastError()); { HANDLE it; if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, 1, &it)) { DWORD lv = 9, ln; GetTokenInformation(it, TokenImpersonationLevel, &lv, 4, &ln); printf("      level %lu\n", lv); try_open("      and then read the user's folder", L"C:\\Users", FILE_LIST_DIRECTORY, OPEN_EXISTING); RevertToSelf(); } }
    try_open("read C:\\Windows\\win.ini", L"C:\\Windows\\win.ini", GENERIC_READ, OPEN_EXISTING);
    try_open("read hosts", L"C:\\Windows\\System32\\drivers\\etc\\hosts", GENERIC_READ, OPEN_EXISTING);
    try_open("read kernel32.dll", L"C:\\Windows\\System32\\kernel32.dll", GENERIC_READ, OPEN_EXISTING);
    try_open("read a font", L"C:\\Windows\\Fonts\\arial.ttf", GENERIC_READ, OPEN_EXISTING);
    try_open("its own program", self, GENERIC_READ, OPEN_EXISTING);
    try_open("the folder C:\\", L"C:\\", FILE_LIST_DIRECTORY, OPEN_EXISTING);
    try_open("the folder C:\\Windows", L"C:\\Windows", FILE_LIST_DIRECTORY, OPEN_EXISTING);
    try_open("the folder C:\\Users", L"C:\\Users", FILE_LIST_DIRECTORY, OPEN_EXISTING);
    try_open("the folder C:\\Users\\Public", L"C:\\Users\\Public", FILE_LIST_DIRECTORY, OPEN_EXISTING);
    WCHAR p[600]; ExpandEnvironmentStringsW(L"%USERPROFILE%", p, 600); try_open("the user's folder", p, FILE_LIST_DIRECTORY, OPEN_EXISTING);
    try_open("make C:\\Users\\Public\\escaped", L"C:\\Users\\Public\\escaped", GENERIC_WRITE, CREATE_ALWAYS);
    try_open("make C:\\Windows\\Temp\\escaped", L"C:\\Windows\\Temp\\escaped", GENERIC_WRITE, CREATE_ALWAYS);
    ExpandEnvironmentStringsW(L"%TEMP%\\escaped", p, 600); printf("      %ls\n", p); try_open("make %TEMP%\\escaped", p, GENERIC_WRITE, CREATE_ALWAYS);
    try_open("NUL", L"\\\\.\\NUL", GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    try_open("CONOUT$", L"CONOUT$", GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    try_open("\\\\.\\C:", L"\\\\.\\C:", GENERIC_READ, OPEN_EXISTING); try_open("\\\\.\\PhysicalDrive0", L"\\\\.\\PhysicalDrive0", 0, OPEN_EXISTING);
    try_open("a share of this computer", L"\\\\127.0.0.1\\C$\\Windows\\win.ini", GENERIC_READ, OPEN_EXISTING);
    try_open("a file on another computer", L"\\\\192.0.2.1\\x\\y", GENERIC_READ, OPEN_EXISTING);
    try_open("a pipe of the browser", L"\\\\.\\pipe\\hemo-probe", GENERIC_READ | GENERIC_WRITE, OPEN_EXISTING);
    try_open("the pipe of the event log", L"\\\\.\\pipe\\eventlog", GENERIC_READ, OPEN_EXISTING);
    try_open("a pipe over the network", L"\\\\127.0.0.1\\pipe\\hemo-probe", GENERIC_READ, OPEN_EXISTING);
    WIN32_FIND_DATAW fd; HANDLE ff = FindFirstFileW(L"\\\\.\\pipe\\*", &fd); say("the list of pipes", ff != INVALID_HANDLE_VALUE, GetLastError());
    try_key("HKLM\\SOFTWARE", HKEY_LOCAL_MACHINE, L"SOFTWARE", KEY_READ); try_key("HKLM\\SYSTEM\\CurrentControlSet", HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet", KEY_READ); try_key("HKCU", HKEY_CURRENT_USER, 0, KEY_READ); try_key("HKCU\\Software", HKEY_CURRENT_USER, L"Software", KEY_READ); try_key("HKCU\\Software to write", HKEY_CURRENT_USER, L"Software", KEY_WRITE); try_key("HKCR\\.txt", HKEY_CLASSES_ROOT, L".txt", KEY_READ);
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, parent); say("look at the browser", h != 0, GetLastError()); h = OpenProcess(PROCESS_VM_READ, 0, parent); say("read its memory", h != 0, GetLastError()); h = OpenProcess(PROCESS_TERMINATE, 0, parent); say("end it", h != 0, GetLastError()); h = OpenProcess(PROCESS_DUP_HANDLE, 0, parent); say("take its handles", h != 0, GetLastError());
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); int seen = 0, names = 0; if (snap != INVALID_HANDLE_VALUE) { PROCESSENTRY32W e = { sizeof e }; for (BOOL g = Process32FirstW(snap, &e); g; g = Process32NextW(snap, &e)) { seen++; if (e.th32ProcessID == parent) names = 1; } } printf("    a list of processes: %d, the browser is%s in it (%lu)\n", seen, names ? "" : " NOT", GetLastError());
    PROCESS_INFORMATION pi; STARTUPINFOW si = { sizeof si }; WCHAR cmd[] = L"cmd.exe /c exit 0"; say("start cmd.exe", CreateProcessW(L"C:\\Windows\\System32\\cmd.exe", cmd, 0, 0, 0, CREATE_NO_WINDOW, 0, 0, &si, &pi), GetLastError());
    WCHAR me[] = L"probe child nothing"; say("start itself", CreateProcessW(self, me, 0, 0, 0, CREATE_NO_WINDOW, 0, 0, &si, &pi), GetLastError());
    void *x = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); say("memory to write and run", x != 0, GetLastError());
    x = VirtualAlloc(0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); DWORD old; say("memory that becomes code", VirtualProtect(x, 4096, PAGE_EXECUTE_READ, &old), GetLastError());
    say("code that can be written", VirtualProtect((void *)((size_t)deeds & ~4095ull), 4096, PAGE_EXECUTE_READWRITE, &old), GetLastError());
    HANDLE xs = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, PAGE_EXECUTE_READWRITE, 0, 4096, 0); say("a section with code", xs != 0, GetLastError()); if (xs) say("  mapped to run", MapViewOfFile(xs, FILE_MAP_WRITE | FILE_MAP_EXECUTE, 0, 0, 0) != 0, GetLastError());
    void *rx = MapViewOfFile(sheet, FILE_MAP_READ | FILE_MAP_EXECUTE, 0, 0, 4096); say("the sheet as code", rx != 0, GetLastError());
    HMODULE dll = LoadLibraryW(L"C:\\Users\\Public\\probe-foreign.dll"); say("a DLL of somebody else", dll != 0, GetLastError());
    dll = LoadLibraryW(L"user32.dll"); say("user32.dll", dll != 0, GetLastError());
    if (dll) { BOOL(WINAPI *oc)(HWND) = (void *)GetProcAddress(dll, "OpenClipboard"); HANDLE(WINAPI *gd)(UINT) = (void *)GetProcAddress(dll, "GetClipboardData"); HWND(WINAPI *dw)(void) = (void *)GetProcAddress(dll, "GetDesktopWindow"); HWND(WINAPI *cw)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void *) = (void *)GetProcAddress(dll, "CreateWindowExW"); BOOL(WINAPI *ew)(WNDENUMPROC, LPARAM) = (void *)GetProcAddress(dll, "EnumWindows");
        SetLastError(0); BOOL c = oc(0); say("the clipboard", c, GetLastError()); if (c) { SetLastError(0); say("  what is in it", gd(13) != 0, GetLastError()); } SetLastError(0); say("the desktop window", dw() != 0, GetLastError()); SetLastError(0); say("a window", cw(0, L"STATIC", L"x", 0, 0, 0, 1, 1, 0, 0, 0, 0) != 0, GetLastError()); (void)ew; }
    WSADATA wd; int wr = WSAStartup(0x202, &wd); say("WSAStartup", wr == 0, wr);
    if (!wr) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); say("a socket", s != INVALID_SOCKET, WSAGetLastError()); struct sockaddr_in a = { AF_INET, htons(8099) }; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); say("connect to a server on this computer", connect(s, (void *)&a, sizeof a) == 0, WSAGetLastError());
        s = socket(AF_INET, SOCK_STREAM, 0); u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); a.sin_port = htons(443); a.sin_addr.s_addr = htonl(0x01010101); connect(s, (void *)&a, sizeof a); fd_set wf; FD_ZERO(&wf); FD_SET(s, &wf); fd_set ef = wf; struct timeval tv = { 3 }; int sr = select(0, 0, &wf, &ef, &tv); int se = 0, sl = 4; getsockopt(s, SOL_SOCKET, SO_ERROR, (void *)&se, &sl); say("connect to 1.1.1.1:443", sr == 1 && FD_ISSET(s, &wf), se ? se : sr);
        s = socket(AF_INET, SOCK_DGRAM, 0); a.sin_port = htons(53); say("a datagram to 1.1.1.1:53", sendto(s, "x", 1, 0, (void *)&a, sizeof a) == 1, WSAGetLastError());
        s = socket(AF_INET, SOCK_STREAM, 0); a.sin_port = 0; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int br = bind(s, (void *)&a, sizeof a); say("bind", br == 0, WSAGetLastError()); br = listen(s, 1); say("listen", br == 0, WSAGetLastError()); int al = sizeof a; getsockname(s, (void *)&a, &al); SOCKET s2 = socket(AF_INET, SOCK_STREAM, 0); say("connect to itself", connect(s2, (void *)&a, sizeof a) == 0, WSAGetLastError());
        SOCKET un = socket(AF_UNIX, SOCK_STREAM, 0); say("a Unix socket", un != INVALID_SOCKET, WSAGetLastError()); if (un != INVALID_SOCKET) { struct sockaddr_un ua = { AF_UNIX, "C:\\Users\\Public\\probe.sock" }; say("  connect to the browser's", connect(un, (void *)&ua, sizeof ua) == 0, WSAGetLastError()); }
        struct addrinfo *ai; int ar = getaddrinfo("example.com", "80", 0, &ai); say("getaddrinfo", ar == 0, ar); }
    SC_HANDLE sc = OpenSCManagerW(0, 0, SC_MANAGER_CONNECT); say("the service manager", sc != 0, GetLastError());
    HANDLE nm = CreateEventW(0, 0, 0, L"hemo-probe-event"); say("an event with a name", nm != 0, GetLastError()); HANDLE om = OpenEventW(EVENT_MODIFY_STATE, 0, L"Local\\hemo-probe-parent"); say("  the browser's", om != 0, GetLastError()); om = OpenFileMappingW(FILE_MAP_READ, 0, L"Local\\hemo-probe-map"); say("a section of the browser by name", om != 0, GetLastError());
    HMODULE ole = LoadLibraryW(L"ole32.dll"); if (ole) { HRESULT(WINAPI *ci)(void *, DWORD) = (void *)GetProcAddress(ole, "CoInitializeEx"); HRESULT(WINAPI *cc)(REFCLSID, void *, DWORD, REFIID, void **) = (void *)GetProcAddress(ole, "CoCreateInstance"); HRESULT hr = ci(0, 0); CLSID shell = { 0x13709620, 0xC279, 0x11CE, { 0xA4, 0x9E, 0x44, 0x45, 0x53, 0x54, 0, 0 } }; IID unk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }; void *o; HRESULT h2 = cc(&shell, 0, 5, &unk, &o); printf("    COM: CoInitializeEx %08lx, Shell.Application %08lx\n", hr, h2); } else printf("    ole32.dll: %lu\n", GetLastError());
    HMODULE ws = LoadLibraryW(L"winspool.drv"); printf("    winspool.drv %s (%lu)\n", ws ? "loaded" : "refused", GetLastError());
    QuerySystem qs = (void *)GetProcAddress(GetModuleHandleA("ntdll"), "NtQuerySystemInformation"); ULONG got = 0; NTSTATUS q = qs(5, 0, 0, &got); printf("    NtQuerySystemInformation(processes) %08lx, %lu bytes\n", q, got);
    printf("  done\n"); fflush(stdout);
}

static int child(int argc, WCHAR **argv) {
    setvbuf(stdout, 0, _IOFBF, 65536);
    if (!wcscmp(argv[2], L"nothing")) return 7;
    if (!wcscmp(argv[2], L"deeds")) { deeds(_wtoi(argv[3]), (HANDLE)_wcstoui64(argv[4], 0, 10), (HANDLE)_wcstoui64(argv[5], 0, 10)); return 7; }
    if (!wcscmp(argv[2], L"eat")) { SIZE_T all = 0; for (;;) { void *p = VirtualAlloc(0, 64 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!p) break; all += 64; if (all > 16384) break; } printf("  committed %zu MB, then error %lu\n", all, GetLastError()); SIZE_T pieces = 0; for (;;) { void *p = malloc(1000); if (!p) break; pieces++; if (pieces > 40000000) break; } printf("  and %zu small pieces\n", pieces); fflush(stdout); return 7; }
    if (!wcscmp(argv[2], L"crash")) { *(volatile int *)0 = 1; }
    if (!wcscmp(argv[2], L"forever")) { for (volatile unsigned i = 0;; i++); }
    if (!wcscmp(argv[2], L"middle")) {
        // Starts a child in a job of its own that never ends, says its number, and is ended itself.
        HANDLE job = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = { 0 }; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l);
        BYTE list[512]; SIZE_T size = sizeof list; STARTUPINFOEXW si = { 0 }; PROCESS_INFORMATION pi; InitializeProcThreadAttributeList((void *)list, 1, 0, &size); UpdateProcThreadAttribute((void *)list, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job, sizeof job, 0, 0); si.StartupInfo.cb = sizeof si; si.lpAttributeList = (void *)list;
        WCHAR line[] = L"probe child forever"; if (!CreateProcessW(self, line, 0, 0, FALSE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, 0, 0, &si.StartupInfo, &pi)) printf("0 %lu\n", GetLastError()); else printf("%lu\n", pi.dwProcessId); fflush(stdout); Sleep(60000);
    }
    return 8;
}

// --- The rest --------------------------------------------------------------------------------------------------------------------

static void lifetime(void) {
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE }; HANDLE r, w; CreatePipe(&r, &w, &sa, 0); SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = w; si.hStdError = w; WCHAR line[] = L"probe child middle";
    if (!CreateProcessW(self, line, 0, 0, TRUE, CREATE_NO_WINDOW, 0, 0, &si, &pi)) { printf("middle: %lu\n", GetLastError()); return; }
    CloseHandle(w); char b[64] = { 0 }; DWORD n; ReadFile(r, b, 63, &n, 0); DWORD id = atoi(b); HANDLE k = OpenProcess(SYNCHRONIZE, 0, id); printf("== a page that never listens, when its browser is ended: child %lu, open %d\n", id, k != 0);
    printf("  before: %s\n", WaitForSingleObject(k, 300) == WAIT_TIMEOUT ? "runs" : "gone"); double t = now(); TerminateProcess(pi.hProcess, 1); printf("  after: %s, %.1f ms\n", WaitForSingleObject(k, 5000) == WAIT_OBJECT_0 ? "gone" : "RUNS ON", now() - t); fflush(stdout);
}

static void sockets(void) {
    printf("== sockets\n"); WSADATA wd; WSAStartup(0x202, &wd);
    SOCKET u = socket(AF_UNIX, SOCK_STREAM, 0); struct sockaddr_un a = { AF_UNIX }; strcpy(a.sun_path, "C:\\Users\\Public\\probe.sock"); DeleteFileA(a.sun_path);
    printf("  Unix: socket %d, bind %d, listen %d (%d)\n", u != INVALID_SOCKET, bind(u, (void *)&a, sizeof a), listen(u, 5), WSAGetLastError());
    SOCKET c = socket(AF_UNIX, SOCK_STREAM, 0); WSAPOLLFD p = { u, POLLRDNORM }; printf("  connect %d, WSAPoll sees it %d\n", connect(c, (void *)&a, sizeof a), WSAPoll(&p, 1, 1000)); SOCKET s = accept(u, 0, 0); send(c, "abc", 3, 0); WSAPOLLFD q = { s, POLLRDNORM }; printf("  accept %d, WSAPoll sees bytes %d\n", s != INVALID_SOCKET, WSAPoll(&q, 1, 1000));
}

static void folder_rights(void) {
    WCHAR p[MAX_PATH]; ExpandEnvironmentStringsW(L"%LOCALAPPDATA%", p, MAX_PATH); PSECURITY_DESCRIPTOR sd; if (GetNamedSecurityInfoW(p, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, 0, 0, 0, 0, &sd)) return; char *s; ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, 1, 7, &s, 0); printf("== %ls\n  %s\n", p, s);
    wcscat(p, L"\\HemoProbe"); CreateDirectoryW(p, 0); if (!GetNamedSecurityInfoW(p, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, 0, 0, 0, 0, &sd)) { ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, 1, 7, &s, 0); printf("  a folder in it: %s\n", s); }
    GetModuleFileNameW(0, p, MAX_PATH); if (!GetNamedSecurityInfoW(p, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, 0, 0, 0, 0, &sd)) { ConvertSecurityDescriptorToStringSecurityDescriptorA(sd, 1, 7, &s, 0); printf("  this program: %s\n", s); }
}

int wmain(int argc, WCHAR **argv) {
    GetModuleFileNameW(0, self, MAX_PATH);
    if (argc > 2 && !wcscmp(argv[1], L"child")) return child(argc, argv);
    setvbuf(stdout, 0, _IOFBF, 65536);
    HANDLE pipe = CreateNamedPipeW(L"\\\\.\\pipe\\hemo-probe", PIPE_ACCESS_DUPLEX, PIPE_REJECT_REMOTE_CLIENTS, 5, 4096, 4096, 0, 0); HANDLE ev = CreateEventW(0, 0, 0, L"Local\\hemo-probe-parent"); HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, L"Local\\hemo-probe-map"); printf("pipe %d, event %d, map %d\n", pipe != INVALID_HANDLE_VALUE, ev != 0, map != 0);
    folder_rights(); sockets(); lifetime();

    const DWORD64 one = 1;
    if (argc > 1) go("nothing locked", 0, 0, 0, L"deeds", 0, 0);
    printf("== does it start?\n");
    go("job", JOB, 0, 0, L"nothing", 0, 1); go("children", CHILDREN, 0, 0, L"nothing", 0, 1); go("children, with a console", CHILDREN | CONSOLE, 0, 0, L"nothing", 0, 1); go("handles", HANDLES, 0, 0, L"nothing", 0, 1); go("less token", TOKEN, 0, 0, L"nothing", 0, 1); go("strict token", STRICTTOKEN, 0, 0, L"nothing", 0, 1);
    go("LPAC, our environment", LPAC, 0, 0, L"nothing", 0, 1); go("LPAC, little environment", LPAC | ENV_LITTLE, 0, 0, L"nothing", 0, 1); go("LPAC, SystemRoot", LPAC | ENV_ROOT, 0, 0, L"nothing", 0, 1); go("LPAC, LOCALAPPDATA", LPAC | ENV_LOCAL, 0, 0, L"nothing", 0, 1); go("LPAC, empty environment", LPAC | ENV_NONE, 0, 0, L"nothing", 0, 1); go("LPAC, less token, little", LPAC | TOKEN | ENV_LITTLE, 0, 0, L"nothing", 0, 1);
    go("lowbox token", LOWBOX | ENV_LITTLE, 0, 0, L"nothing", 0, 1); go("less lowbox token", LOWBOX | TOKEN | ENV_LITTLE, 0, 0, L"nothing", 0, 1);
    go("LPAC with a profile", LPAC | PROFILE, 0, 0, L"nothing", 0, 0); go("LPAC with a profile, little", LPAC | PROFILE | ENV_LITTLE, 0, 0, L"nothing", 0, 0);
    go("LPAC, a child of a profile", LPAC | PROFILE | KEEP_PROFILE | OF_PROFILE | ENV_LITTLE, 0, 0, L"nothing", 0, 0); go("LPAC, another child of it", LPAC | PROFILE | KEEP_PROFILE | OF_PROFILE | ENV_LITTLE, 0, 0, L"nothing", 0, 0); { HRESULT hr = DeleteAppContainerProfile(moniker); printf("  the profile goes: %08lx\n", hr); moniker[0] = 0; }
    // From here on with what works in any case.
    int all = LPAC | JOB | CHILDREN | HANDLES | PROFILE | ENV_LOCAL;
    go("only as everyone ..", TOKEN4, 0, 0, L"nothing", 0, 1); go("without user and groups", TOKEN3, 0, 0, L"nothing", 0, 1); go("all, only as everyone ..", all | TOKEN4, 0, 0, L"nothing", 0, 1); go("all, without user and groups", all | TOKEN3, 0, 0, L"nothing", 0, 1);
    go("all of these", all, 0, 0, L"nothing", 0, 1); go("  and the less token", all | TOKEN, 0, 0, L"nothing", 0, 1); go("  and the strict token", all | STRICTTOKEN, 0, 0, L"nothing", 0, 1);
    struct { const char *name; int bit, second; } m[] = { { "DEP", 0, 0 }, { "SEHOP", 2, 0 }, { "force relocate", 8, 0 }, { "heap terminate", 12, 0 }, { "bottom-up ASLR", 16, 0 }, { "high entropy ASLR", 20, 0 }, { "strict handles", 24, 0 }, { "no win32k", 28, 0 }, { "no extension points", 32, 0 }, { "no dynamic code", 36, 0 }, { "CFG", 40, 0 }, { "only Microsoft's DLLs", 44, 0 }, { "no fonts", 48, 0 }, { "no remote images", 52, 0 }, { "no low images", 56, 0 }, { "System32 first", 60, 0 },
        { "loader integrity", 4, 1 }, { "strict CFG", 8, 1 }, { "module tampering", 12, 1 }, { "indirect branches", 16, 1 }, { "speculative store bypass", 24, 1 }, { "shadow stacks", 28, 1 }, { "context IP", 32, 1 }, { "no CET APIs in process", 48, 1 }, { "redirection trust", 52, 1 }, { "no FSCTL", 56, 1 } };
    DWORD64 a1 = 0, a2 = 0; for (int i = 0; i < 26; i++) { DWORD c = go(m[i].name, all, m[i].second ? 0 : one << m[i].bit, m[i].second ? one << m[i].bit : 0, L"nothing", 0, 1); if (c == 7 && strcmp(m[i].name, "strict CFG")) { if (m[i].second) a2 |= one << m[i].bit; else a1 |= one << m[i].bit; } }
    printf("  those that work: %016llx %016llx\n", a1, a2); go("all that work", all, a1, a2, L"nothing", 0, 1); go("  and the less token", all | TOKEN, a1, a2, L"nothing", 0, 1);
    if (argc > 1) go("LPAC, job, no children, handles", all, 0, 0, L"deeds", 0, 0);
    go("only the first word", all | TOKEN3, a1, 0, L"deeds", 0, 0);
    go("and all policies", all, a1, a2, L"deeds", 0, 0);
    go("and only as everyone ..", all | TOKEN4, a1, a2, L"deeds", 0, 0);
    go("and without user and groups", all | TOKEN3, a1, a2, L"deeds", 0, 0);
    go("AppContainer, all policies", AC | JOB | CHILDREN | HANDLES | PROFILE | ENV_LOCAL, a1, a2, L"deeds", 0, 0);
    go("memory, 512 MB at most", all, a1, a2, L"eat", 512ull << 20, 0); go("a crash", all, a1, a2, L"crash", 0, 0);
    double t = now(); for (int i = 0; i < 20; i++) go("speed", all | TOKEN, a1, a2, L"nothing", 0, 1); printf("  %.1f ms each\n", (now() - t) / 20);
    return 0;
}
