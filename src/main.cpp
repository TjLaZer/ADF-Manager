// ADF Manager - browse and edit Amiga floppy images on Windows. By TjLaZer 2026.
#include "main.h"
#include "version.h"
#include "crunch.h"
#include "pictui.h"
#include "iconed.h"
#include "safety.h"
#include "floppyui.h"
#include <shlobj.h>
#include <shellapi.h>
#include <commdlg.h>
#include <ole2.h>
#include <stdio.h>
#include <time.h>
#include <zlib.h>
#include <mmsystem.h>
#include <algorithm>
#include <map>
HINSTANCE inst; int dpi = 96; HFONT mono; static HFONT ui;
static HWND wnd, tool, tree, lst, stat, bup, epath, efind, prev, pbtn[3]; static HIMAGELIST icons, tbicons; static HBRUSH barBrush;
static Adf A; static bool open_ = false, dirty = false, gz = false, bak = true, dragging = false, filling = false;
static WS file; static std::vector<std::string> cwd; static std::vector<Entry> items; static int sortCol = 0; static bool sortDown = false; static int split = 200, psplit = 290; static bool showPrev = true; static WS suggest, uaeExe, uaeCfg; static std::vector<WS> uaeRecent; static std::map<int, std::pair<Kind, std::string> > kinds;
struct Snap { Bytes img; std::vector<std::string> cwd; }; static std::vector<Snap> undo_, redo_;
static FloppyDisk onFloppy; static bool haveFloppy = false;     // the real disk the open one came from or was written to
static WS tempRoot; static int tempNo = 0;
#define APP L"ADF Manager"
// ---------------------------------------------------------------- helpers
WS wide(const std::string &s) { WS w; for (size_t i = 0; i < s.size(); i++) w += (wchar_t)(u8)s[i]; return w; }
bool narrow(const WS &w, std::string &s) { bool k = true; s.clear(); for (size_t i = 0; i < w.size(); i++) { if (w[i] > 255) { k = false; s += '_'; } else s += (char)w[i]; } return k; }
int say(HWND p, const WS &t, UINT f) { return MessageBoxW(p, t.c_str(), APP, f); }
static void oops() { say(wnd, wide(A.err), MB_ICONWARNING); }
static WS num(long long n) { wchar_t t[32]; swprintf(t, 32, L"%I64d", n); WS s = t; for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, L","); return s; }
static AmiDate fromFt(FILETIME f) {
    FILETIME l; FileTimeToLocalFileTime(&f, &l); ULARGE_INTEGER u; u.LowPart = l.dwLowDateTime; u.HighPart = l.dwHighDateTime;
    long long t = (long long)(u.QuadPart / 200000) - 252460800LL * 50 - 11644473600LL * 50; AmiDate d = { 0, 0, 0 }; if (t < 0) return d;   // 1/50 s since 1 Jan 1978
    d.days = t / 4320000; t %= 4320000; d.mins = t / 3000; d.ticks = t % 3000; return d;
}
static AmiDate now() { FILETIME f; GetSystemTimeAsFileTime(&f); return fromFt(f); }
static bool goodDate(AmiDate d) { return d.days >= 0 && d.days < 50000 && d.mins >= 0 && d.mins < 1440 && d.ticks >= 0 && d.ticks < 3000; }
static FILETIME toFt(AmiDate d) {
    ULARGE_INTEGER u; u.QuadPart = ((11644473600LL + 252460800LL) * 50 + d.days * 4320000LL + d.mins * 3000LL + d.ticks) * 200000LL;
    FILETIME l = { u.LowPart, u.HighPart }, f; LocalFileTimeToFileTime(&l, &f); return f;
}
static WS dateStr(AmiDate d) {
    if (!goodDate(d) || (!d.days && !d.mins && !d.ticks)) return L"";
    ULARGE_INTEGER u; u.QuadPart = ((11644473600LL + 252460800LL) * 50 + d.days * 4320000LL + d.mins * 3000LL + d.ticks) * 200000LL;
    FILETIME l = { u.LowPart, u.HighPart }; SYSTEMTIME s; FileTimeToSystemTime(&l, &s); wchar_t t[40]; swprintf(t, 40, L"%04d-%02d-%02d %02d:%02d:%02d", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond); return t;
}
static WS protStr(u32 p) { static const wchar_t *n = L"hsparwed"; WS s; for (int i = 7; i >= 0; i--) { bool on = p >> i & 1; if (i < 4) on = !on; s += on ? n[7 - i] : L'-'; } return s; }
// Amiga names may hold characters Windows forbids: these become %XX and are turned back on the way in.
static bool reserved(const WS &w) {
    WS s = w.substr(0, w.find(L'.')); for (size_t i = 0; i < s.size(); i++) s[i] = towupper(s[i]);
    if (s == L"CON" || s == L"PRN" || s == L"AUX" || s == L"NUL") return true;
    return s.size() == 4 && (s.substr(0, 3) == L"COM" || s.substr(0, 3) == L"LPT") && s[3] >= '1' && s[3] <= '9';
}
static WS winName(const std::string &a) {
    WS w = wide(a), o; bool res = reserved(w);
    for (size_t i = 0; i < w.size(); i++) {
        wchar_t c = w[i]; bool bad = c < 32 || (c >= 127 && c < 160) || wcschr(L"\\/:*?\"<>|", c) || (i + 1 == w.size() && (c == '.' || c == ' ')) || (!i && (res || c == ' '))
            || (c == '%' && i + 2 < w.size() && iswxdigit(w[i + 1]) && iswxdigit(w[i + 2]));
        if (bad) { wchar_t t[8]; swprintf(t, 8, L"%%%02X", c); o += t; } else o += c;
    }
    return o.empty() ? L"_" : o;
}
static bool amiName(const WS &w, std::string &s) {
    WS d; for (size_t i = 0; i < w.size(); i++) if (w[i] == '%' && i + 2 < w.size() && iswxdigit(w[i + 1]) && iswxdigit(w[i + 2])) { d += (wchar_t)wcstol(w.substr(i + 1, 2).c_str(), 0, 16); i += 2; } else d += w[i];
    std::string t; if (narrow(d, t) && winName(t) == w) { s = t; return true; }
    return narrow(w, s);
}
static std::string winNameA(const WS &w) { std::string s; narrow(w, s); return s; }
static bool slurp(const WS &p, Bytes &d, FILETIME *ft = 0, long long lim = 64 << 20) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER z; DWORD n = 0; bool k = GetFileSizeEx(h, &z) && z.QuadPart <= lim; if (k) { d.resize(z.QuadPart); k = d.empty() || (ReadFile(h, &d[0], d.size(), &n, 0) && n == d.size()); }
    if (ft) GetFileTime(h, 0, 0, ft); CloseHandle(h); return k;
}
static bool dump(const WS &p, const Bytes &d, const FILETIME *ft = 0) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; bool k = d.empty() || (WriteFile(h, &d[0], d.size(), &n, 0) && n == d.size()); if (ft) SetFileTime(h, 0, 0, ft); if (!CloseHandle(h)) k = false; return k;
}
static bool isDirW(const WS &p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
static bool exists(const WS &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static WS base(const WS &p) { size_t i = p.find_last_of(L"\\/"); return i == WS::npos ? p : p.substr(i + 1); }
static WS ext(const WS &p) { WS b = base(p); size_t i = b.rfind(L'.'); b = i == WS::npos ? L"" : b.substr(i); for (size_t k = 0; k < b.size(); k++) b[k] = towlower(b[k]); return b; }
static void wipe(const WS &d) {                 // only ever called on our own temp folder
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { WS n = f.cFileName; if (n == L"." || n == L"..") continue; n = d + L"\\" + n; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) wipe(n); else DeleteFileW(n.c_str()); } while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(d.c_str());
}
struct InpArg { const wchar_t *t, *l; WS *v; int max; };
static INT_PTR CALLBACK inputProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    InpArg *p = (InpArg *)GetWindowLongPtr(w, DWLP_USER);
    if (m == WM_INITDIALOG) { SetWindowLongPtr(w, DWLP_USER, b); p = (InpArg *)b; SetWindowTextW(w, p->t); SetDlgItemTextW(w, IDC_TEXT, p->l); SendDlgItemMessage(w, IDC_EDIT, EM_SETLIMITTEXT, p->max, 0); SetDlgItemTextW(w, IDC_EDIT, p->v->c_str()); SendDlgItemMessage(w, IDC_EDIT, EM_SETSEL, 0, -1); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDOK) { wchar_t t[512]; GetDlgItemTextW(w, IDC_EDIT, t, 512); *p->v = t; EndDialog(w, 1); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDCANCEL) { EndDialog(w, 0); return TRUE; } return FALSE;
}
bool input(HWND p, const wchar_t *t, const wchar_t *l, WS &v, int max) { InpArg a = { t, l, &v, max }; return DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_INPUT), p, inputProc, (LPARAM)&a) == 1; }
bool runModal(HWND own, HWND w, HACCEL ac) {
    EnableWindow(own, FALSE); MSG m;
    while (IsWindow(w)) { int r = GetMessageW(&m, 0, 0, 0); if (r <= 0) { PostQuitMessage(m.wParam); break; } if (!TranslateAccelerator(w, ac, &m)) { TranslateMessage(&m); DispatchMessageW(&m); } }
    EnableWindow(own, TRUE); SetForegroundWindow(own); SetFocus(own == wnd ? lst : own); return true;
}
enum { I_DISK, I_DRAWER, I_FILE };
static int iconOf(const Entry &e) { static const int k[] = { 2, 3, 4, 5, 6, 7, 0, 8, 6 }; return e.isDir() ? I_DRAWER : k[kinds[e.block].first]; }
static void classify(const Entry &e) {
    std::pair<Kind, std::string> k(K_OTHER, e.isDir() ? "Drawer" : e.isLink() ? "Link" : "");
    if (e.isFile()) { if (e.size == 901120 || e.size == 1802240) k = std::make_pair(K_DISK, std::string("ADF disk")); else { Bytes d; if (e.size > 2 << 20) d = A.head(e, 1 << 16); else A.read(e, d); k.first = identify(d, e.name, k.second); } } kinds[e.block] = k;
}
// Settings live in the registry under HKCU\Software\TjLaZer\ADFManager
WS getSet(const wchar_t *n) { wchar_t b[1024] = L""; DWORD z = sizeof b - 2; HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\TjLaZer\\ADFManager", 0, KEY_READ, &k)) return L""; RegQueryValueExW(k, n, 0, 0, (BYTE *)b, &z); RegCloseKey(k); return b; }
void putSet(const wchar_t *n, const WS &v) { HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\TjLaZer\\ADFManager", 0, 0, 0, KEY_WRITE, 0, &k, 0)) return; RegSetValueExW(k, n, 0, REG_SZ, (const BYTE *)v.c_str(), v.size() * 2 + 2); RegCloseKey(k); }
// ---------------------------------------------------------------- views
static int dirOf(const std::vector<std::string> &p) { int d = A.root; Entry e; for (size_t i = 0; i < p.size(); i++) { if (!A.find(d, p[i], e) || !e.isDir()) return 0; d = e.block; } return d; }
static int here() { int d = dirOf(cwd); while (!d && !cwd.empty()) { cwd.pop_back(); d = dirOf(cwd); } return d ? d : A.root; }
static bool lessEntry(const Entry &a, const Entry &b) {
    if (a.isDir() != b.isDir()) return a.isDir(); int c = 0;
    if (sortCol == 1) c = a.size < b.size ? -1 : a.size > b.size; else if (sortCol == 2) c = protStr(a.prot).compare(protStr(b.prot));
    else if (sortCol == 3) c = kinds[a.block].second.compare(kinds[b.block].second); else if (sortCol == 4) { long long x = a.date.days * 4320000LL + a.date.mins * 3000LL + a.date.ticks, y = b.date.days * 4320000LL + b.date.mins * 3000LL + b.date.ticks; c = x < y ? -1 : x > y; } else if (sortCol == 5) c = _wcsicmp(wide(a.comment).c_str(), wide(b.comment).c_str());
    if (!c) { c = _wcsicmp(wide(a.name).c_str(), wide(b.name).c_str()); if (!sortCol) return sortDown ? c > 0 : c < 0; return c < 0; }
    return sortDown ? c > 0 : c < 0;
}
static HTREEITEM addNode(HTREEITEM p, const WS &t, int blk) { TVINSERTSTRUCTW i = {}; i.hParent = p; i.hInsertAfter = TVI_LAST; i.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_IMAGE | TVIF_SELECTEDIMAGE; i.item.pszText = (wchar_t *)t.c_str(); i.item.lParam = blk; i.item.iImage = i.item.iSelectedImage = p == TVI_ROOT ? I_DISK : I_DRAWER; return (HTREEITEM)SendMessage(tree, TVM_INSERTITEMW, 0, (LPARAM)&i); }
static HTREEITEM selNode;
static void fillTree(HTREEITEM p, int d, int cur, int depth) {
    if (d == cur) selNode = p; if (depth > 60) return; std::vector<Entry> v = A.list(d);
    std::sort(v.begin(), v.end(), [](const Entry &a, const Entry &b) { return _wcsicmp(wide(a.name).c_str(), wide(b.name).c_str()) < 0; });
    for (size_t i = 0; i < v.size(); i++) if (v[i].isDir()) fillTree(addNode(p, wide(v[i].name), v[i].block), v[i].block, cur, depth + 1);
    TreeView_Expand(tree, p, TVE_EXPAND);
}
static std::vector<int> selection() { std::vector<int> v; for (int i = -1; (i = ListView_GetNextItem(lst, i, LVNI_SELECTED)) >= 0;) v.push_back(i); return v; }
static void previewSoon() { SetTimer(wnd, 1, 60, 0); }
static void part(int i, const WS &s) { SendMessage(stat, SB_SETTEXTW, i, (LPARAM)s.c_str()); }
static void status() {
    std::vector<int> v = selection(); static const int one[] = { M_VIEW, M_DISASM }, any[] = { M_EXTRACT, M_DELETE }; bool d = open_ && A.dos, file1 = v.size() == 1 && !items[v[0]].isDir();
    for (int i = 0; i < 2; i++) { SendMessage(tool, TB_ENABLEBUTTON, one[i], d && (i ? file1 : v.size() == 1)); SendMessage(tool, TB_ENABLEBUTTON, any[i], d && !v.empty() && !(i && A.isArchive())); }
    Kind k = file1 ? kinds[items[v[0]].block].first : K_OTHER; SendMessage(tool, TB_ENABLEBUTTON, M_UNPACK, d && file1 && (k == K_PACKED || k == K_ARCHIVE || k == K_DISK)); previewSoon();
    SendMessage(stat, SB_SETTEXTW, 1 | (d && !A.isArchive() && A.bmOk ? SBT_OWNERDRAW : 0), (LPARAM)(d && !A.isArchive() && !A.bmOk ? L"Free space unknown" : L""));
    if (!open_) { part(0, L"Open a disk, make a new one, or drop one here"); part(2, L""); return; }
    long long z = 0; for (size_t i = 0; i < v.size(); i++) z += items[v[i]].size; WS s;
    if (!A.dos) s = L"No AmigaDOS files on this disk. Disk > Edit sectors shows the raw contents.";
    else if (v.empty()) s = num(items.size()) + (items.size() == 1 ? L" item" : L" items"); else s = num(v.size()) + L" selected, " + num(z) + L" bytes"; part(0, s);
    static const wchar_t *fsn[] = { L"OFS", L"FFS", L"OFS Intl", L"FFS Intl", L"OFS DirCache", L"FFS DirCache" };
    s = A.isArchive() ? L"LHA archive, read only" : A.dos ? WS(fsn[A.fs]) + (A.bootable() ? L", bootable" : L", not bootable") : A.bootable() ? L"Boot block OK" : L""; if (A.dos && !A.isArchive() && (A.errors || !A.bmOk)) s += L"  -  ERRORS: see Disk > Check disk"; part(2, s);
}
static void drawFree(DRAWITEMSTRUCT *d) {       // how full the disk is
    int total = A.nb - 4, f = A.freeBlocks(); RECT r = d->rcItem; int h = r.bottom - r.top, w = PX(110); RECT b = { r.left + PX(8), r.top + h / 2 - PX(4), r.left + PX(8) + w, r.top + h / 2 + PX(5) }; HBRUSH g = CreateSolidBrush(RGB(205, 212, 222)), c = CreateSolidBrush(f * 20 < total ? RGB(196, 74, 32) : RGB(47, 111, 196)); FillRect(d->hDC, &b, g); b.right = b.left + (int)((long long)w * (total - f) / std::max(total, 1)); FillRect(d->hDC, &b, c); DeleteObject(g); DeleteObject(c);
    WS s = num((long long)f * A.dataPer() / 1024) + L" KB free (" + num(f) + L" blocks)"; r.left += PX(16) + w; SetBkMode(d->hDC, TRANSPARENT); DrawTextW(d->hDC, s.c_str(), -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
}
static void refresh(const std::vector<std::string> *sel = 0) {
    filling = true; WS t = open_ ? (dirty ? L"*" : L"") + (file.empty() ? suggest.empty() ? WS(L"New disk") : suggest : base(file)) + L" - " APP : APP; SetWindowTextW(wnd, t.c_str());
    SendMessage(tree, WM_SETREDRAW, 0, 0); SendMessage(lst, WM_SETREDRAW, 0, 0); kinds.clear(); { WS q; if (open_ && A.dos) { q = wide(A.label()) + L":"; here(); for (size_t i = 0; i < cwd.size(); i++) q += (i ? L"/" : L"") + wide(cwd[i]); } SetWindowTextW(epath, q.c_str()); } TreeView_DeleteAllItems(tree); ListView_DeleteAllItems(lst); items.clear();
    if (open_ && A.dos) {
        int d = here(); selNode = 0; HTREEITEM r = addNode(TVI_ROOT, wide(A.label()) + L":", A.root); fillTree(r, A.root, d, 0); TreeView_SelectItem(tree, selNode ? selNode : r);
        items = A.list(d); for (size_t i = 0; i < items.size(); i++) classify(items[i]); std::sort(items.begin(), items.end(), lessEntry);
        for (size_t i = 0; i < items.size(); i++) {
            Entry &e = items[i]; WS n = wide(e.name); LVITEMW v = {}; v.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_STATE; v.iItem = i; v.pszText = (wchar_t *)n.c_str(); v.iImage = iconOf(e); v.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
            if (sel) for (size_t k = 0; k < sel->size(); k++) if (A.sameName((*sel)[k], e.name)) v.state = LVIS_SELECTED | (k ? 0 : LVIS_FOCUSED);
            SendMessage(lst, LVM_INSERTITEMW, 0, (LPARAM)&v);
            WS c[5] = { e.isFile() ? num(e.size) : L"", protStr(e.prot), wide(kinds[e.block].second), dateStr(e.date), wide(e.comment) };
            for (int k = 0; k < 5; k++) { LVITEMW s = {}; s.iSubItem = k + 1; s.pszText = (wchar_t *)c[k].c_str(); SendMessage(lst, LVM_SETITEMTEXTW, i, (LPARAM)&s); }
        }
        int f = ListView_GetNextItem(lst, -1, LVNI_SELECTED); if (f >= 0) ListView_EnsureVisible(lst, f, FALSE);
    }
    SendMessage(tree, WM_SETREDRAW, 1, 0); SendMessage(lst, WM_SETREDRAW, 1, 0); InvalidateRect(tree, 0, TRUE); InvalidateRect(lst, 0, TRUE); filling = false; status();
    static const int need[] = { M_SAVE, M_TEST, M_ADD, M_MKDIR }; for (int i = 0; i < 4; i++) SendMessage(tool, TB_ENABLEBUTTON, need[i], open_ && !A.isArchive() && (i < 2 || A.dos)); EnableWindow(bup, open_ && !cwd.empty()); EnableWindow(epath, open_ && A.dos); EnableWindow(efind, open_ && A.dos);
}
// ---------------------------------------------------------------- changes, with undo
struct Change {                                 // take a snapshot; keep() makes it an undo step, otherwise everything is put back
    Snap s; bool kept; Change() : kept(false) { s.img = A.img; s.cwd = cwd; }
    void keep(const std::vector<std::string> *sel = 0) { kept = true; if (A.img == s.img) { refresh(sel); return; } undo_.push_back(s); if (undo_.size() > 40) undo_.erase(undo_.begin()); redo_.clear(); dirty = true; A.rescan(); refresh(sel); }
    ~Change() { if (!kept) { A.img = s.img; A.rescan(); } }
};
static void step(std::vector<Snap> &from, std::vector<Snap> &to) { if (from.empty()) { MessageBeep(0); return; } Snap s = { A.img, cwd }; to.push_back(s); A.img = from.back().img; cwd = from.back().cwd; from.pop_back(); dirty = true; A.rescan(); refresh(); }
static bool ready() {                           // may files be changed? Offers the repair if that is what is missing
    if (!open_) return false;
    if (!A.dos) { say(wnd, L"This disk has no AmigaDOS file system, so there are no files to work with.\n\nDisk > Edit sectors lets you change its raw contents.", MB_ICONWARNING); return false; }
    if (A.readOnlyWhy()) { say(wnd, wide(A.readOnlyWhy()), MB_ICONWARNING); return false; }
    if (A.bmOk) return true;
    if (say(wnd, L"This disk's free-block map is damaged or not validated. It has to be rebuilt before files can be changed.\n\nIf this is a game disk that keeps hidden data outside its files, that data would then count as free space and could be overwritten.\n\nRebuild the map now?", MB_ICONWARNING | MB_YESNO) != IDYES) return false;
    Change c; if (!A.rebuildMap()) { oops(); return false; } c.keep(); return true;
}
// ---------------------------------------------------------------- open / save
static bool gunzip(const Bytes &d, Bytes &o) {
    z_stream z = {}; if (inflateInit2(&z, 31) != Z_OK) return false; o.resize(4 << 20); z.next_in = (Bytef *)&d[0]; z.avail_in = d.size(); z.next_out = &o[0]; z.avail_out = o.size();
    int r = inflate(&z, Z_FINISH); o.resize(z.total_out); inflateEnd(&z); return r == Z_STREAM_END;
}
static bool saveTo(const WS &p) {
    Bytes o = A.img; bool z = ext(p) == L".adz" || ext(p) == L".gz";
    if (z) { z_stream s = {}; deflateInit2(&s, 9, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY); o.resize(deflateBound(&s, A.img.size()) + 64); s.next_in = &A.img[0]; s.avail_in = A.img.size(); s.next_out = &o[0]; s.avail_out = o.size(); deflate(&s, Z_FINISH); o.resize(s.total_out); deflateEnd(&s); }
    if (bak && exists(p) && !exists(p + L".bak") && !CopyFileW(p.c_str(), (p + L".bak").c_str(), TRUE)) { if (say(wnd, L"The backup copy (.bak) could not be written.\n\nSave without a backup?", MB_ICONWARNING | MB_YESNO) != IDYES) return false; }
    DWORD at = GetFileAttributesW(p.c_str()); WS t = p + L".tmp~";      // write beside it, then swap, so a failure never leaves half a disk
    if ((at != INVALID_FILE_ATTRIBUTES && at & FILE_ATTRIBUTE_READONLY) || !dump(t, o) || !MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(t.c_str()); say(wnd, L"Could not save:\n" + p + L"\n\nThe file may be read-only, or open in another program such as an emulator. Try Save As.", MB_ICONERROR); return false; }
    file = p; gz = z; dirty = false; refresh(); return true;
}
static const wchar_t *filt = L"Amiga disk images (*.adf;*.adz)\0*.adf;*.adz\0All files\0*.*\0", *ofilt = L"Amiga disks and archives\0*.adf;*.adz;*.dms;*.lha;*.lzh;*.gz\0All files\0*.*\0";
static bool saveAs() {
    wchar_t t[2048] = L""; if (file.empty()) wcsncpy(t, suggest.empty() ? (winName(A.label().empty() ? "Disk" : A.label()) + L".adf").c_str() : suggest.c_str(), 2000); else wcsncpy(t, file.c_str(), 2047);
    OPENFILENAMEW o = { sizeof o }; o.hwndOwner = wnd; o.lpstrFilter = filt; o.lpstrFile = t; o.nMaxFile = 2048; o.lpstrDefExt = L"adf"; o.Flags = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; return GetSaveFileNameW(&o) && saveTo(t);
}
static bool save() { return file.empty() ? saveAs() : saveTo(file); }
static bool floppyChanges();
static bool mayClose() { if (!open_ || !dirty) return true;
    if (haveFloppy && file.empty() && !Greaseweazle::changed(onFloppy.img, A.img).empty()) { int q = say(wnd, L"This disk has changes that are not on the floppy yet.\n\nWrite them to the floppy now?\n\nYes: write the changes to the floppy\nNo: forget the changes\nCancel: go back, for example to save it as an ADF", MB_ICONQUESTION | MB_YESNOCANCEL); return q == IDNO || (q == IDYES && floppyChanges()); }
    int r = say(wnd, L"Save the changes to " + (file.empty() ? suggest.empty() ? WS(L"the new disk") : suggest : base(file)) + L"?", MB_ICONQUESTION | MB_YESNOCANCEL); return r == IDNO || (r == IDYES && save()); }
static WS stem(const WS &p) { WS b = base(p); size_t i = b.rfind(L'.'); return i == WS::npos || !i ? b : b.substr(0, i); }
// path is empty for a disk or archive that came out of another one; it then has to be saved under a new name
static void openData(Bytes &d, const WS &name, const WS &path) {
    Bytes u; Adf n; std::string e; bool z = d.size() > 2 && d[0] == 0x1f && d[1] == 0x8b, dms = false;
    if (z) { if (!gunzip(d, u)) { say(wnd, L"This compressed file is damaged, or is not a disk image.", MB_ICONERROR); return; } d.swap(u); }
    if (isLha(d)) { if (!lhaToVolume(d, winNameA(stem(name)), n, e)) { say(wnd, base(name) + L"\n\n" + wide(e), MB_ICONERROR); return; } if (!e.empty()) say(wnd, wide(e), MB_ICONWARNING); }
    else { if (isDms(d)) { if (!dmsToAdf(d, u, e)) { say(wnd, base(name) + L"\n\n" + wide(e), MB_ICONERROR); return; } d.swap(u); dms = true; } if (!n.load(d)) { say(wnd, base(name) + L"\n\n" + wide(n.err), MB_ICONERROR); return; } }
    haveFloppy = false; A = n; file = dms ? L"" : path; suggest = file.empty() ? stem(name) + (A.isArchive() ? L".lha" : L".adf") : L""; gz = z; open_ = true; dirty = false; cwd.clear(); undo_.clear(); redo_.clear(); refresh(); SetFocus(lst);
}
static void openFile(const WS &p) { Bytes d; if (!mayClose()) return; if (!slurp(p, d, 0, 256 << 20)) { say(wnd, L"Could not read:\n" + p, MB_ICONERROR); return; } openData(d, p, p); }
static INT_PTR CALLBACK newProc(HWND w, UINT m, WPARAM a, LPARAM) {
    if (m == WM_INITDIALOG) { SendDlgItemMessage(w, IDC_EDIT, EM_SETLIMITTEXT, 30, 0); SetDlgItemTextW(w, IDC_EDIT, L"Empty"); CheckDlgButton(w, IDC_OFS, 1); CheckDlgButton(w, IDC_DD, 1); CheckDlgButton(w, IDC_BOOT, 1); SendDlgItemMessage(w, IDC_EDIT, EM_SETSEL, 0, -1); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDCANCEL) { EndDialog(w, 0); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDOK) {
        wchar_t t[64]; std::string n, why; GetDlgItemTextW(w, IDC_EDIT, t, 64); narrow(t, n); if (!Adf::goodName(n, why)) { say(w, wide(why), MB_ICONWARNING); return TRUE; }
        int fs = (IsDlgButtonChecked(w, IDC_FFS) ? 1 : 0) + (IsDlgButtonChecked(w, IDC_INTL) ? 2 : 0); A.load(Adf::format(n, fs, IsDlgButtonChecked(w, IDC_HD), IsDlgButtonChecked(w, IDC_BOOT), now())); EndDialog(w, 1); return TRUE; }
    return FALSE;
}
// ---------------------------------------------------------------- disk -> Windows
struct Meta { WS rel; u32 prot; AmiDate d; std::string c; };
static bool extractOne(const Entry &e, const WS &dir, const WS &rel, std::vector<Meta> *mt, WS &prob, int depth = 0) {
    WS n = winName(e.name), p = dir + L"\\" + n, r = rel.empty() ? n : rel + L"\\" + n; FILETIME f; bool fd = goodDate(e.date); if (fd) f = toFt(e.date);
    if (mt) { Meta m = { r, e.prot, e.date, e.comment }; mt->push_back(m); }
    if (e.isDir()) {
        if (!CreateDirectoryW(p.c_str(), 0) && !isDirW(p)) { say(wnd, L"Could not create the folder:\n" + p, MB_ICONERROR); return false; }
        std::vector<Entry> v = A.list(e.block); if (depth < 60) for (size_t i = 0; i < v.size(); i++) if (!extractOne(v[i], p, r, mt, prob, depth + 1)) return false; return true;
    }
    if (e.sec == 3 || e.sec == 4) { prob += L"\n" + r + L": link, skipped"; return true; }
    Bytes d; if (!A.read(e, d)) prob += L"\n" + r + L": damaged on the disk, only " + num(d.size()) + L" bytes copied";
    if (!dump(p, d, fd ? &f : 0)) { say(wnd, L"Could not write:\n" + p, MB_ICONERROR); return false; } return true;
}
static void problems(const WS &p, const wchar_t *head) { if (p.empty()) return; WS t = p; if (t.size() > 1200) t = t.substr(0, 1200) + L"\n..."; say(wnd, WS(head) + L"\n" + t, MB_ICONWARNING); }
static void extract(bool all) {
    if (!open_ || !A.dos) return; std::vector<Entry> v; if (all) v = A.list(A.root); else { std::vector<int> s = selection(); for (size_t i = 0; i < s.size(); i++) v.push_back(items[s[i]]); if (v.empty()) v = items; } if (v.empty()) return;
    BROWSEINFOW b = {}; b.hwndOwner = wnd; WS cap = all ? L"Copy everything on the disk to:" : L"Copy " + num(v.size()) + (v.size() == 1 ? L" item to:" : L" items to:"); b.lpszTitle = cap.c_str(); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    LPITEMIDLIST id = SHBrowseForFolderW(&b); if (!id) return; wchar_t t[MAX_PATH]; bool k = SHGetPathFromIDListW(id, t); CoTaskMemFree(id); if (!k) return; WS d = t; while (!d.empty() && d[d.size() - 1] == '\\') d.erase(d.size() - 1);
    int c = 0; for (size_t i = 0; i < v.size(); i++) c += exists(d + L"\\" + winName(v[i].name));
    if (c && say(wnd, num(c) + L" of these already exist in that folder.\n\nReplace them?", MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return;
    WS prob; for (size_t i = 0; i < v.size(); i++) if (!extractOne(v[i], d, L"", 0, prob)) break; problems(prob, L"Copied, with these exceptions:");
}
// For drag and clipboard: real files in our temp folder, plus a list of Amiga attributes that another ADF Manager window can pick up.
static bool toTemp(std::vector<WS> &paths, const std::vector<Entry> &s) {
    if (s.empty()) return false; wchar_t t[32]; swprintf(t, 32, L"\\%d", ++tempNo); CreateDirectoryW(tempRoot.c_str(), 0); WS d = tempRoot + t, f = d + L"\\f"; CreateDirectoryW(d.c_str(), 0); if (!CreateDirectoryW(f.c_str(), 0)) { say(wnd, L"The temporary folder could not be used.", MB_ICONERROR); return false; }
    std::vector<Meta> m; WS prob; for (size_t i = 0; i < s.size(); i++) { if (!extractOne(s[i], f, L"", &m, prob)) return false; WS p = f + L"\\" + winName(s[i].name); if (exists(p)) paths.push_back(p); }
    WS x; for (size_t i = 0; i < m.size(); i++) { wchar_t n[80]; swprintf(n, 80, L"\t%u\t%d\t%d\t%d\t", m[i].prot, m[i].d.days, m[i].d.mins, m[i].d.ticks); x += m[i].rel + n + wide(m[i].c) + L"\n"; }
    dump(d + L"\\meta", Bytes((u8 *)x.data(), (u8 *)(x.data() + x.size()))); problems(prob, L"Some items could not be copied completely:"); return !paths.empty();
}
static std::vector<Entry> picked() { std::vector<int> s = selection(); std::vector<Entry> v; for (size_t i = 0; i < s.size(); i++) v.push_back(items[s[i]]); return v; }
static HGLOBAL hdrop(const std::vector<WS> &v) {
    size_t n = 1; for (size_t i = 0; i < v.size(); i++) n += v[i].size() + 1; HGLOBAL g = GlobalAlloc(GHND, sizeof(DROPFILES) + n * 2); DROPFILES *d = (DROPFILES *)GlobalLock(g); d->pFiles = sizeof *d; d->fWide = TRUE; wchar_t *p = (wchar_t *)(d + 1);
    for (size_t i = 0; i < v.size(); i++) { memcpy(p, v[i].c_str(), v[i].size() * 2 + 2); p += v[i].size() + 1; } GlobalUnlock(g); return g;
}
static std::vector<WS> dropped(HDROP h) { std::vector<WS> v; int n = DragQueryFileW(h, -1, 0, 0); for (int i = 0; i < n; i++) { WS s(DragQueryFileW(h, i, 0, 0) + 1, 0); DragQueryFileW(h, i, &s[0], s.size()); s.resize(s.size() - 1); v.push_back(s); } return v; }
static void copyClip() { std::vector<WS> p; if (!toTemp(p, picked()) || !OpenClipboard(wnd)) return; EmptyClipboard(); SetClipboardData(CF_HDROP, hdrop(p)); HGLOBAL g = GlobalAlloc(GHND, 4); *(DWORD *)GlobalLock(g) = DROPEFFECT_COPY; GlobalUnlock(g); SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"), g); CloseClipboard(); }
static bool content(const Entry &e, Bytes &d, bool &un, std::string &packer);
// ---------------------------------------------------------------- pictures to IFF
static int picMode; static IffOptions picOpt = { 1, 4, 0, true };                       // when adding PNG, JPEG...: 0 ask, 1 always, 2 never
static void savePicOpt() { putSet(L"Picture", num(picMode) + L"," + num(picOpt.size) + L"," + num(picOpt.colors) + L"," + num(picOpt.fit) + L"," + (picOpt.dither ? L"1" : L"0")); }
static void readPicOpt() { int m, s, c, f, d; if (swscanf(getSet(L"Picture").c_str(), L"%d,%d,%d,%d,%d", &m, &s, &c, &f, &d) != 5) return; if (m < 0 || m > 2 || s < 0 || s >= iffSizeCount || c < 0 || c >= iffColorCount || f < 0 || f > 2) return; picMode = m; picOpt.size = s; picOpt.colors = c; picOpt.fit = f; picOpt.dither = d != 0; }
static std::string iffName(std::string n) { size_t dot = n.rfind('.'); if (dot != std::string::npos && dot && n.size() - dot <= 5) n.resize(dot); if (n.size() > 26) n.resize(26); return n + ".iff"; }
static void toIff() {                           // a picture on the disk: the IFF is added next to it
    if (!ready()) return; std::vector<int> s = selection(); if (s.size() != 1 || !items[s[0]].isFile()) return; Entry e = items[s[0]], q; Bytes d, o; bool un; std::string pk, x; Picture p; if (!content(e, d, un, pk)) { oops(); return; } if (!anyPicture(d, e.name, p, x)) { say(wnd, wide(x), MB_ICONWARNING); return; }
    IffAsk a = { false, false, false, false }; if (iffDialog(wnd, wide(e.name), p, a, picOpt, o) != IDYES || o.empty()) return; savePicOpt(); int dir = A.parent(e.block); std::string n = iffName(e.name); bool has = A.find(dir, n, q);
    if (has && (!q.isFile() || say(wnd, L"\"" + wide(n) + L"\" is already on the disk.\n\nReplace it?", MB_ICONQUESTION | MB_OKCANCEL) != IDOK)) return; Change c; if (!A.write(dir, n, o, now(), has ? q.prot & ~16u : 0, has ? q.comment : "", now())) { oops(); return; } std::vector<std::string> v(1, n); c.keep(&v);
}
static bool picExt(const WS &w) { WS l = w; for (size_t i = 0; i < l.size(); i++) l[i] = towlower(l[i]); static const wchar_t *x[] = { L".png", L".jpg", L".jpeg", L".gif", L".bmp" }; for (int i = 0; i < 5; i++) { size_t n = wcslen(x[i]); if (l.size() > n && !l.compare(l.size() - n, n, x[i])) return true; } return false; }
// ---------------------------------------------------------------- crunching programs
static int crMode;                              // when adding programs: 0 ask, 1 always, 2 never
static WS crName; static bool crMany;
static INT_PTR CALLBACK crProc(HWND w, UINT m, WPARAM a, LPARAM) {
    if (m == WM_INITDIALOG) { SetDlgItemTextW(w, IDC_TEXT, (L"\"" + crName + L"\" is an Amiga program." + (crMany ? L"\n\nCrunch the programs you are adding?" : L"\n\nCrunch it?") + L" They take less room on the disk and unpack themselves when started, so they are used as before.").c_str()); if (!crMany) SetDlgItemTextW(w, IDC_TEXT, (L"\"" + crName + L"\" is an Amiga program.\n\nCrunch it? It takes less room on the disk and unpacks itself when started, so it is used as before.").c_str()); return TRUE; }
    if (m == WM_COMMAND && (LOWORD(a) == IDYES || LOWORD(a) == IDNO || LOWORD(a) == IDCANCEL)) { if (LOWORD(a) != IDCANCEL && IsDlgButtonChecked(w, IDC_BIT0)) { crMode = LOWORD(a) == IDYES ? 1 : 2; putSet(L"Crunch", num(crMode)); } EndDialog(w, LOWORD(a)); return TRUE; } return FALSE;
}
static bool crTick(int pc) { part(0, L"Crunching " + crName + L"... " + num(pc) + L"%"); UpdateWindow(stat); return true; }
static bool sysDrawer(std::string s) { for (size_t i = 0; i < s.size(); i++) s[i] = tolower((u8)s[i]); static const char *x[] = { "devs", "libs", "l", "fonts", "classes", "monitors", "datatypes", "dosdrivers", "printers", "keymaps", "networks" }; for (size_t i = 0; i < sizeof x / sizeof *x; i++) if (s == x[i]) return true; return false; }
static bool inSystem(int dir) { Entry e; for (int k = 0; dir && dir != A.root && k < 60; k++) { if (!A.entry(dir, e)) break; if (sysDrawer(e.name)) return true; dir = A.parent(dir); } return false; }
static bool worthIt(const Bytes &d, const Bytes &o) { return A.blocksFor(o.size()) < A.blocksFor(d.size()); }
struct Wait { HCURSOR o; Wait() { o = SetCursor(LoadCursor(0, IDC_WAIT)); } ~Wait() { SetCursor(o); } };
static WS crReport(int n, long long a, long long b) { return L"Crunched " + (n == 1 ? WS(L"1 program") : num(n) + L" programs") + L": " + num(a) + L" bytes became " + num(b) + L" (" + num(b * 100 / std::max(a, 1LL)) + L"%)."; }
static void crunchSel() {
    if (!ready()) return; std::vector<int> s = selection(); std::vector<Entry> v; for (size_t i = 0; i < s.size(); i++) if (items[s[i]].isFile()) v.push_back(items[s[i]]); if (v.empty()) return;
    Change c; int n = 0; long long a = 0, b = 0; WS skip; std::vector<std::string> sel; { Wait hold; for (size_t i = 0; i < v.size(); i++) {
        Bytes d, o; std::string why; int dir = A.parent(v[i].block); if (!A.read(v[i], d)) { oops(); return; } bool ok = crunchable(d, v[i].name, why); if (ok && inSystem(dir)) { ok = false; why = "it is in a system drawer (Devs, Libs, L, Fonts...)"; } if (ok && v[i].prot & 32) { ok = false; why = "it is marked pure, so it may be kept resident in memory"; }
        if (ok) { crName = wide(v[i].name); if (!crunchProgram(d, o, why, crTick)) ok = false; else if (!worthIt(d, o)) { ok = false; why = "crunching would not save any room"; } } if (!ok) { skip += L"\n" + wide(v[i].name) + L": " + wide(why); continue; }
        if (!A.write(dir, v[i].name, o, v[i].date, v[i].prot & ~16u, v[i].comment, now())) { oops(); return; } n++; a += d.size(); b += o.size(); sel.push_back(v[i].name); } }
    if (n) c.keep(&sel); else refresh(); WS t = n ? crReport(n, a, b) + L"\n\nTry it before you rely on it. Undo (Ctrl+Z) brings the original back." : WS(L"Nothing was crunched."); if (skip.size() > 1200) skip = skip.substr(0, 1200) + L"\n..."; if (!skip.empty()) t += L"\n\nLeft alone:" + skip; say(wnd, t, n ? MB_ICONINFORMATION : MB_ICONWARNING);
}
// ---------------------------------------------------------------- Windows -> disk
struct Import { std::map<WS, Meta> meta; WS prob; int replace; std::vector<std::string> made; int count; int crunch, crunched; long long was, is; bool many, asked; int pic; };
static void loadMeta(const WS &p, Import &im, WS &root) {
    root = L""; size_t i = p.find(L"\\ADFManager_"); if (i == WS::npos) return; i = p.find(L"\\f\\", i); if (i == WS::npos) return; root = p.substr(0, i + 3); Bytes d; if (!im.meta.empty() || !slurp(p.substr(0, i) + L"\\meta", d)) return;
    WS x((wchar_t *)d.data(), d.size() / 2); for (size_t a = 0, e; (e = x.find(L'\n', a)) != WS::npos; a = e + 1) { WS l = x.substr(a, e - a), f[6]; size_t q = 0; for (int k = 0; k < 6; k++) { size_t z = k < 5 ? l.find(L'\t', q) : WS::npos; f[k] = l.substr(q, z == WS::npos ? z : z - q); if (z == WS::npos) break; q = z + 1; }
        Meta m; m.rel = f[0]; m.prot = wcstoul(f[1].c_str(), 0, 10); m.d.days = _wtoi(f[2].c_str()); m.d.mins = _wtoi(f[3].c_str()); m.d.ticks = _wtoi(f[4].c_str()); narrow(f[5], m.c); im.meta[f[0]] = m; }
}
static std::string fitName(const WS &w, WS &prob) {
    std::string n; bool same = amiName(w, n); std::string o = n;
    if (n.size() > 30) { size_t dot = n.rfind('.'); std::string x = dot != std::string::npos && n.size() - dot <= 8 ? n.substr(dot) : ""; n = n.substr(0, 30 - x.size()) + x; }
    if (!same || n != o) prob += L"\n" + w + L"  ->  " + wide(n); return n;
}
static bool tally(const WS &p, long long &blocks, int depth = 0) {   // how much room is needed; stops early when it can never fit
    if (blocks > A.nb || depth > 60) return false;
    if (!isDirW(p)) { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) { long long z = A.blocksFor((unsigned long long)a.nFileSizeHigh << 32 | a.nFileSizeLow); blocks += picMode != 2 && picExt(p) ? std::min(z, 60LL) : z; } return blocks <= A.nb; }
    blocks++; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &f); bool k = true; if (h == INVALID_HANDLE_VALUE) return true;
    do { WS n = f.cFileName; if (n != L"." && n != L".." && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) k = tally(p + L"\\" + n, blocks, depth + 1); } while (k && FindNextFileW(h, &f)); FindClose(h); return k;
}
static bool importOne(const WS &p, int dir, const WS &root, Import &im, bool top) {
    WS w = base(p); { WS l = w; for (size_t i = 0; i < l.size(); i++) l[i] = towlower(l[i]); if (!top && (l == L"thumbs.db" || l == L"desktop.ini" || l == L"_uaefsdb.___")) return true; }
    Bytes pre; bool ready2 = false; FILETIME pf = {}; WS pw = w;
    if (im.pic != 2 && root.empty() && picExt(w) && !isDirW(p) && slurp(p, pre, &pf)) {        // a Windows picture: offer an IFF instead
        ready2 = true; Picture src; if (windowsPicture(pre) && loadWindowsPicture(pre, src)) { Bytes o; int r = IDYES; std::string x;
            if (im.pic == 1) { Wait hold; if (!makeIff(src, picOpt, o, x)) r = IDNO; } else { IffAsk q = { true, im.many, false, false }; r = iffDialog(wnd, w, src, q, picOpt, o); if (r == IDCANCEL) { A.err = ""; return false; } if (r == IDYES) savePicOpt(); if (q.always) { picMode = r == IDYES ? 1 : 2; savePicOpt(); } if (q.always || q.all) im.pic = r == IDYES ? 1 : 2; }
            if (r == IDYES && !o.empty()) { pre.swap(o); size_t dot = w.rfind(L'.'); pw = w.substr(0, dot); if (pw.size() > 26) pw.resize(26); pw += L".iff"; } } }
    std::string n = fitName(pw, im.prob); Entry e; bool has = A.find(dir, n, e), isd = isDirW(p); Meta *m = 0; if (!root.empty() && p.size() > root.size()) { std::map<WS, Meta>::iterator i = im.meta.find(p.substr(root.size())); if (i != im.meta.end()) m = &i->second; }
    if (has && std::find(im.made.begin(), im.made.end(), n + "\1" + std::to_string(dir)) != im.made.end()) {  // two long names that shorten to the same one
        for (int k = 1; has && k < 100; k++) { std::string s = "~" + std::to_string(k), t = n; size_t dot = t.rfind('.'); if (dot == std::string::npos || !dot) dot = t.size(); std::string x = t.substr(dot); t = t.substr(0, std::min(dot, 30 - x.size() - s.size())) + s + x; has = A.find(dir, t, e); if (!has) { im.prob += L" (as " + wide(t) + L")"; n = t; } }
    }
    if (isd) {
        int b = e.block; if (has && !e.isDir()) { A.err = "\"" + n + "\" already exists as a file, so a drawer with that name cannot be made."; return false; }
        if (!has && !A.mkdir(dir, n, now(), &b)) return false; im.made.push_back(n + "\1" + std::to_string(dir)); im.count++;
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &f); bool k = true;
        if (h != INVALID_HANDLE_VALUE) { do { WS c = f.cFileName; if (c != L"." && c != L".." && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) k = importOne(p + L"\\" + c, b, root, im, false); } while (k && FindNextFileW(h, &f)); FindClose(h); }
        if (k && m) k = A.setInfo(b, m->prot, m->c, &m->d); return k;
    }
    if (has && !e.isFile()) { A.err = "\"" + n + "\" already exists as a drawer or link, so a file with that name cannot be made."; return false; }
    if (has) { if (im.replace < 0) { int r = say(wnd, L"\"" + wide(n) + L"\" is already on the disk.\n\nReplace files that already exist?\n\nYes: replace them\nNo: keep the ones on the disk and add only the others", MB_ICONQUESTION | MB_YESNOCANCEL); if (r == IDCANCEL) { A.err = ""; return false; } im.replace = r == IDYES; } if (!im.replace) return true; }
    Bytes d; FILETIME f = {}; if (ready2) { d.swap(pre); f = pf; } else if (!slurp(p, d, &f)) { std::string s; narrow(p, s); A.err = "Could not read from Windows:\n" + s; return false; }
    u32 pr = m ? m->prot : has ? e.prot & ~16u : 0; std::string why;
    if (!m && im.crunch != 2 && !(pr & 32) && crunchable(d, n, why) && !inSystem(dir)) {   // programs from Windows; copies from another disk stay as they are
        Bytes o; bool did = false; crName = wide(n); if (im.crunch == 1) { Wait hold; did = crunchProgram(d, o, why, crTick) && worthIt(d, o); }
        else { { Wait hold; did = crunchProgram(d, o, why, crTick) && worthIt(d, o); } if (did) { part(0, L""); crMany = im.many; int r = DialogBoxW(inst, MAKEINTRESOURCEW(IDD_CRUNCH), wnd, crProc); im.asked = true; if (r == IDCANCEL) { A.err = ""; return false; } im.crunch = r == IDYES ? 1 : 2; did = r == IDYES; } }
        if (did) { im.crunched++; im.was += d.size(); im.is += o.size(); d.swap(o); }
    }
    std::string c = m ? m->c : has ? e.comment : ""; if (!A.write(dir, n, d, m ? m->d : fromFt(f), pr, c, now())) return false;
    im.made.push_back(n + "\1" + std::to_string(dir)); im.count++; return true;
}
static void import(const std::vector<WS> &v, int dir) {
    if (v.empty() || !ready()) return; long long b = 0; bool fit = true; for (size_t i = 0; i < v.size() && fit; i++) fit = tally(v[i], b);
    if (!fit) { say(wnd, L"That is more than a whole disk can hold (" + num((long long)A.nb * A.dataPer() / 1024) + L" KB). Nothing was added.", MB_ICONWARNING); return; }
    Change c; Import im; im.replace = -1; im.count = 0; im.crunch = crMode; im.crunched = 0; im.was = im.is = 0; im.asked = false; im.pic = picMode; im.many = v.size() > 1 || isDirW(v[0]); std::vector<std::string> sel; int fr = A.freeBlocks();
    for (size_t i = 0; i < v.size(); i++) {
        WS root; loadMeta(v[i], im, root); size_t k = im.made.size();
        if (!importOne(v[i], dir, root, im, true)) { part(0, L""); if (!A.err.empty()) say(wnd, wide(A.err) + (A.err.find("enough free") != std::string::npos ? L"\n\nNeeded: about " + num(b * A.dataPer() / 1024) + L" KB. Free: " + num((long long)fr * A.dataPer() / 1024) + L" KB." : L"") + L"\n\nNothing was added.", MB_ICONWARNING); return; }
        for (; k < im.made.size(); k++) { size_t z = im.made[k].find('\1'); if (atoi(im.made[k].c_str() + z + 1) == dir) sel.push_back(im.made[k].substr(0, z)); }
    }
    c.keep(&sel); if (im.crunched) { WS r = crReport(im.crunched, im.was, im.is); part(0, r); if (im.asked) say(wnd, r + L"\n\nThe files in Windows were not changed. Keep them: a crunched program cannot be turned back."); } problems(im.prob, L"Some names do not fit AmigaDOS rules and were changed:");
}
static void addFiles() {
    if (!ready()) return; std::vector<wchar_t> t(65536); OPENFILENAMEW o = { sizeof o }; o.hwndOwner = wnd; o.lpstrFilter = L"All files\0*.*\0"; o.lpstrFile = &t[0]; o.nMaxFile = t.size(); o.lpstrTitle = L"Add files to the disk"; o.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&o)) { if (CommDlgExtendedError()) say(wnd, L"Too many files at once. Drag them in from Explorer instead.", MB_ICONWARNING); return; }
    std::vector<WS> v; WS d = &t[0]; wchar_t *p = &t[0] + d.size() + 1; if (!*p) v.push_back(d); else for (; *p; p += wcslen(p) + 1) v.push_back(d + (d[d.size() - 1] == '\\' ? L"" : L"\\") + p); import(v, here());
}
static void addFolder() {
    if (!ready()) return; BROWSEINFOW b = {}; b.hwndOwner = wnd; b.lpszTitle = L"Choose a folder to add to the disk:"; b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON; LPITEMIDLIST id = SHBrowseForFolderW(&b); if (!id) return; wchar_t t[MAX_PATH]; bool k = SHGetPathFromIDListW(id, t); CoTaskMemFree(id);
    if (k && base(t).empty()) { say(wnd, L"Choose a folder, not a whole drive.", MB_ICONWARNING); return; } if (k) import(std::vector<WS>(1, t), here());
}
static bool unpackArchive(const Bytes &d, int dir) {   // the archive's files go onto the open disk, attributes included
    if (!ready()) return false; Adf v; std::string e; if (!lhaToVolume(d, "x", v, e)) { say(wnd, wide(e), MB_ICONERROR); return false; } if (!e.empty()) say(wnd, wide(e), MB_ICONWARNING);
    std::vector<WS> p; std::swap(A, v); bool k = toTemp(p, A.list(A.root)); std::swap(A, v); if (k) import(p, dir); return k;
}
static void take(const std::vector<WS> &v, int dir) {   // files dropped or pasted: a lone disk image is opened, anything else goes on the disk
    if (v.size() == 1 && !isDirW(v[0]) && (ext(v[0]) == L".adf" || ext(v[0]) == L".adz" || ext(v[0]) == L".dms")) { openFile(v[0]); return; }
    if (v.size() == 1 && !isDirW(v[0]) && (ext(v[0]) == L".lha" || ext(v[0]) == L".lzh")) { if (!open_ || A.isArchive() || !A.dos) { openFile(v[0]); return; } int q = say(wnd, L"Unpack \"" + base(v[0]) + L"\" onto this disk?\n\nYes: put the files inside it on the disk\nNo: put the archive itself on the disk", MB_ICONQUESTION | MB_YESNOCANCEL); if (q == IDCANCEL) return; if (q == IDYES) { Bytes d; if (!slurp(v[0], d)) say(wnd, L"Could not read that file.", MB_ICONERROR); else unpackArchive(d, dir); return; } }
    if (!open_) { say(wnd, L"Open an ADF or make a new disk first, then drop files onto it."); return; } import(v, dir);
}
static void paste() { if (!open_ || !OpenClipboard(wnd)) return; HANDLE h = GetClipboardData(CF_HDROP); std::vector<WS> v; if (h) v = dropped((HDROP)h); CloseClipboard(); if (v.empty()) { say(wnd, L"There are no files on the clipboard. Copy some in Explorer first."); return; } import(v, here()); }
// ---------------------------------------------------------------- drag and drop
struct DataObj : IDataObject {
    LONG n; std::vector<WS> f; CLIPFORMAT pref; DataObj(const std::vector<WS> &v) : n(1), f(v) { pref = RegisterClipboardFormatW(L"Preferred DropEffect"); } virtual ~DataObj() {}
    STDMETHODIMP QueryInterface(REFIID r, void **p) { if (r == IID_IUnknown || r == IID_IDataObject) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return ++n; } STDMETHODIMP_(ULONG) Release() { ULONG k = --n; if (!k) delete this; return k; }
    STDMETHODIMP QueryGetData(FORMATETC *q) { return (q->cfFormat == CF_HDROP || q->cfFormat == pref) && q->tymed & TYMED_HGLOBAL ? S_OK : DV_E_FORMATETC; }
    STDMETHODIMP GetData(FORMATETC *q, STGMEDIUM *m) { if (QueryGetData(q) != S_OK) return DV_E_FORMATETC; m->tymed = TYMED_HGLOBAL; m->pUnkForRelease = 0; if (q->cfFormat == CF_HDROP) m->hGlobal = hdrop(f); else { m->hGlobal = GlobalAlloc(GHND, 4); *(DWORD *)GlobalLock(m->hGlobal) = DROPEFFECT_COPY; GlobalUnlock(m->hGlobal); } return S_OK; }
    STDMETHODIMP EnumFormatEtc(DWORD d, IEnumFORMATETC **e) { if (d != DATADIR_GET) return E_NOTIMPL; FORMATETC k[2] = { { CF_HDROP, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }, { pref, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL } }; return SHCreateStdEnumFmtEtc(2, k, e); }
    STDMETHODIMP GetDataHere(FORMATETC *, STGMEDIUM *) { return E_NOTIMPL; } STDMETHODIMP GetCanonicalFormatEtc(FORMATETC *, FORMATETC *o) { o->ptd = 0; return E_NOTIMPL; } STDMETHODIMP SetData(FORMATETC *, STGMEDIUM *, BOOL) { return E_NOTIMPL; }
    STDMETHODIMP DAdvise(FORMATETC *, DWORD, IAdviseSink *, DWORD *) { return OLE_E_ADVISENOTSUPPORTED; } STDMETHODIMP DUnadvise(DWORD) { return OLE_E_ADVISENOTSUPPORTED; } STDMETHODIMP EnumDAdvise(IEnumSTATDATA **) { return OLE_E_ADVISENOTSUPPORTED; }
};
struct DropSrc : IDropSource {
    LONG n; DropSrc() : n(1) {} virtual ~DropSrc() {}
    STDMETHODIMP QueryInterface(REFIID r, void **p) { if (r == IID_IUnknown || r == IID_IDropSource) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return ++n; } STDMETHODIMP_(ULONG) Release() { ULONG k = --n; if (!k) delete this; return k; }
    STDMETHODIMP QueryContinueDrag(BOOL esc, DWORD k) { return esc ? DRAGDROP_S_CANCEL : k & (MK_LBUTTON | MK_RBUTTON) ? S_OK : DRAGDROP_S_DROP; } STDMETHODIMP GiveFeedback(DWORD) { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
static std::vector<int> dragBlocks;
static void moveHere(int dir) {
    if (!ready()) return; Change c; for (size_t i = 0; i < dragBlocks.size(); i++) if (!A.move(dragBlocks[i], dir, now())) { oops(); return; } c.keep();
}
struct DropTgt : IDropTarget {
    LONG n; bool ok; DropTgt() : n(1), ok(false) {} virtual ~DropTgt() {}
    STDMETHODIMP QueryInterface(REFIID r, void **p) { if (r == IID_IUnknown || r == IID_IDropTarget) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return ++n; } STDMETHODIMP_(ULONG) Release() { return --n; }
    void hi(int li, HTREEITEM ti) { static int last = -1; if (last != li) { if (last >= 0) ListView_SetItemState(lst, last, 0, LVIS_DROPHILITED); if (li >= 0) ListView_SetItemState(lst, li, LVIS_DROPHILITED, LVIS_DROPHILITED); last = li; } TreeView_SelectDropTarget(tree, ti); }
    int target(POINTL q, bool show) {           // the drawer under the mouse, or the current one
        POINT p = { q.x, q.y }; HWND w = WindowFromPoint(p); int li = -1, d = open_ && A.dos ? here() : 0; HTREEITEM ti = 0; if (!d) return 0;
        if (w == lst) { LVHITTESTINFO h = {}; h.pt = p; ScreenToClient(lst, &h.pt); int i = ListView_HitTest(lst, &h); if (i >= 0 && i < (int)items.size() && items[i].isDir() && h.flags & LVHT_ONITEM) { li = i; d = items[i].block; } }
        if (w == tree) { TVHITTESTINFO h = {}; h.pt = p; ScreenToClient(tree, &h.pt); ti = TreeView_HitTest(tree, &h); if (ti) { TVITEMW i = {}; i.mask = TVIF_PARAM; i.hItem = ti; SendMessage(tree, TVM_GETITEMW, 0, (LPARAM)&i); d = i.lParam; } }
        if (show) hi(li, ti); return d;
    }
    DWORD eff(POINTL p, DWORD al) { if (!ok || !IsWindowEnabled(wnd)) return DROPEFFECT_NONE; int d = target(p, true); if (dragging) return d && d != here() ? al & DROPEFFECT_MOVE : DROPEFFECT_NONE; return al & DROPEFFECT_COPY ? DROPEFFECT_COPY : al & (DROPEFFECT_LINK | DROPEFFECT_MOVE) ? DROPEFFECT_LINK & al : 0; }
    STDMETHODIMP DragEnter(IDataObject *o, DWORD, POINTL p, DWORD *e) { FORMATETC f = { CF_HDROP, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; ok = o->QueryGetData(&f) == S_OK; *e = eff(p, *e); return S_OK; }
    STDMETHODIMP DragOver(DWORD, POINTL p, DWORD *e) { *e = eff(p, *e); return S_OK; }
    STDMETHODIMP DragLeave() { hi(-1, 0); return S_OK; }
    STDMETHODIMP Drop(IDataObject *o, DWORD, POINTL p, DWORD *e) {
        *e = eff(p, *e); int d = target(p, false); hi(-1, 0); if (!*e) return S_OK;
        if (dragging) { PostMessage(wnd, WM_APP, 1, d); return S_OK; }
        FORMATETC f = { CF_HDROP, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM m; if (o->GetData(&f, &m) != S_OK) return S_OK;
        std::vector<WS> *v = new std::vector<WS>(dropped((HDROP)m.hGlobal)); ReleaseStgMedium(&m); PostMessage(wnd, WM_APP + 1, (WPARAM)v, d); return S_OK;   // act after Explorer's drag has finished, so prompts do not freeze it
    }
};
static DropTgt tgt;
static void beginDrag() {
    std::vector<WS> p; if (!toTemp(p, picked())) return; std::vector<int> s = selection(); dragBlocks.clear(); for (size_t i = 0; i < s.size(); i++) dragBlocks.push_back(items[s[i]].block);
    DataObj *o = new DataObj(p); DropSrc *d = new DropSrc; DWORD e; dragging = true; DoDragDrop(o, d, DROPEFFECT_COPY | DROPEFFECT_MOVE, &e); dragging = false; o->Release(); d->Release();
}
// ---------------------------------------------------------------- commands
static void go(int block, const std::string *pick = 0) { std::vector<std::string> p; Entry e; for (int d = block, k = 0; d && d != A.root && k < 100; k++) { if (!A.entry(d, e)) return; p.insert(p.begin(), e.name); d = A.parent(d); } cwd = p; if (pick) { std::vector<std::string> v(1, *pick); refresh(&v); } else refresh(); }
static bool frozen() { return A.readOnlyWhy() || !A.bmOk; }
// A file's contents, unpacked if it is crunched
static bool content(const Entry &e, Bytes &d, bool &un, std::string &packer) { bool good = A.read(e, d); un = false; if (good && isPacked(d)) { Bytes u; std::string x; if (unpack(d, u, packer, x)) { d.swap(u); un = true; } } return good; }
static Bytes wav;                               // must stay in memory while it plays
static void play(const Entry &e) { Bytes d; bool un; std::string pk, x; Sound s; PlaySoundW(0, 0, 0); if (!content(e, d, un, pk) || !load8svx(d, s, x)) { say(wnd, x.empty() ? wide(A.err) : wide(x), MB_ICONWARNING); return; } wav = toWav(s); PlaySoundW((LPCWSTR)&wav[0], 0, SND_MEMORY | SND_ASYNC | SND_NODEFAULT); }
static void makeIcon();
static void view(int mode) {                    // 0 pick, 1 text, 2 hex
    std::vector<int> s = selection(); if (s.size() != 1) return; Entry e = items[s[0]]; if (e.isDir()) { cwd.push_back(e.name); refresh(); return; }
    Kind k = kinds[e.block].first; Bytes d; std::string pk; bool un = false, good = mode == 2 ? A.read(e, d) : content(e, d, un, pk), ro = !good || !e.isFile() || frozen() || un; if (!good) { oops(); if (d.empty()) return; }
    if (!mode && (k == K_DISK || k == K_ARCHIVE)) { if (mayClose()) openData(d, wide(e.name), L""); return; }
    std::string ty, x; if (un) k = identify(d, e.name, ty); WS name = wide(e.name) + (un ? L", unpacked" : L"");
    if (!mode && k == K_ICON) { makeIcon(); return; } if (!mode && k == K_PICTURE) { Picture p; if (anyPicture(d, e.name, p, x)) { pictureView(wnd, name, p); return; } } if (!mode && k == K_SOUND) { play(e); return; }
    bool fits = textFits(d); if (mode == 1 && !fits) { if (say(wnd, L"\"" + wide(e.name) + L"\" is not plain text, so editing it as text would damage it.\n\nOpen it in the hex editor instead?", MB_ICONQUESTION | MB_YESNO) != IDYES) return; }
    if (!mode && d.empty()) mode = 1; bool ch = (mode == 2 || !fits) ? hexEdit(wnd, name, d, false, ro) : textEdit(wnd, name, d, ro); if (!ch) return;
    Change c; if (!A.write(A.parent(e.block), e.name, d, now(), e.prot & ~16u, e.comment, now())) { oops(); return; } std::vector<std::string> n(1, e.name); c.keep(&n);
}
static void unpackSel() {
    std::vector<int> s = selection(); if (s.size() != 1) return; Entry e = items[s[0]]; Kind k = kinds[e.block].first; if (k == K_DISK) { view(0); return; }
    Bytes d, u; std::string pk, x; if (!A.read(e, d)) { oops(); return; } if (k == K_ARCHIVE) { if (frozen()) view(0); else unpackArchive(d, here()); return; } if (k != K_PACKED) return;
    if (!unpack(d, u, pk, x)) { say(wnd, L"\"" + wide(e.name) + L"\" could not be unpacked.\n\n" + wide(x), MB_ICONWARNING); return; } int q = IDNO;
    if (!frozen()) q = say(wnd, L"\"" + wide(e.name) + L"\" is crunched with " + wide(pk) + L".\n" + num(d.size()) + L" bytes unpack to " + num(u.size()) + L".\n\nYes: replace it on the disk with the unpacked version\nNo: save the unpacked version to Windows\n\nA program that loads this file may expect it to stay crunched.", MB_ICONQUESTION | MB_YESNOCANCEL | MB_DEFBUTTON2);
    if (q == IDNO) saveBytes(wnd, L"Save the unpacked file", L"All files\0*.*\0", 0, winName(e.name), u); if (q != IDYES) return;
    Change c; if (!A.write(A.parent(e.block), e.name, u, e.date, e.prot & ~16u, e.comment, now())) { oops(); return; } std::vector<std::string> n(1, e.name); c.keep(&n);
}
static void makeIcon() {                        // new icon for the selected item (or the disk), or edit the one it has
    IconJob j; std::vector<int> s = selection(); bool d = open_ && A.dos; int dir = d ? here() : 0; Picture pic; Entry e; std::string n, x; Bytes b, i; bool un;
    if (d && s.size() == 1) { e = items[s[0]]; n = e.name; Kind k = kinds[e.block].first; dir = A.parent(e.block); if (k == K_ICON) { if (!A.read(e, i)) { oops(); return; } if (n.size() > 5 && !_stricmp(n.c_str() + n.size() - 5, ".info")) n.resize(n.size() - 5); } else { j.type = e.isDir() ? WB_DRAWER : k == K_PROGRAM ? WB_TOOL : WB_PROJECT; if (k == K_TEXT) j.tool = "SYS:Utilities/MultiView"; if (k == K_PICTURE) { j.tool = "SYS:Utilities/MultiView"; if (content(e, b, un, x) && anyPicture(b, e.name, pic, x)) j.pic = &pic; } } }
    else if (d && !A.isArchive() && cwd.empty()) { n = "Disk"; j.type = WB_DISK; } if (d && i.empty() && !n.empty() && A.find(dir, n + ".info", e) && e.isFile()) A.read(e, i);
    if (!i.empty() && !isIcon(i)) i.clear(); j.icon = i; j.name = wide(n); j.canStore = d && !frozen();
    j.store = [&](HWND w, const std::string &name, const Bytes &o) { Entry q; bool has = A.find(dir, name, q); if (has && !q.isFile()) { say(w, L"There is already a drawer with that name.", MB_ICONWARNING); return false; } if (has && say(w, L"\"" + wide(name) + L"\" is already on the disk.\n\nReplace it?", MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return false; Change c; if (!A.write(dir, name, o, now(), has ? q.prot & ~16u : 0, has ? q.comment : "", now())) { say(w, wide(A.err), MB_ICONWARNING); return false; } std::vector<std::string> v(1, name); c.keep(&v); return true; };
    iconEditor(wnd, j); SetFocus(lst);
}
static void disassemble() { std::vector<int> s = selection(); if (s.size() != 1 || items[s[0]].isDir()) return; Entry e = items[s[0]]; Bytes d; bool un; std::string pk; if (!content(e, d, un, pk)) { oops(); if (d.empty()) return; } if (d.size() > 1 << 20 && say(wnd, L"This is a big file. The listing may take a while.", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return; SetCursor(LoadCursor(0, IDC_WAIT)); std::string o = (un ? "; Unpacked from " + pk + "\n" : "") + disasmFile(d); listing(wnd, wide(e.name) + L" code", o); }
static void exportSel() {                       // picture to PNG, sound to WAV
    std::vector<int> s = selection(); if (s.size() != 1) return; Entry e = items[s[0]]; Bytes d; bool un; std::string pk, x; if (!content(e, d, un, pk)) { oops(); return; } Picture p; Sound a;
    if (anyPicture(d, e.name, p, x)) saveBytes(wnd, L"Save picture as PNG", L"PNG pictures (*.png)\0*.png\0", L"png", winName(e.name) + L".png", toPng(p, true)); else if (load8svx(d, a, x)) saveBytes(wnd, L"Save sound as WAV", L"WAV sounds (*.wav)\0*.wav\0", L"wav", winName(e.name) + L".wav", toWav(a)); else say(wnd, L"Only pictures and sounds can be exported.", MB_ICONWARNING);
}
// ---------------------------------------------------------------- path box and file search
static void goPath() {
    wchar_t t[1024]; GetWindowTextW(epath, t, 1024); WS w = t; size_t c = w.rfind(L':'); if (c != WS::npos) w = w.substr(c + 1); std::string s; narrow(w, s); int d = A.root; std::string file; bool ok = true;
    for (size_t i = 0; i < s.size() && ok;) { size_t e = s.find('/', i); if (e == std::string::npos) e = s.size(); std::string n = s.substr(i, e - i); i = e + 1; if (n.empty()) continue; Entry x; ok = file.empty() && A.find(d, n, x); if (ok) { if (x.isDir()) d = x.block; else file = x.name; } }
    if (!ok) { say(wnd, L"There is no \"" + w + L"\" on this disk.", MB_ICONWARNING); refresh(); SetFocus(epath); return; } go(d, file.empty() ? 0 : &file); SetFocus(lst);
}
static void collect(int d, const WS &q, std::vector<Entry> &o, int depth = 0) { std::vector<Entry> v = A.list(d); for (size_t i = 0; i < v.size(); i++) { WS n = wide(v[i].name); CharLowerBuffW(&n[0], n.size()); if (n.find(q) != WS::npos) o.push_back(v[i]); if (v[i].isDir() && depth < 60) collect(v[i].block, q, o, depth + 1); } }
static void findFile() {                        // Enter goes to the next file whose name contains the text
    static WS last; static size_t at; wchar_t t[128]; GetWindowTextW(efind, t, 128); WS q = t; if (q.empty()) return; CharLowerBuffW(&q[0], q.size()); std::vector<Entry> v; collect(A.root, q, v);
    if (v.empty()) { MessageBeep(0); part(0, L"No file name contains \"" + WS(t) + L"\""); return; } at = q == last ? (at + 1) % v.size() : 0; last = q; if (at >= v.size()) at = 0; go(A.parent(v[at].block), &v[at].name); SetFocus(efind); part(0, L"Match " + num(at + 1) + L" of " + num(v.size()) + L". Enter shows the next one.");
}
static LRESULT CALLBACK boxProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    WNDPROC old = (WNDPROC)GetWindowLongPtr(w, GWLP_USERDATA); if (m == WM_KEYDOWN && a == VK_RETURN) { PostMessage(wnd, WM_COMMAND, w == epath ? M_GOPATH : M_FINDFILE, 0); return 0; } if (m == WM_KEYDOWN && a == VK_ESCAPE) { if (w == efind) SetWindowTextW(w, L""); else refresh(); SetFocus(lst); return 0; }
    if (m == WM_CHAR && (a == '\r' || a == 27 || a == 1)) { if (a == 1) SendMessage(w, EM_SETSEL, 0, -1); return 0; } return CallWindowProc(old, w, m, a, b);
}
// ---------------------------------------------------------------- preview pane
static struct { Picture pic, pic2; int frame; RECT at; Sound snd; Kind k; WS name, text; std::vector<std::pair<WS, WS> > info; bool on; } PV;
static void preview() {
    KillTimer(wnd, 1); PV.pic2 = PV.pic = Picture(); PV.frame = 0; SetRectEmpty(&PV.at); PV.snd = Sound(); PV.k = K_OTHER; PV.name = PV.text = L""; PV.info.clear(); PV.on = false; const wchar_t *b1 = 0, *b2 = 0, *b3 = 0; if (!showPrev) return;
    std::vector<int> s = selection(); auto add = [](const wchar_t *a, const WS &b) { if (!b.empty()) PV.info.push_back(std::make_pair(WS(a), b)); };
    if (open_ && s.empty()) { PV.name = file.empty() ? suggest.empty() ? L"New disk" : suggest : base(file); add(L"Name", wide(A.label())); if (A.dos && !A.isArchive()) { add(L"Format", A.ffs() ? L"FFS" : L"OFS"); add(L"Size", A.nb == 3520 ? L"1.76 MB" : L"880 KB"); add(L"Boots", A.bootable() ? L"Yes" : L"No"); add(L"Free", num((long long)A.freeBlocks() * A.dataPer() / 1024) + L" KB"); } PV.text = L"Select a file to see it here."; }
    else if (s.size() > 1) PV.name = num(s.size()) + L" items selected";
    else if (s.size() == 1) {
        Entry e = items[s[0]]; PV.name = wide(e.name); add(L"Type", wide(kinds[e.block].second)); if (e.isFile()) add(L"Size", num(e.size) + L" bytes"); add(L"Changed", dateStr(e.date)); add(L"Comment", wide(e.comment)); b1 = L"Open";
        if (e.isFile() && e.size <= 4 << 20) { Bytes d; bool un; std::string pk, x, ty; content(e, d, un, pk); Kind k = kinds[e.block].first; if (un) { add(L"Unpacked", num(d.size()) + L" bytes"); k = identify(d, e.name, ty); add(L"Contains", wide(ty)); b3 = L"Unpack"; } if (k == K_ARCHIVE) b3 = L"Unpack"; if (k == K_PROGRAM) b2 = L"Disassemble";
            AmiIcon ai; if (k == K_ICON && loadIcon(d, ai, x)) { u32 bg = iconBackground(ai.format); IconImage f2 = ai.two && !ai.img[1].empty() ? ai.img[1] : iconInvert(ai.img[0], ai.format); int fw = std::max(ai.img[0].w, f2.w), fh = std::max(ai.img[0].h, f2.h);       // both frames on one common area, so nothing jumps
                for (int k = 0; k < 2; k++) { const IconImage &q = k ? f2 : ai.img[0]; Picture &o = k ? PV.pic2 : PV.pic; o.w = fw; o.h = fh; o.sx = 1; o.sy = ai.format == IF_WB1 ? 2 : 1; o.px.assign((size_t)fw * fh, bg); for (int y = 0; y < q.h; y++) for (int x = 0; x < q.w; x++) if (q.px[y * q.w + x] >> 24) o.px[y * fw + x] = q.px[y * q.w + x]; } static const wchar_t *tn[] = { L"Disk", L"Drawer", L"Tool", L"Project", L"Trashcan" }; add(L"Icon", wide(ai.info)); if (ai.type >= 1 && ai.type <= 5) add(L"For a", tn[ai.type - 1]); add(L"Tool", wide(ai.tool)); b1 = L"Edit icon"; }
            else if (k == K_PICTURE && anyPicture(d, e.name, PV.pic, x)) { add(L"Picture", wide(PV.pic.info)); b2 = L"Save as PNG"; if (!frozen() && (d.size() < 4 || memcmp(&d[0], "FORM", 4))) { if (b3) b2 = b3; b3 = L"Convert to IFF"; } } else if (k == K_SOUND && load8svx(d, PV.snd, x)) { add(L"Sound", wide(PV.snd.info)); b1 = L"Play"; b2 = L"Save as WAV"; }
            else if (!d.empty() && (textFits(d) || k == K_TEXT)) { PV.on = true; for (size_t i = 0; i < d.size() && i < 6000; i++) if (d[i] != 13) PV.text += d[i] == 27 ? L'\x2190' : d[i] == 9 ? L' ' : (wchar_t)d[i]; } else { PV.on = true; wchar_t h[8]; for (size_t i = 0; i < d.size() && i < 800; i += 8) { WS a; for (size_t c = 0; c < 8; c++) { if (i + c < d.size()) { swprintf(h, 8, L"%02X", d[i + c]); PV.text += h; a += d[i + c] >= 32 && d[i + c] < 127 ? (wchar_t)d[i + c] : L'.'; } else PV.text += L"  "; if (c & 1) PV.text += L' '; } PV.text += L" " + a + L"\n"; } }
            PV.k = k; } }
    const wchar_t *b[3] = { b1, b2, b3 }; for (int i = 0; i < 3; i++) { if (b[i]) SetWindowTextW(pbtn[i], b[i]); ShowWindow(pbtn[i], b[i] ? SW_SHOWNA : SW_HIDE); } InvalidateRect(prev, 0, TRUE);
}
static LRESULT CALLBACK prevProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_COMMAND) { wchar_t t[40]; GetWindowTextW((HWND)b, t, 40); WS s = t; PostMessage(wnd, WM_COMMAND, s == L"Play" ? M_PLAY : s == L"Unpack" ? M_UNPACK : s == L"Disassemble" ? M_DISASM : s == L"Edit icon" ? M_ICON : s == L"Convert to IFF" ? M_TOIFF : s == L"Open" ? M_VIEW : M_EXPORT, 0); SetFocus(lst); return 0; }
    if (m == WM_LBUTTONDOWN && PV.pic2.w) { POINT p = { GET_X_LPARAM(b), GET_Y_LPARAM(b) }; if (PtInRect(&PV.at, p)) { PV.frame = !PV.frame; InvalidateRect(w, 0, FALSE); } SetFocus(lst); return 0; }
    if (m == WM_SETCURSOR && PV.pic2.w && (HWND)a == w) { POINT p; GetCursorPos(&p); ScreenToClient(w, &p); if (PtInRect(&PV.at, p)) { SetCursor(LoadCursor(0, IDC_HAND)); return TRUE; } }
    if (m == WM_CTLCOLORBTN) return (LRESULT)barBrush; if (m == WM_ERASEBKGND) return 1; if (m == WM_SIZE) { InvalidateRect(w, 0, FALSE); return 0; }
    if (m != WM_PAINT) return DefWindowProcW(w, m, a, b);
    PAINTSTRUCT ps; HDC h = BeginPaint(w, &ps); RECT c; GetClientRect(w, &c); HDC dc = CreateCompatibleDC(h); HBITMAP bm = CreateCompatibleBitmap(h, std::max(c.right, 1L), std::max(c.bottom, 1L)); HGDIOBJ ob = SelectObject(dc, bm); FillRect(dc, &c, barBrush); SetBkMode(dc, TRANSPARENT); int pad = PX(12), y = pad, W = c.right - 2 * pad; TEXTMETRIC tm; HGDIOBJ of = SelectObject(dc, ui); GetTextMetrics(dc, &tm); int lh = tm.tmHeight + PX(4);
    if (PV.pic.w && W > 0) { double pw = PV.pic.w * PV.pic.sx, ph = PV.pic.h * PV.pic.sy, z = std::min(W / pw, std::max(PX(80), (int)c.bottom / 2) / ph); if (PV.k == K_ICON) z = std::min(z, (double)std::max(1, (int)std::min(PX(150) / pw, PX(150) / ph))); RECT r = { pad, y, pad + std::max((int)(pw * z), 1), y + std::max((int)(ph * z), 1) }; drawPicture(dc, r, PV.frame ? PV.pic2 : PV.pic); PV.at = r; y = r.bottom + pad; if (PV.pic2.w) { SelectObject(dc, ui); SetTextColor(dc, RGB(77, 88, 102)); RECT q = { pad, r.bottom + PX(3), c.right - pad, r.bottom + PX(3) + lh }; DrawTextW(dc, PV.frame ? L"Selected. Click to unselect" : L"Click the icon to select it", -1, &q, DT_SINGLELINE); SetTextColor(dc, RGB(27, 31, 36)); y += lh; } }
    if (!PV.snd.pcm.empty() && W > 0) { int H = PX(110); RECT r = { pad, y, pad + W, y + H }; HBRUSH k = CreateSolidBrush(RGB(20, 30, 52)); FillRect(dc, &r, k); DeleteObject(k); HPEN pn = CreatePen(PS_SOLID, 1, RGB(122, 208, 150)); HGDIOBJ op = SelectObject(dc, pn); size_t n = PV.snd.pcm.size(); for (int x = 0; x < W; x++) { size_t i = n * x / W, e = std::max(i + 1, n * (x + 1) / W); int lo = 127, hi = -128; for (; i < e && i < n; i++) { lo = std::min(lo, (int)PV.snd.pcm[i]); hi = std::max(hi, (int)PV.snd.pcm[i]); } MoveToEx(dc, pad + x, y + H / 2 - hi * H / 270, 0); LineTo(dc, pad + x, y + H / 2 - lo * H / 270 + 1); } SelectObject(dc, op); DeleteObject(pn); y += H + pad; }
    static HFONT bold; if (!bold) { LOGFONTW l; GetObjectW(ui, sizeof l, &l); l.lfWeight = 700; bold = CreateFontIndirectW(&l); } SelectObject(dc, bold); RECT r = { pad, y, c.right - pad, y + lh }; DrawTextW(dc, PV.name.c_str(), -1, &r, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX); y += lh + PX(2); SelectObject(dc, ui);
    for (size_t i = 0; i < PV.info.size(); i++) { RECT l = { pad, y, pad + PX(66), y + lh }, v = { pad + PX(68), y, c.right - pad, y + lh * 3 }; SetTextColor(dc, RGB(77, 88, 102)); DrawTextW(dc, PV.info[i].first.c_str(), -1, &l, DT_SINGLELINE | DT_NOPREFIX); SetTextColor(dc, RGB(27, 31, 36)); int k = DrawTextW(dc, PV.info[i].second.c_str(), -1, &v, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS); y += std::min(std::max(k + PX(4), lh), lh * 3); }
    int x = pad; bool any = false; y += PX(6); for (int i = 0; i < 3; i++) if (GetWindowLongPtr(pbtn[i], GWL_STYLE) & WS_VISIBLE) { wchar_t t[40]; GetWindowTextW(pbtn[i], t, 40); SIZE z; GetTextExtentPoint32W(dc, t, wcslen(t), &z); int bw = z.cx + PX(20); if (x > pad && x + bw > c.right - pad) { x = pad; y += PX(32); } RECT q; GetWindowRect(pbtn[i], &q); MapWindowPoints(0, w, (POINT *)&q, 2); if (q.left != x || q.top != y || q.right - q.left != bw) MoveWindow(pbtn[i], x, y, bw, PX(27), TRUE); x += bw + PX(6); any = true; } if (any) y += PX(37);
    if (!PV.text.empty() && y < c.bottom - pad) { RECT q = { pad, y, c.right - pad, c.bottom - pad }; if (PV.on) { FillRect(dc, &q, GetSysColorBrush(COLOR_WINDOW)); InflateRect(&q, -PX(6), -PX(5)); static HFONT small; if (!small) small = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"); SelectObject(dc, small); } SetTextColor(dc, RGB(27, 31, 36)); DrawTextW(dc, PV.text.c_str(), -1, &q, DT_NOPREFIX | (PV.on ? 0 : DT_WORDBREAK)); }
    SelectObject(dc, of); BitBlt(h, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); EndPaint(w, &ps); return 0;
}
// ---------------------------------------------------------------- WinUAE
static bool askFile(const wchar_t *title, const wchar_t *f, const WS &dir, WS &out) { wchar_t t[2048] = L""; OPENFILENAMEW o = { sizeof o }; o.hwndOwner = wnd; o.lpstrTitle = title; o.lpstrFilter = f; o.lpstrFile = t; o.nMaxFile = 2048; if (!dir.empty()) o.lpstrInitialDir = dir.c_str(); o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR; if (!GetOpenFileNameW(&o)) return false; out = t; return true; }
static WS dirPart(const WS &p) { size_t i = p.find_last_of(L"\\/"); return i == WS::npos ? L"" : p.substr(0, i); }
static bool pickExe() { WS p; if (!askFile(L"Where is WinUAE? Choose winuae64.exe or winuae.exe", L"WinUAE\0winuae*.exe\0Programs\0*.exe\0", dirPart(uaeExe), p)) return false; uaeExe = p; putSet(L"WinUAE", p); return true; }
static bool findExe() {
    if (!uaeExe.empty() && exists(uaeExe)) return true; const wchar_t *v[] = { L"ProgramW6432", L"ProgramFiles", L"ProgramFiles(x86)" }, *n[] = { L"\\WinUAE\\winuae64.exe", L"\\WinUAE\\winuae.exe" };
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) { wchar_t b[MAX_PATH]; if (GetEnvironmentVariableW(v[i], b, MAX_PATH) && exists(WS(b) + n[k])) { uaeExe = WS(b) + n[k]; putSet(L"WinUAE", uaeExe); return true; } } return pickExe();
}
static void useCfg(const WS &p) { uaeCfg = p; putSet(L"Config", p); if (p.empty() || p == L"-") return; uaeRecent.erase(std::remove(uaeRecent.begin(), uaeRecent.end(), p), uaeRecent.end()); uaeRecent.insert(uaeRecent.begin(), p); if (uaeRecent.size() > 8) uaeRecent.resize(8); WS s; for (size_t i = 0; i < uaeRecent.size(); i++) s += (i ? L"|" : L"") + uaeRecent[i]; putSet(L"Recent", s); }
static bool pickCfg() {
    WS d = uaeCfg.size() > 1 ? dirPart(uaeCfg) : L""; if (d.empty()) { wchar_t b[MAX_PATH] = L""; SHGetFolderPathW(wnd, CSIDL_COMMON_DOCUMENTS, 0, 0, b); d = WS(b) + L"\\Amiga Files\\WinUAE\\Configurations"; if (!exists(d)) { SHGetFolderPathW(wnd, CSIDL_PERSONAL, 0, 0, b); d = WS(b) + L"\\Amiga Files\\WinUAE\\Configurations"; } if (!exists(d)) d = dirPart(uaeExe) + L"\\Configurations"; if (!exists(d)) d = dirPart(uaeExe); }
    WS p; if (!askFile(L"Choose the WinUAE configuration to test with", L"WinUAE configurations (*.uae)\0*.uae\0", d, p)) return false; useCfg(p); return true;
}
static void test() {                            // runs a copy, so the emulator and this program never write to the same file
    if (!findExe()) return; if (uaeCfg.empty() || (uaeCfg != L"-" && !exists(uaeCfg))) if (!pickCfg()) return;
    WS d = dirPart(tempRoot) + L"\\ADFManager_test", n = stem(file.empty() ? suggest.empty() ? L"Disk" : suggest : file); for (size_t i = 0; i < n.size(); i++) if (n[i] > 126 || (!iswalnum(n[i]) && !wcschr(L"-_.", n[i]))) n[i] = '_'; CreateDirectoryW(d.c_str(), 0); WS p; bool ok = false;
    for (int i = 1; i < 10 && !ok; i++) { p = d + L"\\" + n + (i > 1 ? L"_" + num(i) : L"") + L".adf"; ok = dump(p, A.img); } if (!ok) { say(wnd, L"The test copy of the disk could not be written:\n" + p, MB_ICONERROR); return; }
    WS c = L"\"" + uaeExe + L"\"" + (uaeCfg == L"-" ? L"" : L" -f \"" + uaeCfg + L"\"") + L" -s use_gui=no" + (A.nb == 3520 ? L" -s floppy0type=1" : L"") + L" -s \"floppy0=" + p + L"\""; std::vector<wchar_t> b(c.begin(), c.end()); b.push_back(0); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(uaeExe.c_str(), &b[0], 0, 0, FALSE, 0, 0, dirPart(uaeExe).c_str(), &si, &pi)) { say(wnd, L"WinUAE could not be started:\n" + uaeExe + L"\n\nUse Disk > WinUAE setup to choose it again.", MB_ICONERROR); return; } CloseHandle(pi.hThread); CloseHandle(pi.hProcess); part(0, L"Started WinUAE with a copy of this disk" + (uaeCfg == L"-" ? WS() : L" (" + stem(uaeCfg) + L")"));
}
static void fillCfg(HMENU m) { while (GetMenuItemCount(m) > 0) DeleteMenu(m, 0, MF_BYPOSITION); for (size_t i = 0; i < uaeRecent.size(); i++) AppendMenuW(m, uaeRecent[i] == uaeCfg ? MF_CHECKED : 0, M_CFG0 + i, stem(uaeRecent[i]).c_str()); if (!uaeRecent.empty()) AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, uaeCfg == L"-" ? MF_CHECKED : 0, M_CFGNONE, L"WinUAE's own &default settings"); AppendMenuW(m, 0, M_CFGPICK, L"Choose another &configuration..."); AppendMenuW(m, 0, M_EXEPICK, L"Choose where &WinUAE is..."); }
static void sectors() {
        Bytes d = A.img; if (!hexEdit(wnd, file.empty() ? L"New disk" : base(file), d, true, false)) return; Change c; A.img = d; A.rescan(); c.keep();
}
static void del() {
    std::vector<int> s = selection(); if (s.empty() || !ready()) return; s = selection(); if (s.empty()) return; WS q = s.size() == 1 ? L"Delete \"" + wide(items[s[0]].name) + L"\"" + (items[s[0]].isDir() ? L" and everything in it?" : L"?") : L"Delete these " + num(s.size()) + L" items?";
    if (say(wnd, q, MB_ICONQUESTION | MB_OKCANCEL) != IDOK) return; Change c; for (size_t i = 0; i < s.size(); i++) if (!A.remove(items[s[i]].block, now())) { oops(); return; } c.keep();
}
static void newDrawer(bool text) {
    if (!ready()) return; WS n; if (!input(wnd, text ? L"New text file" : L"New drawer", L"Name:", n, 30) || n.empty()) return; std::string a, w; narrow(n, a); Entry e; if (!Adf::goodName(a, w)) { say(wnd, wide(w), MB_ICONWARNING); return; }
    if (A.find(here(), a, e)) { say(wnd, L"\"" + n + L"\" already exists.", MB_ICONWARNING); return; }
    Bytes d; if (text && !textEdit(wnd, n, d, false)) d.clear(); Change c; if (text ? !A.write(here(), a, d, now(), 0, "", now()) : !A.mkdir(here(), a, now())) { oops(); return; } std::vector<std::string> v(1, a); c.keep(&v);
}
static INT_PTR CALLBACK propProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    Entry *e = (Entry *)GetWindowLongPtr(w, DWLP_USER);
    if (m == WM_INITDIALOG) {
        SetWindowLongPtr(w, DWLP_USER, b); e = (Entry *)b; SendDlgItemMessage(w, IDC_EDIT, EM_SETLIMITTEXT, 30, 0); SendDlgItemMessage(w, IDC_COMM, EM_SETLIMITTEXT, 79, 0); SetDlgItemTextW(w, IDC_EDIT, wide(e->name).c_str()); SetDlgItemTextW(w, IDC_COMM, wide(e->comment).c_str());
        for (int i = 0; i < 8; i++) CheckDlgButton(w, IDC_BIT0 + i, ((e->prot >> i & 1) != 0) != (i < 4));
        WS s = (e->isDir() ? L"Drawer" : num(e->size) + L" bytes, " + num(A.blocksFor(e->size)) + L" blocks") + L"\nChanged: " + dateStr(e->date) + L"\nHeader block: " + num(e->block); SetDlgItemTextW(w, IDC_INFO, s.c_str()); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDCANCEL) { EndDialog(w, 0); return TRUE; }
    if (m == WM_COMMAND && LOWORD(a) == IDOK) { wchar_t t[128]; std::string y; GetDlgItemTextW(w, IDC_EDIT, t, 128); narrow(t, e->name); if (!Adf::goodName(e->name, y)) { say(w, wide(y), MB_ICONWARNING); return TRUE; } GetDlgItemTextW(w, IDC_COMM, t, 128); narrow(t, e->comment);
        for (int i = 0; i < 8; i++) { bool on = IsDlgButtonChecked(w, IDC_BIT0 + i) != 0; if (i < 4) on = !on; e->prot = (e->prot & ~(1u << i)) | (u32)on << i; } EndDialog(w, 1); return TRUE; }
    return FALSE;
}
static void props() {
    std::vector<int> s = selection(); if (s.size() != 1 || !ready()) return; s = selection(); if (s.size() != 1) return; Entry e = items[s[0]], o = e; if (DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_PROPS), wnd, propProc, (LPARAM)&e) != 1) return;
    Change c; if ((e.name != o.name && !A.rename(e.block, e.name, now())) || ((e.prot != o.prot || e.comment != o.comment) && !A.setInfo(e.block, e.prot, e.comment, 0))) { oops(); return; } std::vector<std::string> v(1, e.name); c.keep(&v);
}
static INT_PTR CALLBACK repProc(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_INITDIALOG) { SetDlgItemTextW(w, IDC_EDIT, ((WS *)b)->c_str()); SetFocus(GetDlgItem(w, IDOK)); return FALSE; } if (m == WM_COMMAND && (LOWORD(a) == IDOK || LOWORD(a) == IDCANCEL)) { EndDialog(w, 0); return TRUE; } return FALSE; }
static void countAll(int d, int &f, int &dr, int k = 0) { std::vector<Entry> v = A.list(d); for (size_t i = 0; i < v.size(); i++) if (v[i].isDir()) { dr++; if (k < 60) countAll(v[i].block, f, dr, k + 1); } else f++; }
static void check() {
    std::vector<std::string> r; A.check(r); WS s; bool bad = false; for (size_t i = 0; i < r.size(); i++) if (r[i].compare(0, 5, "Note:")) bad = true; int f = 0, d = 0; if (A.dos) countAll(A.root, f, d);
    if (A.dos) s = L"Disk: " + wide(A.label()) + L"\r\n" + num(f) + L" files, " + num(d) + L" drawers, " + num(A.freeBlocks()) + L" of " + num(A.nb) + L" blocks free\r\n\r\n"; if (!bad) s += L"No errors found.\r\n"; for (size_t i = 0; i < r.size(); i++) s += wide(r[i]) + L"\r\n";
    DialogBoxParamW(inst, MAKEINTRESOURCEW(IDD_REPORT), wnd, repProc, (LPARAM)&s); A.rescan(); refresh();
}
static void bootFile(bool load) {
    wchar_t t[2048] = L""; if (!load) wcscpy(t, L"bootblock.bin"); OPENFILENAMEW o = { sizeof o }; o.hwndOwner = wnd; o.lpstrFilter = L"Boot blocks (*.bin;*.boot;*.bb)\0*.bin;*.boot;*.bb\0All files\0*.*\0"; o.lpstrFile = t; o.nMaxFile = 2048; o.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (load ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
    if (!(load ? GetOpenFileNameW(&o) : GetSaveFileNameW(&o))) return; if (!load) { if (!dump(t, Bytes(A.img.begin(), A.img.begin() + 1024))) say(wnd, L"Could not write that file.", MB_ICONERROR); return; }
    Bytes d; if (!slurp(t, d)) { say(wnd, L"Could not read that file.", MB_ICONERROR); return; } Change c; if (!A.setBoot(d)) { oops(); return; } c.keep();
}
// ---------------------------------------------------------------- real floppies
static WS cut(const std::vector<std::string> &v, size_t most) { WS s; for (size_t i = 0; i < v.size() && i < most; i++) s += L"\n" + wide(v[i]); if (v.size() > most) s += L"\n... and " + num(v.size() - most) + L" more"; return s; }
static void floppyIn() {
    if (!mayClose()) return; FloppyDisk d; if (!floppyRead(wnd, d)) return; Bytes b = d.img; Adf t; t.load(b); WS n = t.dos && !t.label().empty() ? winName(t.label()) : L"Floppy"; openData(b, n + L".adf", L""); if (A.img != d.img) return; onFloppy = d; haveFloppy = true; int bad = d.bad();
    if (!bad) { part(0, L"Read without errors. Save keeps it as an ADF."); return; }
    std::vector<int> bl; std::vector<std::string> tr; for (int k = 0; k < TRACKS; k++) { std::string s; int c = 0; for (int i = 0; i < d.per; i++) if (!d.good[k * d.per + i]) { bl.push_back(k * d.per + i); s += (c++ ? ", " : "") + std::to_string(i); } if (c) tr.push_back("Track " + std::to_string(k / 2) + ", side " + std::to_string(k & 1) + (c == d.per ? ": nothing readable" : (c == 1 ? ": sector " : ": sectors ") + s)); }
    WS m = num(bad) + (bad == 1 ? L" sector" : L" sectors") + L" could not be read, and " + (bad == 1 ? L"is" : L"are") + L" empty in this copy:\n" + cut(tr, 10); if (A.dos) { std::vector<std::string> f = A.filesUsing(bl); m += f.empty() ? L"\n\nNo file uses " + WS(bad == 1 ? L"it." : L"them.") : L"\n\nDamaged files:" + cut(f, 10); } m += L"\n\nCleaning the drive's heads, or using another drive, may help. Then read it again."; say(wnd, m, MB_ICONWARNING);
}
static void wrote2(bool ok, bool touched);
static void wrote(bool ok, bool touched) {
    std::vector<int> t = floppyWeak; if (ok && haveFloppy && !onFloppy.img.empty()) { std::vector<int> c = Greaseweazle::changed(onFloppy.img, A.img), b; int per = A.nb == 3520 ? 22 : 11; for (size_t i = 0; i < c.size(); i++) for (int k = 0; k < per; k++) b.push_back(c[i] * per + k); std::vector<std::string> f = A.filesUsing(b); if (!f.empty() && c.size() < TRACKS) { floppyReport += "\nFiles with parts on the tracks that were written:\n"; for (size_t i = 0; i < f.size(); i++) floppyReport += "  " + f[i] + "\n"; } }
    wrote2(ok, touched); if (!ok || t.empty()) return; std::vector<int> b; int per = A.nb == 3520 ? 22 : 11; for (size_t i = 0; i < t.size(); i++) for (int k = 0; k < per; k++) b.push_back(t[i] * per + k); std::vector<std::string> f = A.filesUsing(b);
    part(0, L"Written, but parts are hard to read."); say(wnd, L"The disk was written, but " + num(t.size()) + (t.size() == 1 ? L" track is" : L" tracks are") + L" hard to read back. This drive manages, but a real Amiga may give a read error." + (f.empty() ? WS() : L"\n\nFiles on " + WS(t.size() == 1 ? L"it:" : L"them:") + cut(f, 10)) + L"\n\nWrite the disk to another floppy: a double density one, without the second hole.", MB_ICONWARNING);
}
static void wrote2(bool ok, bool touched) {
    if (!ok) { if (touched) haveFloppy = false; return; } onFloppy.img = A.img; onFloppy.per = A.nb == 3520 ? 22 : 11; onFloppy.img.resize(TRACKS * onFloppy.per * 512); onFloppy.good.assign(TRACKS * onFloppy.per, 1); haveFloppy = true; if (file.empty()) { dirty = false; refresh(); } part(0, L"Written to the floppy and checked."); MessageBeep(MB_OK);
}
static void floppyOut() {                       // the whole disk
    WS n = A.dos && !A.label().empty() ? L"\"" + wide(A.label()) + L"\"" : L"this disk"; if (say(wnd, L"Write " + n + L" to the floppy in the drive?\n\nEverything on that floppy will be replaced." + (A.nb == 3520 ? L"\n\nIt has to be a high density (HD) floppy." : L" Use a double density (DD) floppy."), MB_ICONWARNING | MB_OKCANCEL | MB_DEFBUTTON2) != IDOK) return;
    Bytes b = A.img; b.resize(TRACKS * (A.nb == 3520 ? 22 : 11) * 512); bool t = false, ok = floppyWrite(wnd, b, 0, t); if (ok) onFloppy.hard.clear(); wrote(ok, t);
}
static bool floppyChanges() {                   // only the tracks that differ
    if (!haveFloppy) return false; Bytes b = A.img; b.resize(onFloppy.img.size()); int n = Greaseweazle::changed(onFloppy.img, b).size(); if (!n) { say(wnd, L"The floppy already has everything."); return true; }
    if (onFloppy.bad() && say(wnd, L"Parts of this floppy could not be read. Writing to it could make them impossible to rescue later.\n\nIt is safer to write this disk to another floppy.\n\nWrite the changes to the damaged floppy anyway?", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES) return false;
    std::vector<int> also, c0 = Greaseweazle::changed(onFloppy.img, b); for (size_t i = 0; i < onFloppy.hard.size(); i++) if (std::find(c0.begin(), c0.end(), onFloppy.hard[i]) == c0.end()) also.push_back(onFloppy.hard[i]);
    if (!also.empty()) { int q = say(wnd, num(also.size()) + (also.size() == 1 ? L" other track on this floppy was" : L" other tracks on this floppy were") + L" hard to read. A real Amiga may give a read error there.\n\nWrite " + (also.size() == 1 ? L"it" : L"them") + L" again too, to refresh " + (also.size() == 1 ? L"it" : L"them") + L"?", MB_ICONQUESTION | MB_YESNOCANCEL); if (q == IDCANCEL) return false; if (q == IDNO) also.clear(); }
    bool t = false, ok = floppyWrite(wnd, b, &onFloppy, t, also); if (ok) { if (!also.empty()) onFloppy.hard.clear(); FloppyDisk was = onFloppy; wrote(true, t); std::vector<int> c = Greaseweazle::changed(was.img, onFloppy.img); for (int k = 0; k < TRACKS; k++) if (std::find(c.begin(), c.end(), k) == c.end()) for (int i = 0; i < was.per; i++) onFloppy.good[k * was.per + i] = was.good[k * was.per + i]; } else wrote(false, t); return ok;
}
static bool customBoot() { if (!memcmp(&A.img[0], "DOS", 3)) { Adf s = A; s.installBoot(); if (!memcmp(&s.img[0], &A.img[0], 1024)) return false; s.clearBoot(); if (!memcmp(&s.img[12], &A.img[12], 1012)) return false; }
    return say(wnd, L"This disk has its own boot block. Games and demos often start from it and will stop working if it is replaced.\n\nReplace it?", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES; }
static void layout();
static void command(int id) {
    switch (id) {
    case M_OPEN: { wchar_t t[2048] = L""; OPENFILENAMEW o = { sizeof o }; o.hwndOwner = wnd; o.lpstrFilter = ofilt; o.lpstrFile = t; o.nMaxFile = 2048; o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR; if (GetOpenFileNameW(&o)) openFile(t); return; }
    case M_NEW: if (mayClose() && DialogBoxW(inst, MAKEINTRESOURCEW(IDD_NEW), wnd, newProc) == 1) { haveFloppy = false; file.clear(); suggest.clear(); gz = false; open_ = dirty = true; cwd.clear(); undo_.clear(); redo_.clear(); refresh(); SetFocus(lst); } return;
    case M_EXIT: SendMessage(wnd, WM_CLOSE, 0, 0); return; case M_BAK: bak = !bak; putSet(L"NoBackup", bak ? L"" : L"1"); return; case M_PREVIEW: showPrev = !showPrev; putSet(L"NoPreview", showPrev ? L"" : L"1"); ShowWindow(prev, showPrev ? SW_SHOW : SW_HIDE); layout(); preview(); return; case M_CFGPICK: pickCfg(); return; case M_CFGNONE: useCfg(L"-"); return; case M_EXEPICK: pickExe(); return; case M_FREAD: floppyIn(); return; case M_FSETUP: floppySetup(wnd); return; case M_FREPORT: listing(wnd, L"Floppy report", floppyReport); return;
    case M_ABOUT: say(wnd, L"ADF Manager " VERSION "\nBy TjLaZer 2026\n\nView, edit and copy files on Amiga floppy disk images.\n\nUses ancient by Teemu Suutari, Lhasa by Simon Howard, the Capstone disassembler and zlib. Their licences are in LICENSES.txt."); return; }
    if (id >= M_CFG0 && id < M_CFG0 + (int)uaeRecent.size()) { useCfg(WS(uaeRecent[id - M_CFG0])); return; }
    if (id == M_ICON) { makeIcon(); return; }
    if (!open_) return;
    if (A.isArchive() && (id == M_SAVE || id == M_SAVEAS || id == M_TEST || id == M_FWRITE || (id >= M_LABEL && id <= M_REPAIR) || id == M_BOOTINFO)) { say(wnd, L"This is an archive, not a disk.\n\nMake a new disk or open one in a second window, then drag the files across."); return; }
    switch (id) {
    case M_FWRITE: floppyOut(); return; case M_FCHANGES: floppyChanges(); return; case M_TEST: test(); return; case M_BOOTINFO: listing(wnd, L"Boot block", bootReport(A.img, A.bootable())); return;
    case M_SAVE: save(); return; case M_SAVEAS: saveAs(); return; case M_UNDO: step(undo_, redo_); return; case M_REDO: step(redo_, undo_); return; case M_SECTORS: sectors(); return; case M_CHECK: check(); return;
    case M_BOOTSTD: if (!customBoot()) { Change c; A.installBoot(); c.keep(); } return; case M_BOOTCLEAR: if (!customBoot()) { Change c; A.clearBoot(); c.keep(); } return; case M_BOOTLOAD: bootFile(true); return; case M_BOOTSAVE: bootFile(false); return; }
    if (!A.dos) return;
    switch (id) {
    case M_COPY: copyClip(); return; case M_PASTE: paste(); return; case M_ALL: ListView_SetItemState(lst, -1, LVIS_SELECTED, LVIS_SELECTED); return; case M_ADD: addFiles(); return; case M_ADDDIR: addFolder(); return; case M_EXTRACT: extract(false); return; case M_EXTRACTALL: extract(true); return;
    case M_MKDIR: newDrawer(false); return; case M_NEWTEXT: newDrawer(true); return; case M_DELETE: del(); return; case M_VIEW: view(0); return; case M_TEXT: view(1); return; case M_HEX: view(2); return; case M_UNPACK: unpackSel(); return; case M_CRUNCH: crunchSel(); return; case M_TOIFF: toIff(); return; case M_PICASK: case M_PICALWAYS: case M_PICNEVER: picMode = id - M_PICASK; savePicOpt(); return; case M_CRASK: case M_CRALWAYS: case M_CRNEVER: crMode = id - M_CRASK; putSet(L"Crunch", num(crMode)); return; case M_DISASM: disassemble(); return; case M_EXPORT: exportSel(); return; case M_PLAY: { std::vector<int> s = selection(); if (s.size() == 1) play(items[s[0]]); return; } case M_GOPATH: goPath(); return; case M_FINDFILE: findFile(); return; case M_FOCUSFIND: SetFocus(efind); SendMessage(efind, EM_SETSEL, 0, -1); return; case M_PROPS: props(); return;
    case M_RENAME: { std::vector<int> s = selection(); if (s.size() == 1 && ready()) { SetFocus(lst); SendMessage(lst, LVM_EDITLABELW, s[0], 0); } return; }
    case M_UP: if (!cwd.empty()) { std::vector<std::string> v(1, cwd.back()); cwd.pop_back(); refresh(&v); } return;
    case M_LABEL: { WS n = wide(A.label()); if (!input(wnd, L"Rename disk", L"Disk name:", n, 30)) return; std::string a; narrow(n, a); Change c; if (!A.setLabel(a, now())) { oops(); return; } c.keep(); return; }
    case M_REPAIR: if (say(wnd, L"This rebuilds the list of free blocks from the files on the disk. Space that belongs to no file becomes free.\n\nOn game disks that load hidden data directly from the disk, that data could then be overwritten when you add files.\n\nContinue?", MB_ICONWARNING | MB_OKCANCEL) == IDOK) { Change c; if (!A.rebuildMap()) { oops(); return; } c.keep(); } return;
    }
}
static HMENU sub(HMENU b, const wchar_t *n) { HMENU m = CreatePopupMenu(); AppendMenuW(b, MF_POPUP, (UINT_PTR)m, n); return m; }
static void mi(HMENU m, int id, const wchar_t *t) { AppendMenuW(m, id ? 0 : MF_SEPARATOR, id, t); }
static HMENU itemMenu, cfgMenu, flopMenu;
static HMENU menus() {
    HMENU b = CreateMenu(), m = sub(b, L"&File"); mi(m, M_NEW, L"&New disk...\tCtrl+N"); mi(m, M_OPEN, L"&Open...\tCtrl+O"); mi(m, 0, 0); mi(m, M_SAVE, L"&Save\tCtrl+S"); mi(m, M_SAVEAS, L"Save &as..."); mi(m, M_BAK, L"&Keep a backup (.bak) of the original"); mi(m, 0, 0); mi(m, M_EXIT, L"E&xit");
    m = sub(b, L"&Edit"); mi(m, M_UNDO, L"&Undo\tCtrl+Z"); mi(m, M_REDO, L"&Redo\tCtrl+Y"); mi(m, 0, 0); mi(m, M_COPY, L"&Copy\tCtrl+C"); mi(m, M_PASTE, L"&Paste\tCtrl+V"); mi(m, M_ALL, L"Select &all\tCtrl+A"); mi(m, 0, 0); mi(m, M_FOCUSFIND, L"&Find a file on this disk\tCtrl+F");
    m = itemMenu = sub(b, L"&Item"); mi(m, M_VIEW, L"&Open\tEnter"); mi(m, M_TEXT, L"Edit as &text\tF4"); mi(m, M_HEX, L"Edit as &hex\tF3"); mi(m, M_UNPACK, L"&Unpack...\tCtrl+U"); mi(m, M_CRUNCH, L"Cru&nch program"); mi(m, M_DISASM, L"D&isassemble\tCtrl+D"); mi(m, M_ICON, L"&Make or edit icon...\tCtrl+I"); mi(m, M_TOIFF, L"Con&vert picture to IFF..."); mi(m, M_EXPORT, L"Save picture or &sound for Windows..."); mi(m, 0, 0); mi(m, M_ADD, L"&Add files...\tIns"); mi(m, M_ADDDIR, L"Add &folder..."); { HMENU q = sub(m, L"Crunch pro&grams when adding"); mi(q, M_CRASK, L"&Ask"); mi(q, M_CRALWAYS, L"Al&ways"); mi(q, M_CRNEVER, L"&Never"); q = sub(m, L"Mak&e pictures IFF when adding"); mi(q, M_PICASK, L"&Ask"); mi(q, M_PICALWAYS, L"Al&ways, with the last settings"); mi(q, M_PICNEVER, L"&Never"); } mi(m, M_EXTRACT, L"&Copy to Windows folder...\tCtrl+E"); mi(m, M_EXTRACTALL, L"Copy &whole disk to Windows folder..."); mi(m, 0, 0);
    mi(m, M_MKDIR, L"New &drawer...\tF7"); mi(m, M_NEWTEXT, L"New te&xt file..."); mi(m, M_RENAME, L"&Rename\tF2"); mi(m, M_DELETE, L"De&lete\tDel"); mi(m, 0, 0); mi(m, M_PROPS, L"&Properties (protection, comment)...\tAlt+Enter");
    m = sub(b, L"&Disk"); mi(m, M_LABEL, L"&Rename disk..."); mi(m, M_TEST, L"&Test in WinUAE\tF5"); cfgMenu = sub(m, L"&WinUAE setup"); mi(cfgMenu, M_CFGPICK, L""); mi(m, 0, 0); HMENU k = sub(m, L"&Boot block"); mi(k, M_BOOTINFO, L"&Show and disassemble..."); mi(k, 0, 0); mi(k, M_BOOTSTD, L"&Install standard (make bootable)"); mi(k, M_BOOTCLEAR, L"&Clear (make not bootable)"); mi(k, 0, 0); mi(k, M_BOOTLOAD, L"&Load from file..."); mi(k, M_BOOTSAVE, L"&Save to file..."); mi(m, 0, 0); mi(m, M_SECTORS, L"Edit &sectors...\tCtrl+B"); mi(m, M_CHECK, L"&Check disk..."); mi(m, M_REPAIR, L"Rebuild &free-block map...");
    m = flopMenu = sub(b, L"Fl&oppy"); mi(m, M_FREAD, L"&Read a floppy...\tCtrl+R"); mi(m, 0, 0); mi(m, M_FCHANGES, L"Write &changes back to the floppy\tCtrl+W"); mi(m, M_FWRITE, L"&Write this disk to a floppy..."); mi(m, 0, 0); mi(m, M_FREPORT, L"R&eport on the last read or write..."); mi(m, M_FSETUP, L"Drive &setup...");
    m = sub(b, L"&View"); mi(m, M_PREVIEW, L"&Preview pane\tF9");
    m = sub(b, L"&Help"); mi(m, M_ABOUT, L"&About"); return b;
}
static void layout() {
    RECT r, t; GetClientRect(wnd, &r); SendMessage(tool, TB_AUTOSIZE, 0, 0); SendMessage(stat, WM_SIZE, 0, 0); GetWindowRect(tool, &t); int y = t.bottom - t.top, W = r.right, rh = PX(25), g = PX(4); GetWindowRect(stat, &t); int bottom = r.bottom - (t.bottom - t.top);
    int fw = std::min(PX(210), W / 3); MoveWindow(bup, PX(6), y + PX(5), PX(32), rh, TRUE); MoveWindow(epath, PX(43), y + PX(5), std::max(W - fw - PX(55), 10), rh, TRUE); MoveWindow(efind, W - fw - PX(6), y + PX(5), fw, rh, TRUE); y += rh + PX(10); int h = std::max(bottom - y, 0);
    bool pv = showPrev; psplit = std::max(PX(160), std::min(psplit, W / 2)); int pw = pv ? psplit + g : 0; split = std::max(PX(60), std::min(split, W - pw - PX(140))); MoveWindow(tree, 0, y, split, h, TRUE); MoveWindow(lst, split + g, y, std::max(W - split - g - pw, 10), h, TRUE); if (pv) MoveWindow(prev, W - psplit, y, psplit, h, TRUE);
    int p[3] = { W - PX(620), W - PX(330), -1 }; SendMessage(stat, SB_SETPARTS, 3, (LPARAM)p); InvalidateRect(wnd, 0, TRUE);
}
static bool dragPrev;
static LRESULT CALLBACK mainProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    switch (m) {
    case WM_SIZE: if (stat && a != SIZE_MINIMIZED) layout(); return 0;
    case WM_SETCURSOR: if ((HWND)a == w && LOWORD(b) == HTCLIENT) { RECT tr; POINT cp; GetCursorPos(&cp); GetWindowRect(tree, &tr); if (cp.y < tr.top) break; SetCursor(LoadCursor(0, IDC_SIZEWE)); return TRUE; } break;
    case WM_LBUTTONDOWN: { RECT c; GetClientRect(w, &c); dragPrev = showPrev && GET_X_LPARAM(b) > c.right - psplit - PX(12); SetCapture(w); return 0; } case WM_LBUTTONUP: ReleaseCapture(); return 0; case WM_MOUSEMOVE: if (GetCapture() == w) { RECT c; GetClientRect(w, &c); if (dragPrev) psplit = c.right - GET_X_LPARAM(b); else split = GET_X_LPARAM(b); layout(); } return 0;
    case WM_SETFOCUS: SetFocus(lst); return 0; case WM_TIMER: if (a == 1) preview(); if (a == 3) { if (open_ && dirty && !A.isArchive()) safetyKeep(L"disk", stem(file.empty() ? suggest.empty() ? L"New disk" : suggest : file) + L".adf", A.img); else safetyDrop(L"disk"); } return 0; case WM_DRAWITEM: if (((DRAWITEMSTRUCT *)b)->hwndItem == stat) { if (open_ && A.dos && !A.isArchive()) drawFree((DRAWITEMSTRUCT *)b); return TRUE; } break;
    case WM_COMMAND: command(LOWORD(a)); return 0;
    case WM_APP: moveHere(b); return 0;
    case WM_APP + 1: { std::vector<WS> *v = (std::vector<WS> *)a; SetForegroundWindow(w); take(*v, b); delete v; return 0; }
    case WM_INITMENUPOPUP: { HMENU h = (HMENU)a; if (h == cfgMenu) { fillCfg(h); return 0; } bool ar = open_ && A.isArchive(); int n = selection().size(); bool d = open_ && A.dos; for (int i = 0; i < GetMenuItemCount(h); i++) { int id = GetMenuItemID(h, i); if (id <= 0) continue; bool on = true;
            if (id == M_BAK) CheckMenuItem(h, id, bak ? MF_CHECKED : 0); if (id == M_PREVIEW) CheckMenuItem(h, id, showPrev ? MF_CHECKED : 0); if (id >= M_PICASK && id <= M_PICNEVER) CheckMenuItem(h, id, id - M_PICASK == picMode ? MF_CHECKED : 0); if (id >= M_CRASK && id <= M_CRNEVER) CheckMenuItem(h, id, id - M_CRASK == crMode ? MF_CHECKED : 0); Kind kd = d && n == 1 ? kinds[items[selection()[0]].block].first : K_OTHER; bool f1 = d && n == 1 && !items[selection()[0]].isDir(); if (id == M_UNDO) on = !undo_.empty(); else if (id == M_REDO) on = !redo_.empty(); else if (id == M_SAVE || id == M_SAVEAS || id == M_TEST || id == M_BOOTINFO || (id >= M_BOOTSTD && id <= M_CHECK)) on = open_ && !ar; else if (id == M_UNPACK) on = f1 && (kd == K_PACKED || kd == K_ARCHIVE || kd == K_DISK); else if (id == M_TOIFF) on = f1 && !ar && (kd == K_PICTURE || kd == K_PACKED); else if (id == M_CRUNCH) { on = false; if (d && !ar) { std::vector<int> q = selection(); for (size_t z = 0; z < q.size(); z++) if (kinds[items[q[z]].block].first == K_PROGRAM) on = true; } } else if (id == M_DISASM) on = f1; else if (id == M_EXPORT) on = f1 && (kd == K_PICTURE || kd == K_SOUND || kd == K_PACKED); else if (id == M_FOCUSFIND) on = d; else if (ar && (id == M_PASTE || id == M_DELETE || id == M_RENAME || id == M_PROPS || id == M_ADD || id == M_ADDDIR || id == M_MKDIR || id == M_NEWTEXT || id == M_LABEL || id == M_REPAIR)) on = false;
            else if (id == M_VIEW || id == M_TEXT || id == M_HEX || id == M_PROPS || id == M_RENAME) { on = d && n == 1; if (on && (id == M_TEXT || id == M_HEX)) on = !items[selection()[0]].isDir(); } else if (id == M_COPY || id == M_DELETE) on = d && n; else if (id == M_PASTE) on = d && IsClipboardFormatAvailable(CF_HDROP); else if ((id >= M_ALL && id <= M_NEWTEXT) || id == M_LABEL || id == M_REPAIR) on = d;
            if (id == M_FREPORT) on = !floppyReport.empty(); if (id == M_FWRITE) on = open_ && !ar; if (id == M_FCHANGES) on = open_ && haveFloppy && !Greaseweazle::changed(onFloppy.img, A.img).empty();
            EnableMenuItem(h, id, on ? MF_ENABLED : MF_GRAYED); } return 0; }
    case WM_NOTIFY: { NMHDR *n = (NMHDR *)b;
        if (n->hwndFrom == tool && n->code == TBN_DROPDOWN) { RECT q; if (((NMTOOLBARW *)b)->iItem == M_FMENU) { SendMessage(tool, TB_GETRECT, M_FMENU, (LPARAM)&q); MapWindowPoints(tool, 0, (POINT *)&q, 2); TrackPopupMenu(flopMenu, 0, q.left, q.bottom, 0, w, 0); return TBDDRET_DEFAULT; } SendMessage(tool, TB_GETRECT, M_TEST, (LPARAM)&q); MapWindowPoints(tool, 0, (POINT *)&q, 2); HMENU c = CreatePopupMenu(); fillCfg(c); TrackPopupMenu(c, 0, q.left, q.bottom, 0, w, 0); DestroyMenu(c); return TBDDRET_DEFAULT; }
        if (n->hwndFrom == tool && n->code == NM_CUSTOMDRAW) { NMTBCUSTOMDRAW *c = (NMTBCUSTOMDRAW *)b; if (c->nmcd.dwDrawStage == CDDS_PREERASE) { RECT q; GetClientRect(tool, &q); FillRect(c->nmcd.hdc, &q, barBrush); return CDRF_SKIPDEFAULT; } return CDRF_DODEFAULT; }
        if (n->hwndFrom == tree && n->code == TVN_SELCHANGEDW && !filling) { PostMessage(w, WM_APP + 2, ((NMTREEVIEWW *)b)->itemNew.lParam, 0); return 0; }
        if (n->hwndFrom != lst) break;
        switch (n->code) {
        case LVN_ITEMCHANGED: if (!filling) status(); return 0; case NM_DBLCLK: if (((NMITEMACTIVATE *)b)->iItem >= 0) PostMessage(w, WM_COMMAND, M_VIEW, 0); return 0;   // after the list is done with the mouse
        case LVN_BEGINDRAG: beginDrag(); return 0;
        case LVN_COLUMNCLICK: { int c = ((NMLISTVIEW *)b)->iSubItem; sortDown = c == sortCol && !sortDown; sortCol = c; refresh(); return 0; }
        case NM_RCLICK: { POINT p; GetCursorPos(&p); if (open_ && A.dos) TrackPopupMenu(itemMenu, TPM_RIGHTBUTTON, p.x, p.y, 0, w, 0); return 0; }
        case LVN_KEYDOWN: switch (((NMLVKEYDOWN *)b)->wVKey) { case VK_RETURN: command(GetKeyState(VK_MENU) < 0 ? M_PROPS : M_VIEW); break; case VK_BACK: command(M_UP); break; case VK_DELETE: command(M_DELETE); break; case VK_INSERT: command(M_ADD); break; case VK_F2: command(M_RENAME); break; } return 0;
        case LVN_BEGINLABELEDITW: { HWND e = ListView_GetEditControl(lst); SendMessage(e, EM_SETLIMITTEXT, 30, 0); return !A.bmOk || A.readOnlyWhy(); }
        case LVN_ENDLABELEDITW: { NMLVDISPINFOW *d = (NMLVDISPINFOW *)b; if (!d->item.pszText) return FALSE; WS t = d->item.pszText; std::string s; narrow(t, s); int i = d->item.iItem; if (i < 0 || i >= (int)items.size() || s == items[i].name) return FALSE; Change c; if (!A.rename(items[i].block, s, now())) { oops(); return FALSE; } std::vector<std::string> v(1, s); c.keep(&v); return FALSE; }
        } break; }
    case WM_APP + 2: if (open_ && A.dos && a != (WPARAM)here()) { go(a); SetFocus(tree); } return 0;
    case WM_SYSCHAR: if (a == VK_RETURN) return 0; break;
    case WM_QUERYENDSESSION: return mayClose();
    case WM_CLOSE: if (mayClose()) DestroyWindow(w); return 0;
    case WM_DESTROY: { PlaySoundW(0, 0, 0); RevokeDragDrop(w); if (GetClipboardOwner() == w && OpenClipboard(w)) { EmptyClipboard(); CloseClipboard(); } wipe(tempRoot); safetyEnd(); PostQuitMessage(0); return 0; }
    }
    return DefWindowProcW(w, m, a, b);
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int show) {
    inst = h; safetyStart(); OleInitialize(0); INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_WIN95_CLASSES }; InitCommonControlsEx(&ic); HDC dc = GetDC(0); dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(0, dc); split = PX(190); psplit = PX(290); barBrush = CreateSolidBrush(RGB(246, 248, 251)); bak = getSet(L"NoBackup").empty(); readPicOpt(); crMode = std::max(0, std::min(2, _wtoi(getSet(L"Crunch").c_str()))); showPrev = getSet(L"NoPreview").empty(); uaeExe = getSet(L"WinUAE"); uaeCfg = getSet(L"Config"); { WS q = getSet(L"Recent"); for (size_t i = 0; !q.empty() && i <= q.size();) { size_t e = q.find(L'|', i); if (e == WS::npos) e = q.size(); if (e > i) uaeRecent.push_back(q.substr(i, e - i)); i = e + 1; } }
    mono = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"); NONCLIENTMETRICSW nc = { sizeof nc }; SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof nc, &nc, 0); ui = CreateFontIndirectW(&nc.lfMessageFont);
    wchar_t t[MAX_PATH + 1], n[40]; GetTempPathW(MAX_PATH, t); swprintf(n, 40, L"ADFManager_%u_%u", GetCurrentProcessId(), GetTickCount()); wchar_t lg[1024]; tempRoot = GetLongPathNameW(t, lg, 1024) ? lg : t; if (tempRoot[tempRoot.size() - 1] != '\\') tempRoot += L'\\'; tempRoot += n;
    WNDCLASSW c = {}; c.lpfnWndProc = guarded<mainProc>; c.hInstance = h; c.lpszClassName = L"ADFManager"; c.hCursor = LoadCursor(0, IDC_ARROW); c.hbrBackground = barBrush; c.hIcon = LoadIcon(h, MAKEINTRESOURCE(IDI_APP)); RegisterClassW(&c);
    wnd = CreateWindowExW(0, c.lpszClassName, APP, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, PX(1180), PX(690), 0, menus(), h, 0);
    tool = CreateWindowExW(0, TOOLBARCLASSNAMEW, 0, WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_WRAPABLE | TBSTYLE_TOOLTIPS | CCS_TOP | CCS_NODIVIDER, 0, 0, 0, 0, wnd, 0, h, 0); SendMessage(tool, WM_SETFONT, (WPARAM)ui, 0); SendMessage(tool, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0); auto list = [&](int first, int n, int size) { HIMAGELIST l = ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, n, 0); for (int i = 0; i < n; i++) { HICON ic = (HICON)LoadImageW(h, MAKEINTRESOURCEW(first + i), IMAGE_ICON, size, size, 0); ImageList_ReplaceIcon(l, -1, ic); DestroyIcon(ic); } return l; };
    tbicons = list(300, 13, PX(28)); icons = list(330, 9, PX(16)); SendMessage(tool, TB_SETIMAGELIST, 0, (LPARAM)tbicons); SendMessage(tool, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DRAWDDARROWS); SendMessage(tool, TB_SETPADDING, 0, MAKELPARAM(PX(16), PX(9)));
    struct { int id; const wchar_t *t; } bt[] = { { M_NEW, L"New disk" }, { M_OPEN, L"Open" }, { M_SAVE, L"Save" }, { M_FMENU, L"Floppy" }, { 0, 0 }, { M_ADD, L"Add files" }, { M_EXTRACT, L"Copy out" }, { M_MKDIR, L"New drawer" }, { M_DELETE, L"Delete" }, { 0, 0 }, { M_VIEW, L"View" }, { M_UNPACK, L"Unpack" }, { M_DISASM, L"Disassemble" }, { M_ICON, L"Icon maker" }, { 0, 0 }, { M_TEST, L"Test in WinUAE" } };
    const int pic[] = { 0, 1, 2, 12, 3, 4, 5, 6, 7, 8, 9, 11, 10 }; for (size_t i = 0, im = 0; i < sizeof bt / sizeof *bt; i++) { TBBUTTON b = {}; b.iBitmap = bt[i].id ? pic[im++] : PX(10); b.idCommand = bt[i].id; b.fsState = TBSTATE_ENABLED; b.fsStyle = !bt[i].id ? BTNS_SEP : bt[i].id == M_FMENU ? BTNS_WHOLEDROPDOWN : bt[i].id == M_TEST ? BTNS_DROPDOWN : BTNS_BUTTON; b.iString = (INT_PTR)bt[i].t; SendMessage(tool, TB_ADDBUTTONSW, 1, (LPARAM)&b); }
    { HDC d = GetDC(tool); HGDIOBJ o = SelectObject(d, ui); for (size_t i = 0; i < sizeof bt / sizeof *bt; i++) if (bt[i].id) { SIZE z; GetTextExtentPoint32W(d, bt[i].t, wcslen(bt[i].t), &z); TBBUTTONINFOW q = { sizeof q, TBIF_SIZE }; q.cx = std::max((int)z.cx + PX(16), PX(62)) + (bt[i].id == M_TEST || bt[i].id == M_FMENU ? PX(16) : 0); SendMessage(tool, TB_SETBUTTONINFOW, bt[i].id, (LPARAM)&q); } SelectObject(d, o); ReleaseDC(tool, d); }
    bup = CreateWindowExW(0, L"BUTTON", L"Up", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, wnd, (HMENU)M_UP, h, 0); epath = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", 0, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, wnd, (HMENU)5001, h, 0); efind = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", 0, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, wnd, (HMENU)5002, h, 0); SendMessage(efind, EM_SETCUEBANNER, TRUE, (LPARAM)L"Find a file on this disk");
    HWND bx[] = { epath, efind }; for (int i = 0; i < 2; i++) SetWindowLongPtr(bx[i], GWLP_USERDATA, SetWindowLongPtr(bx[i], GWLP_WNDPROC, (LONG_PTR)boxProc)); SendMessage(bup, WM_SETFONT, (WPARAM)ui, 0); SendMessage(epath, WM_SETFONT, (WPARAM)ui, 0); SendMessage(efind, WM_SETFONT, (WPARAM)ui, 0);
    WNDCLASSW pc = {}; pc.lpfnWndProc = guarded<prevProc>; pc.hInstance = h; pc.lpszClassName = L"AdfPreview"; pc.hCursor = LoadCursor(0, IDC_ARROW); RegisterClassW(&pc); prev = CreateWindowExW(0, pc.lpszClassName, 0, WS_CHILD | WS_CLIPCHILDREN | (showPrev ? WS_VISIBLE : 0), 0, 0, 0, 0, wnd, 0, h, 0); for (int i = 0; i < 3; i++) { pbtn[i] = CreateWindowExW(0, L"BUTTON", 0, WS_CHILD, 0, 0, 0, 0, prev, (HMENU)(INT_PTR)(1 + i), h, 0); SendMessage(pbtn[i], WM_SETFONT, (WPARAM)ui, 0); }
    stat = CreateWindowExW(0, STATUSCLASSNAMEW, 0, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, wnd, 0, h, 0);
    tree = CreateWindowExW(0, WC_TREEVIEWW, 0, WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP, 0, 0, 0, 0, wnd, 0, h, 0);
    lst = CreateWindowExW(0, WC_LISTVIEWW, 0, WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_EDITLABELS | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS, 0, 0, 0, 0, wnd, 0, h, 0); ListView_SetExtendedListViewStyle(lst, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetImageList(lst, icons, LVSIL_SMALL); TreeView_SetImageList(tree, icons, TVSIL_NORMAL); SendMessage(stat, WM_SETFONT, (WPARAM)ui, 0);
    const wchar_t *cn[] = { L"Name", L"Size", L"Protection", L"Type", L"Date", L"Comment" }; int cw[] = { 180, 70, 80, 125, 130, 110 }; for (int i = 0; i < 6; i++) { LVCOLUMNW l = {}; l.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT; l.fmt = i == 1 ? LVCFMT_RIGHT : LVCFMT_LEFT; l.pszText = (wchar_t *)cn[i]; l.cx = PX(cw[i]); SendMessage(lst, LVM_INSERTCOLUMNW, i, (LPARAM)&l); }
    layout(); refresh(); RegisterDragDrop(wnd, &tgt); ShowWindow(wnd, show); SetFocus(lst); { wchar_t me[1024]; if (GetModuleFileNameW(0, me, 1024)) SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, me, 0); }   // Explorer may still show an older icon for this file
    int ac; wchar_t **av = CommandLineToArgvW(GetCommandLineW(), &ac); safetyRecover(wnd); SetTimer(wnd, 3, 15000, 0); if (ac > 1) openFile(av[1]);
    ACCEL k[] = { { FCONTROL | FVIRTKEY, 'N', M_NEW }, { FCONTROL | FVIRTKEY, 'O', M_OPEN }, { FCONTROL | FVIRTKEY, 'S', M_SAVE }, { FCONTROL | FVIRTKEY, 'Z', M_UNDO }, { FCONTROL | FVIRTKEY, 'Y', M_REDO }, { FCONTROL | FVIRTKEY, 'C', M_COPY }, { FCONTROL | FVIRTKEY, 'V', M_PASTE }, { FCONTROL | FVIRTKEY, 'A', M_ALL }, { FCONTROL | FVIRTKEY, 'E', M_EXTRACT }, { FCONTROL | FVIRTKEY, 'B', M_SECTORS }, { FCONTROL | FVIRTKEY, 'U', M_UNPACK }, { FCONTROL | FVIRTKEY, 'D', M_DISASM }, { FCONTROL | FVIRTKEY, 'F', M_FOCUSFIND }, { FCONTROL | FVIRTKEY, 'I', M_ICON }, { FCONTROL | FVIRTKEY, 'R', M_FREAD }, { FCONTROL | FVIRTKEY, 'W', M_FCHANGES }, { FVIRTKEY, VK_F5, M_TEST }, { FVIRTKEY, VK_F9, M_PREVIEW }, { FVIRTKEY, VK_F3, M_HEX }, { FVIRTKEY, VK_F4, M_TEXT }, { FVIRTKEY, VK_F7, M_MKDIR }, { FALT | FVIRTKEY, VK_RETURN, M_PROPS } };
    HACCEL hk = CreateAcceleratorTable(k, sizeof k / sizeof *k); MSG m;
    while (GetMessageW(&m, 0, 0, 0) > 0) { if (m.message == WM_KEYDOWN && ((m.wParam == 'S' && GetKeyState(VK_CONTROL) < 0) || m.wParam == VK_F5) && IsWindowEnabled(wnd)) SetFocus(lst);   // finishes a rename first
        wchar_t cl[16] = L""; GetClassNameW(GetFocus(), cl, 16); if (!_wcsicmp(cl, L"Edit") || !TranslateAccelerator(wnd, hk, &m)) { if (m.message == WM_KEYDOWN && m.wParam == VK_TAB) { HWND o[] = { lst, tree, epath, efind }; int at = 0; for (int i = 0; i < 4; i++) if (GetFocus() == o[i]) at = i; at = (at + (GetKeyState(VK_SHIFT) < 0 ? 3 : 1)) % 4; SetFocus(o[at]); if (at > 1) SendMessage(o[at], EM_SETSEL, 0, -1); continue; } TranslateMessage(&m); DispatchMessageW(&m); } }
    OleUninitialize(); return 0;
}
