#include "floppyui.h"
#include "safety.h"
#include <setupapi.h>
#include <algorithm>
// ---------------------------------------------------------------- the serial port
struct ComPort : GwPort {
    HANDLE h = INVALID_HANDLE_VALUE; WS name;
    ~ComPort() { shut(); }
    void shut() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); h = INVALID_HANDLE_VALUE; }
    bool open() {
        h = CreateFileW((L"\\\\.\\" + name).c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
        SetupComm(h, 1 << 17, 1 << 17); COMMTIMEOUTS t = {}; t.ReadTotalTimeoutConstant = 5000; t.WriteTotalTimeoutConstant = 15000; SetCommTimeouts(h, &t); wait = 5000; return true;
    }
    void speed(int baud) { DCB d = { sizeof d }; if (!GetCommState(h, &d)) return; d.BaudRate = baud; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT; d.fBinary = TRUE; d.fParity = d.fOutX = d.fInX = d.fNull = d.fErrorChar = d.fAbortOnError = d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = 0; d.fDtrControl = DTR_CONTROL_ENABLE; d.fRtsControl = RTS_CONTROL_ENABLE; SetCommState(h, &d); }
    void reset() override { PurgeComm(h, PURGE_TXCLEAR | PURGE_TXABORT); speed(10000); speed(9600); PurgeComm(h, PURGE_RXCLEAR | PURGE_RXABORT); }
    bool write(const u8 *p, size_t n) override { while (n) { DWORD k = 0; if (!WriteFile(h, p, std::min(n, (size_t)16384), &k, 0) || !k) return false; p += k; n -= k; } return true; }
    int read(u8 *p, int n, int ms) override {
        if (ms < 1) ms = 1; if (ms != wait) { COMMTIMEOUTS t; GetCommTimeouts(h, &t); t.ReadTotalTimeoutConstant = ms; SetCommTimeouts(h, &t); wait = ms; }
        // wait for one byte, then take what else is there: asking for more than has arrived would wait for all of it
        DWORD k = 0, e; if (!ReadFile(h, p, 1, &k, 0)) return -1; if (!k) return 0; COMSTAT c = {}; int got = 1;
        if (n > 1 && ClearCommError(h, &e, &c) && c.cbInQue) { if (!ReadFile(h, p + 1, std::min((DWORD)(n - 1), c.cbInQue), &k, 0)) return -1; got += k; } return got;
    }
private: int wait = 0;
};
static WS findPort() {                          // the port of a connected Greaseweazle, by its USB identity
    static const GUID ports = { 0x4d36e978, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } }; WS best, second;
    HDEVINFO s = SetupDiGetClassDevsW(&ports, 0, 0, DIGCF_PRESENT); if (s == INVALID_HANDLE_VALUE) return L""; SP_DEVINFO_DATA d = { sizeof d };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(s, i, &d); i++) {
        wchar_t id[512] = L""; if (!SetupDiGetDeviceInstanceIdW(s, &d, id, 511, 0)) continue; CharUpperBuffW(id, wcslen(id)); bool own = wcsstr(id, L"VID_1209&PID_4D69") != 0, shared = wcsstr(id, L"VID_1209&PID_0001\\GW") != 0; if (!own && !shared) continue;
        HKEY k = SetupDiOpenDevRegKey(s, &d, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ); if (k == INVALID_HANDLE_VALUE) continue; wchar_t n[64] = L""; DWORD z = sizeof n - 2; if (!RegQueryValueExW(k, L"PortName", 0, 0, (BYTE *)n, &z) && n[0]) (own ? best : second) = n; RegCloseKey(k); }
    SetupDiDestroyDeviceInfoList(s); return best.empty() ? second : best;
}
static bool connect(ComPort &p, Greaseweazle &g) {
    p.name = getSet(L"FloppyPort"); if (p.name.empty()) p.name = findPort();
    if (p.name.empty()) { g.err = "No Greaseweazle was found.\n\nPlug it into a USB port and try again. If it is plugged in, choose its port in Floppy > Drive setup."; return false; }
    if (!p.open()) { std::string n; narrow(p.name, n); g.err = GetLastError() == ERROR_ACCESS_DENIED ? "The Greaseweazle on " + n + " is in use by another program. Close that program (WinUAE, DiskFlashback, gw...) and try again." : n + " could not be opened. Is the Greaseweazle plugged in?\n\nFloppy > Drive setup chooses another port."; return false; }
    return g.open(&p);
}
static int drive() { return std::max(0, std::min(gwDriveCount - 1, _wtoi(getSet(L"FloppyDrive").c_str()))); }
// ---------------------------------------------------------------- setup
static void keepSetup(HWND w) {
    wchar_t t[64]; GetDlgItemTextW(w, IDC_FPORT, t, 64); WS s = t; while (!s.empty() && s.back() == ' ') s.pop_back(); if (!s.empty() && s[0] == '(') s = L""; CharUpperBuffW(&s[0], s.size()); putSet(L"FloppyPort", s); wchar_t n[16]; swprintf(n, 16, L"%d", std::max(0, (int)SendDlgItemMessage(w, IDC_FDRIVE, CB_GETCURSEL, 0, 0))); putSet(L"FloppyDrive", n);
}
static INT_PTR CALLBACK setupProc(HWND w, UINT m, WPARAM a, LPARAM) {
    static WS oldPort, oldDrive;
    if (m == WM_INITDIALOG) {
        oldPort = getSet(L"FloppyPort"); oldDrive = getSet(L"FloppyDrive"); for (int i = 0; i < gwDriveCount; i++) SendDlgItemMessageW(w, IDC_FDRIVE, CB_ADDSTRING, 0, (LPARAM)wide(gwDrives[i].name).c_str()); SendDlgItemMessage(w, IDC_FDRIVE, CB_SETCURSEL, drive(), 0);
        const wchar_t *au = L"(find it automatically)"; SendDlgItemMessageW(w, IDC_FPORT, CB_ADDSTRING, 0, (LPARAM)au); HKEY k; if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &k)) { for (DWORD i = 0;; i++) { wchar_t n[256], v[64] = L""; DWORD nz = 256, vz = sizeof v - 2; if (RegEnumValueW(k, i, n, &nz, 0, 0, (BYTE *)v, &vz)) break; SendDlgItemMessageW(w, IDC_FPORT, CB_ADDSTRING, 0, (LPARAM)v); } RegCloseKey(k); }
        SetDlgItemTextW(w, IDC_FPORT, oldPort.empty() ? au : oldPort.c_str()); return TRUE; }
    if (m != WM_COMMAND) return FALSE;
    if (LOWORD(a) == IDC_FTEST) {
        keepSetup(w); HCURSOR c = SetCursor(LoadCursor(0, IDC_WAIT)); ComPort p; Greaseweazle g; WS t; bool ok = connect(p, g); if (ok) { wchar_t b[160]; swprintf(b, 160, L"Greaseweazle found on %ls, firmware %d.%d.\n\n", p.name.c_str(), g.major, g.minor); t = b; ok = g.start(drive()); if (ok) { swprintf(b, 160, L"The drive works, and there is a disk in it turning at %.0f rpm.", g.rpm()); t += b; } } if (!ok) t += wide(g.err);
        g.finish(); p.shut(); SetCursor(c); say(w, t, ok ? MB_ICONINFORMATION : MB_ICONWARNING); return TRUE; }
    if (LOWORD(a) == IDOK) { keepSetup(w); EndDialog(w, 1); return TRUE; }
    if (LOWORD(a) == IDCANCEL) { putSet(L"FloppyPort", oldPort); putSet(L"FloppyDrive", oldDrive); EndDialog(w, 0); return TRUE; } return FALSE;
}
bool floppySetup(HWND p) { return DialogBoxW(inst, MAKEINTRESOURCEW(IDD_FLOPPY), p, setupProc) == 1; }
// ---------------------------------------------------------------- the progress window, with a map of the disk
enum { J_READ, J_WRITE, J_CHANGES };
struct Job { int kind; FloppyDisk *d; const Bytes *img; const FloppyDisk *was; std::vector<int> also; Greaseweazle g; bool ok = false; std::string crash; HWND w = 0; u8 state[TRACKS] = {}; int cur = -1; HFONT font = 0; HWND cancel = 0; };
static DWORD WINAPI jobThread(void *v) {
    Job &j = *(Job *)v; ComPort p; j.g.progress = [&](int t, int s) { PostMessageW(j.w, WM_APP, t, s); };
    try { j.ok = connect(p, j.g) && j.g.start(drive()) && (j.kind == J_READ ? j.g.readDisk(*j.d) : j.kind == J_WRITE ? j.g.writeDisk(*j.img) : j.g.writeChanges(*j.was, *j.img, j.also)); } catch (const std::exception &e) { j.ok = false; j.g.err = std::string("Something went wrong: ") + e.what(); }
    j.g.finish(); p.shut(); PostMessageW(j.w, WM_APP + 1, 0, 0); return 0;
}
static LRESULT CALLBACK jobProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    Job *j = (Job *)GetWindowLongPtr(w, GWLP_USERDATA); const int C = PX(19), top = PX(66), x0 = PX(34), x1 = x0 + C * 10 + PX(44);
    if (m == WM_CREATE) { j = (Job *)((CREATESTRUCTW *)b)->lpCreateParams; SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)j); return 0; }
    if (!j) return DefWindowProcW(w, m, a, b);
    if (m == WM_APP) { if (a < TRACKS) { j->state[a] = b; if (b == T_BUSY) j->cur = a; } InvalidateRect(w, 0, FALSE); return 0; }
    if (m == WM_APP + 1) { DestroyWindow(w); return 0; }
    if (m == WM_CLOSE || (m == WM_COMMAND && LOWORD(a) == IDCANCEL)) {
        if (j->g.stop) return 0; if (j->kind != J_READ && j->g.touched && say(w, L"Stop writing?\n\nThe floppy will be left half written, and may not be readable until you write it again.", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES) return 0;
        j->g.stop = true; if (IsWindow(w)) { EnableWindow(j->cancel, FALSE); InvalidateRect(w, 0, FALSE); } return 0; }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC h = BeginPaint(w, &ps); RECT c; GetClientRect(w, &c); HDC dc = CreateCompatibleDC(h); HBITMAP bm = CreateCompatibleBitmap(h, c.right, c.bottom); HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, j->font); FillRect(dc, &c, GetSysColorBrush(COLOR_BTNFACE)); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        int done = 0, bad = 0; for (int i = 0; i < TRACKS; i++) { done += j->state[i] >= T_GOOD; bad += j->state[i] == T_PARTLY || j->state[i] == T_BAD; }
        wchar_t t[200]; if (j->g.stop) wcscpy(t, L"Stopping..."); else if (j->cur < 0) wcscpy(t, L"Starting the drive..."); else swprintf(t, 200, L"%ls track %d, side %d", j->kind == J_READ ? L"Reading" : j->kind == J_CHANGES && !j->g.touched ? L"Making sure it is the same disk:" : L"Writing and checking", j->cur / 2, j->cur & 1);
        RECT r = { PX(14), PX(12), c.right - PX(14), PX(32) }; DrawTextW(dc, t, -1, &r, DT_SINGLELINE | DT_NOPREFIX); if (bad && j->kind == J_READ) { swprintf(t, 200, L"%d track%ls with unreadable sectors", bad, bad == 1 ? L"" : L"s"); DrawTextW(dc, t, -1, &r, DT_SINGLELINE | DT_RIGHT); }
        static const COLORREF col[] = { RGB(214, 219, 227), RGB(47, 111, 196), RGB(58, 158, 84), RGB(232, 163, 23), RGB(202, 52, 40), RGB(168, 178, 192) }; 
        for (int s = 0; s < 2; s++) { int x = s ? x1 : x0; swprintf(t, 200, L"Side %d", s); RECT q = { x, top - PX(24), x + C * 10, top - PX(3) }; DrawTextW(dc, t, -1, &q, DT_SINGLELINE | DT_NOPREFIX);
            for (int k = 0; k < 80; k++) { int st = std::min((int)j->state[k * 2 + s], (int)T_SKIP); RECT b = { x + k % 10 * C, top + k / 10 * C, x + k % 10 * C + C - PX(2), top + k / 10 * C + C - PX(2) }; HBRUSH br = CreateSolidBrush(col[st]); FillRect(dc, &b, br); DeleteObject(br); if (st == T_PARTLY || st == T_BAD) { SetTextColor(dc, st == T_BAD ? RGB(255, 255, 255) : 0); DrawTextW(dc, st == T_BAD ? L"\x00d7" : L"!", -1, &b, DT_SINGLELINE | DT_CENTER | DT_VCENTER); SetTextColor(dc, GetSysColor(COLOR_BTNTEXT)); } }
            for (int k = 0; k < 8; k++) { swprintf(t, 200, L"%d", k * 10); RECT b = { x - PX(26), top + k * C, x - PX(6), top + k * C + C - PX(2) }; DrawTextW(dc, t, -1, &b, DT_SINGLELINE | DT_RIGHT | DT_VCENTER); } }
        r.top = top + C * 8 + PX(14); r.bottom = r.top + PX(24); r.right -= PX(96); swprintf(t, 200, j->kind == J_CHANGES ? L"Only the tracks that need it are written" : L"%d of %d tracks", done, TRACKS); DrawTextW(dc, t, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        BitBlt(h, 0, 0, c.right, c.bottom, dc, 0, 0, SRCCOPY); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc); EndPaint(w, &ps); return 0; }
    return DefWindowProcW(w, m, a, b);
}
std::string floppyReport; std::vector<int> floppyWeak;
static bool runJob2(HWND p, Job &j);
static bool runJob(HWND p, Job &j) {
    bool ok = runJob2(p, j); if (!j.w) return ok; floppyWeak = j.g.weak; SYSTEMTIME t; GetLocalTime(&t); char h[400]; int n[7] = { 0 }; for (int i = 0; i < TRACKS; i++) n[std::min((int)j.state[i], 6)]++;
    snprintf(h, sizeof h, "%s, %04d-%02d-%02d %02d:%02d\nGreaseweazle firmware %d.%d, model %d.%d. Drive %s\nSpeed %.1f rpm (should be close to 300)\n%s\nTracks good: %d, hard to read: %d, bad: %d, not touched: %d\n\n", j.kind == J_READ ? "Read a floppy" : j.kind == J_WRITE ? "Wrote a whole floppy" : "Wrote changes to a floppy", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, j.g.major, j.g.minor, j.g.model, j.g.sub, gwDrives[drive()].name, j.g.rpm(), ok ? "Finished" : "Did not finish:", n[T_GOOD], n[T_PARTLY], n[T_BAD], n[T_SKIP] + n[T_NONE]);
    floppyReport = h; if (!ok) floppyReport += j.g.err + "\n\n"; floppyReport += j.g.log.empty() ? "Every track read at the first try.\n" : "The error is how far pulses are from where they belong. Over 33% is risky.\n\n" + j.g.log; return ok;
}
static bool runJob2(HWND p, Job &j) {
    if (getSet(L"FloppyDrive").empty() && !floppySetup(p)) { j.g.cancelled = true; return false; }     // the first time
    static bool reg; if (!reg) { WNDCLASSW c = {}; c.lpfnWndProc = guarded<jobProc>; c.hInstance = inst; c.lpszClassName = L"AdfFloppy"; c.hCursor = LoadCursor(0, IDC_ARROW); c.hIcon = LoadIcon(inst, MAKEINTRESOURCE(IDI_APP)); RegisterClassW(&c); reg = true; }
    NONCLIENTMETRICSW nc = { sizeof nc }; SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof nc, &nc, 0); j.font = CreateFontIndirectW(&nc.lfMessageFont);
    int W = PX(34 + 190 + 44 + 190 + 18), H = PX(66 + 152 + 52); RECT r = { 0, 0, W, H }, o; DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN; AdjustWindowRect(&r, st, FALSE); GetWindowRect(p, &o); int ww = r.right - r.left, hh = r.bottom - r.top;
    j.w = CreateWindowExW(WS_EX_DLGMODALFRAME, L"AdfFloppy", j.kind == J_READ ? L"Reading floppy" : L"Writing floppy", st, (o.left + o.right - ww) / 2, (o.top + o.bottom - hh) / 2, ww, hh, p, 0, inst, &j);
    j.cancel = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - PX(98), H - PX(40), PX(84), PX(27), j.w, (HMENU)IDCANCEL, inst, 0); SendMessage(j.cancel, WM_SETFONT, (WPARAM)j.font, 0); ShowWindow(j.w, SW_SHOW); SetFocus(j.cancel);
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); HANDLE t = CreateThread(0, 0, jobThread, &j, 0, 0); if (!t) { DestroyWindow(j.w); DeleteObject(j.font); j.g.err = "Windows could not start the work."; return false; }
    runModal(p, j.w, 0); WaitForSingleObject(t, INFINITE); CloseHandle(t); SetThreadExecutionState(ES_CONTINUOUS); DeleteObject(j.font); return j.ok;
}
bool floppyRead(HWND p, FloppyDisk &d) { Job j; j.kind = J_READ; j.d = &d; j.img = 0; j.was = 0; if (runJob(p, j)) return true; if (!j.g.cancelled) say(p, wide(j.g.err), MB_ICONWARNING); return false; }
bool floppyWrite(HWND p, const Bytes &img, const FloppyDisk *was, bool &touched, const std::vector<int> &also) {
    Job j; j.kind = was ? J_CHANGES : J_WRITE; j.d = 0; j.img = &img; j.was = was; j.also = also; bool ok = runJob(p, j); touched = j.g.touched; if (ok) return true;
    WS e = wide(j.g.err); if (j.g.otherDisk) e += L"\n\nPut the right disk back in. To replace the contents of this one, use Floppy > Write this disk to a floppy."; if (touched) e += L"\n\nThe floppy is now only partly written. Your disk is still safe here: write it again, or save it as an ADF."; if (!j.g.cancelled || touched) say(p, e, MB_ICONWARNING); return false;
}
