#include "version.h"
#include "safety.h"
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <map>
static WS dir; static std::map<WS, WS> kept; static std::map<WS, Bytes> last; static wchar_t crashFile[1100]; static bool inCrash;
static WS baseDir() { wchar_t t[MAX_PATH + 1]; GetTempPathW(MAX_PATH, t); return WS(t) + L"ADFManager_recovery"; }
static bool put(const WS &p, const Bytes &d) { WS t = p + L".new"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; bool k = WriteFile(h, d.data(), d.size(), &n, 0) && n == d.size(); CloseHandle(h); return k && MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING); }
// Each run has its own folder, with a lock file that exists only while that run is alive
static HANDLE lock_ = INVALID_HANDLE_VALUE;
static void ensureDir() { CreateDirectoryW(baseDir().c_str(), 0); CreateDirectoryW(dir.c_str(), 0); if (lock_ == INVALID_HANDLE_VALUE) lock_ = CreateFileW((dir + L"\\lock").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, 0); }
void safetyKeep(const wchar_t *kind, const WS &name, const Bytes &d) {
    if (dir.empty() || d.empty()) return; WS n = name; for (size_t i = 0; i < n.size(); i++) if (n[i] < 32 || n[i] > 126 || wcschr(L"\\/:*?\"<>|", n[i])) n[i] = '_'; if (n.empty()) n = kind; WS p = dir + L"\\" + n;
    if (kept.count(kind) && kept[kind] == p && last[kind] == d) return; ensureDir(); if (kept.count(kind) && kept[kind] != p) DeleteFileW(kept[kind].c_str()); if (put(p, d)) { kept[kind] = p; last[kind] = d; }
}
void safetyDrop(const wchar_t *kind) { if (kept.count(kind)) { DeleteFileW(kept[kind].c_str()); kept.erase(kind); last.erase(kind); } }
void safetyEnd() { safetyDrop(L"disk"); safetyDrop(L"icon"); if (!dir.empty() && !inCrash) { if (lock_ != INVALID_HANDLE_VALUE) CloseHandle(lock_); lock_ = INVALID_HANDLE_VALUE; RemoveDirectoryW(dir.c_str()); RemoveDirectoryW(baseDir().c_str()); } }
// No heap use from here on: it may be the thing that is broken
static void writeCrash(DWORD code, void *at, CONTEXT *c) {
    static char o[12000]; HMODULE me = GetModuleHandleW(0), m = 0; static char name[MAX_PATH]; GetModuleHandleExA(6, (LPCSTR)at, &m); name[0] = 0; if (m) GetModuleFileNameA(m, name, MAX_PATH); SYSTEMTIME s; GetLocalTime(&s); OSVERSIONINFOW v = { sizeof v }; 
    int n = sprintf(o, "ADF Manager " VERSION " crash report\r\nBuilt %s %s\r\n%04d-%02d-%02d %02d:%02d:%02d\r\nCode %08lX at %p\r\nIn %s + %lX\r\nHandles: GDI %lu, USER %lu\r\nCalls inside the program:", __DATE__, __TIME__, s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, code, at, name, (DWORD)((char *)at - (char *)m), GetGuiResources(GetCurrentProcess(), 0), GetGuiResources(GetCurrentProcess(), 1)); (void)v;
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)((char *)me + ((IMAGE_DOS_HEADER *)me)->e_lfanew); DWORD lo = (DWORD)(DWORD_PTR)me, hi = lo + h->OptionalHeader.SizeOfImage; if (c) { DWORD *p = (DWORD *)(DWORD_PTR)c->Esp; MEMORY_BASIC_INFORMATION mi; DWORD end = VirtualQuery(p, &mi, sizeof mi) ? (DWORD)(DWORD_PTR)mi.BaseAddress + mi.RegionSize : 0; for (int k = 0; k < 6000 && n < 11000 && (DWORD)(DWORD_PTR)(p + 1) <= end; p++, k++) if (*p > lo && *p < hi) n += sprintf(o + n, " %lX", *p - lo); }
    n += sprintf(o + n, "\r\n"); HANDLE f = CreateFileW(crashFile, FILE_APPEND_DATA, 0, 0, OPEN_ALWAYS, 0, 0); if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, o, n, &w, 0); CloseHandle(f); }
}
static LONG WINAPI crash(EXCEPTION_POINTERS *e) {
    if (inCrash) TerminateProcess(GetCurrentProcess(), 1); inCrash = true; WCHAR b[MAX_PATH]; wcscpy(b, crashFile); wchar_t *s = wcsrchr(b, '\\'); if (s) { *s = 0; wchar_t *q = wcsrchr(b, '\\'); if (q) { *q = 0; CreateDirectoryW(b, 0); *q = '\\'; } CreateDirectoryW(b, 0); }
    writeCrash(e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, e->ContextRecord); MessageBoxW(0, L"ADF Manager ran into a problem and has to close.\n\nCopies of your unsaved work were kept. Start the program again to get them back.", L"ADF Manager", MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND); TerminateProcess(GetCurrentProcess(), 1); return EXCEPTION_EXECUTE_HANDLER;
}
static void onTerminate() { RaiseException(0xE0ADF001, 0, 0, 0); }
void safetyStart() { wchar_t n[48]; swprintf(n, 48, L"\\%u_%u", GetCurrentProcessId(), GetTickCount()); dir = baseDir() + n; wcsncpy(crashFile, (dir + L"\\crash.txt").c_str(), 1099); SetUnhandledExceptionFilter(crash); std::set_terminate(onTerminate); }
void safetyCaught(HWND w, const char *what) {
    static bool busy; if (busy) return; busy = true; ensureDir(); HANDLE f = CreateFileW(crashFile, FILE_APPEND_DATA, 0, 0, OPEN_ALWAYS, 0, 0); if (f != INVALID_HANDLE_VALUE) { char o[300]; DWORD k; int n = snprintf(o, 300, "Stopped error: %s\r\n", what); WriteFile(f, o, n, &k, 0); CloseHandle(f); }
    say(GetAncestor(w, GA_ROOT), L"Something went wrong with that action (" + wide(what) + L").\n\nYour work is still open. Save it under a new name to be safe.", MB_ICONWARNING); busy = false;
}
static bool running(const WS &d) { HANDLE h = CreateFileW((d + L"\\lock").c_str(), GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); DeleteFileW((d + L"\\lock").c_str()); return false; } DWORD e = GetLastError(); return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND; }
void safetyRecover(HWND w) {
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((baseDir() + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; WS out, list; int files = 0;
    do { DWORD pid = wcstoul(f.cFileName, 0, 10); if (!pid || !(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue; WS d = baseDir() + L"\\" + f.cFileName; if (d == dir || running(d)) continue; WIN32_FIND_DATAW g; HANDLE k = FindFirstFileW((d + L"\\*").c_str(), &g); if (k == INVALID_HANDLE_VALUE) continue;
        do { if (g.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; WS n = g.cFileName; if (n.size() > 4 && n.substr(n.size() - 4) == L".new") { DeleteFileW((d + L"\\" + n).c_str()); continue; } if (out.empty()) { wchar_t b[MAX_PATH] = L""; SHGetFolderPathW(w, CSIDL_PERSONAL, 0, 0, b); SYSTEMTIME s; GetLocalTime(&s); wchar_t t[80]; out = WS(b) + L"\\ADF Manager recovered"; CreateDirectoryW(out.c_str(), 0); swprintf(t, 80, L"\\%04d-%02d-%02d %02d.%02d.%02d", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond); out += t; CreateDirectoryW(out.c_str(), 0); }
            WS to = out + L"\\" + n; for (int i = 2; GetFileAttributesW(to.c_str()) != INVALID_FILE_ATTRIBUTES && i < 50; i++) to = out + L"\\" + std::to_wstring(i) + L"_" + n; if (MoveFileExW((d + L"\\" + n).c_str(), to.c_str(), MOVEFILE_COPY_ALLOWED)) { files++; list += L"\n    " + n; } } while (FindNextFileW(k, &g)); FindClose(k); RemoveDirectoryW(d.c_str()); } while (FindNextFileW(h, &f)); FindClose(h);
    if (files && say(w, L"ADF Manager closed unexpectedly last time. These files were kept:\n" + list + L"\n\nThey are in Documents, under \"ADF Manager recovered\". Open that folder now?", MB_ICONINFORMATION | MB_YESNO) == IDYES) ShellExecuteW(w, L"open", out.c_str(), 0, 0, SW_SHOWNORMAL);
}
