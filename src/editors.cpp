// Text editor and hex / sector editor windows
#include "main.h"
#include "safety.h"
#include <stdio.h>
#include <algorithm>
// ---------------------------------------------------------------- text
static WS toWin(const Bytes &d) {
    WS w; w.reserve(d.size() + d.size() / 20);
    for (size_t i = 0; i < d.size(); i++) { if (d[i] == '\n' && (!i || d[i - 1] != '\r')) w += L'\r'; w += (wchar_t)d[i]; } return w;
}
bool textFits(const Bytes &d) {                 // text that survives the edit box unchanged?
    if (d.size() > 400000) return false;
    size_t odd = 0, lf = 0, cr = 0;
    for (size_t i = 0; i < d.size(); i++) { if (d[i] == 10) lf++; if (d[i] == 13) { if (i + 1 == d.size() || d[i + 1] != 10) return false; cr++; } }
    if (cr && cr != lf) return false;           // mixed line ends would not come back the same
    for (size_t i = 0; i < d.size(); i++) { u8 c = d[i]; if (!c) return false; odd += (c < 32 && c != 10 && c != 13 && c != 9 && c != 27 && c != 12) || c == 127; }
    return odd * 50 <= d.size();
}
struct TextWin { HWND w, ed; Bytes *d; bool saved, ro, crlf; WS title, find; };
static bool textStore(TextWin *t) {
    int n = GetWindowTextLengthW(t->ed); WS s(n + 1, 0); GetWindowTextW(t->ed, &s[0], n + 1); s.resize(n);
    Bytes o; o.reserve(n); int bad = 0;
    for (int i = 0; i < n; i++) {
        wchar_t c = s[i]; if (c == '\r') continue; if (c == '\n' && t->crlf) o.push_back('\r');
        switch (c) { case 0x2018: case 0x2019: c = '\''; break; case 0x201c: case 0x201d: c = '"'; break; case 0x2013: case 0x2014: c = '-'; break; }
        if (c > 255) { c = '?'; bad++; } o.push_back((u8)c);
    }
    if (bad) { wchar_t m[200]; swprintf(m, 200, L"%d character(s) do not exist on the Amiga and will be saved as \"?\".\n\nSave anyway?", bad);
        if (say(t->w, m, MB_ICONWARNING | MB_OKCANCEL) != IDOK) return false; }
    *t->d = o; t->saved = true; SendMessage(t->ed, EM_SETMODIFY, 0, 0); return true;
}
static void textFind(TextWin *t, bool ask) {
    if (ask || t->find.empty()) if (!input(t->w, L"Find", L"Text to find:", t->find, 200) || t->find.empty()) return;
    int n = GetWindowTextLengthW(t->ed); WS s(n + 1, 0), f = t->find; GetWindowTextW(t->ed, &s[0], n + 1); s.resize(n); CharLowerBuffW(&s[0], n); CharLowerBuffW(&f[0], f.size());
    DWORD a, b; SendMessage(t->ed, EM_GETSEL, (WPARAM)&a, (LPARAM)&b); size_t p = s.find(f, b); if (p == WS::npos) p = s.find(f); if (p == WS::npos) { say(t->w, L"Not found."); return; } SendMessage(t->ed, EM_SETSEL, p, p + f.size()); SendMessage(t->ed, EM_SCROLLCARET, 0, 0);
}
static LRESULT CALLBACK textProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    TextWin *t = (TextWin *)GetWindowLongPtr(w, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCT *)b)->lpCreateParams); return 0;
    case WM_SIZE: if (t && t->ed) MoveWindow(t->ed, 0, 0, LOWORD(b), HIWORD(b), TRUE); return 0;
    case WM_SETFOCUS: if (t) SetFocus(t->ed); return 0;
    case WM_CTLCOLORSTATIC: SetBkColor((HDC)a, GetSysColor(COLOR_WINDOW)); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_COMMAND:
        if (LOWORD(a) == E_SAVE && !t->ro) { if (textStore(t)) DestroyWindow(w); }
        if (LOWORD(a) == E_CLOSE) SendMessage(w, WM_CLOSE, 0, 0);
        if (LOWORD(a) == M_ALL) SendMessage(t->ed, EM_SETSEL, 0, -1);
        if (LOWORD(a) == E_FIND || LOWORD(a) == E_NEXT) textFind(t, LOWORD(a) == E_FIND);
        if (LOWORD(a) == E_EXPORT) { int n = GetWindowTextLengthW(t->ed); WS s(n + 1, 0); GetWindowTextW(t->ed, &s[0], n + 1); Bytes o; for (int i = 0; i < n; i++) o.push_back(s[i] > 255 ? '?' : (u8)s[i]); saveBytes(w, L"Save as a Windows text file", L"Text files (*.txt)\0*.txt\0All files\0*.*\0", L"txt", t->title + L".txt", o); }
        return 0;
    case WM_CLOSE:
        if (!t->ro && SendMessage(t->ed, EM_GETMODIFY, 0, 0)) {
            int r = say(w, L"Keep the changes to this file?", MB_ICONQUESTION | MB_YESNOCANCEL);
            if (r == IDCANCEL || (r == IDYES && !textStore(t))) return 0;
        }
        DestroyWindow(w); return 0;
    }
    return DefWindowProc(w, m, a, b);
}
static void center(HWND p, HWND w) {
    RECT a, b; GetWindowRect(p, &a); GetWindowRect(w, &b);
    int x = (a.left + a.right - (b.right - b.left)) / 2, y = (a.top + a.bottom - (b.bottom - b.top)) / 2;
    SetWindowPos(w, 0, std::max(x, 0), std::max(y, 0), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}
static HWND makeWin(HWND p, const wchar_t *cls, WNDPROC pr, const WS &title, int cx, int cy, HMENU mn, void *arg) {
    WNDCLASSW c = {}; c.lpfnWndProc = pr; c.hInstance = inst; c.lpszClassName = cls; c.hCursor = LoadCursor(0, IDC_ARROW);
    c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.hIcon = LoadIcon(inst, MAKEINTRESOURCE(IDI_APP)); RegisterClassW(&c);
    HWND w = CreateWindowExW(0, cls, title.c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, cx, cy, p, mn, inst, arg);
    center(p, w); return w;
}
bool textEdit(HWND p, const WS &title, Bytes &d, bool ro) {
    TextWin t = {}; t.d = &d; t.ro = ro; t.title = title; t.crlf = std::find(d.begin(), d.end(), 13) != d.end(); HMENU mb = CreateMenu(), f = CreatePopupMenu(), e = CreatePopupMenu();
    AppendMenuW(f, ro ? MF_GRAYED : 0, E_SAVE, L"&Save to disk image and close\tCtrl+S"); AppendMenuW(f, 0, E_EXPORT, L"Save as Windows &text file..."); AppendMenuW(f, 0, E_CLOSE, L"&Close\tEsc");
    AppendMenuW(e, 0, E_FIND, L"&Find...\tCtrl+F"); AppendMenuW(e, 0, E_NEXT, L"Find &next\tF3"); AppendMenuW(e, 0, M_ALL, L"Select &all\tCtrl+A");
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)e, L"&Edit");
    t.w = makeWin(p, L"AdfText", guarded<textProc>, title + (ro ? L" (read only)" : L"") + WS(L" - Text"), PX(ro ? 900 : 760), PX(ro ? 600 : 540), mb, &t);
    t.ed = CreateWindowExW(0, L"EDIT", 0, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL | (ro ? ES_READONLY : 0), 0, 0, 10, 10, t.w, (HMENU)1, inst, 0);
    SendMessage(t.ed, WM_SETFONT, (WPARAM)mono, 0); SendMessage(t.ed, EM_SETLIMITTEXT, 0x7ffffffe, 0); int tab = 32; SendMessage(t.ed, EM_SETTABSTOPS, 1, (LPARAM)&tab);
    SetWindowTextW(t.ed, toWin(d).c_str()); SendMessage(t.ed, EM_SETMODIFY, 0, 0);
    ACCEL ac[] = { { FCONTROL | FVIRTKEY, 'S', E_SAVE }, { FVIRTKEY, VK_ESCAPE, E_CLOSE }, { FCONTROL | FVIRTKEY, 'A', M_ALL }, { FCONTROL | FVIRTKEY, 'F', E_FIND }, { FVIRTKEY, VK_F3, E_NEXT } };
    HACCEL h = CreateAcceleratorTable(ac, 5); RECT r; GetClientRect(t.w, &r); MoveWindow(t.ed, 0, 0, r.right, r.bottom, TRUE);
    ShowWindow(t.w, SW_SHOW); SetFocus(t.ed); runModal(p, t.w, h); DestroyAcceleratorTable(h); return t.saved;
}
// ---------------------------------------------------------------- hex
struct HexWin {
    HWND w, st; Bytes *out; Bytes d, orig; bool disk, ro, saved, asc, low; size_t cur; int top, cw, ch, rows; WS lastFind;
    std::vector<std::pair<size_t, Bytes> > undo;
};
static int blk(HexWin *t) { return t->cur / 512; }
static void hexScroll(HexWin *t) {
    SCROLLINFO s = { sizeof s, SIF_ALL }; s.nMax = (int)((t->d.size() + 15) / 16) - 1; s.nPage = t->rows; s.nPos = t->top; SetScrollInfo(t->w, SB_VERT, &s, TRUE);
}
static void hexStatus(HexWin *t) {
    wchar_t s[200]; u8 v = t->d.empty() ? 0 : t->d[t->cur]; int n;
    if (t->disk) { int spt = t->d.size() >= 1802240 ? 22 : 11, b = blk(t);
        n = swprintf(s, 200, L"  Block %d (cylinder %d, side %d, sector %d) + $%03X", b, b / spt / 2, b / spt % 2, b % spt, (int)(t->cur % 512)); }
    else n = swprintf(s, 200, L"  Offset $%X (%d) of %d", (int)t->cur, (int)t->cur, (int)t->d.size());
    swprintf(s + n, 200 - n, L"    Value $%02X = %d%ls", v, v, t->d != t->orig ? L"    Changed" : L""); SetWindowTextW(t->st, s);
}
static void hexGo(HexWin *t, long long p, bool centre = false) {
    if (t->d.empty()) return; p = std::max(0LL, std::min(p, (long long)t->d.size() - 1)); t->cur = p; t->low = false; int r = p / 16, mx = std::max(0, (int)((t->d.size() + 15) / 16) - t->rows);
    if (r < t->top || r >= t->top + t->rows) t->top = centre ? r - t->rows / 3 : r < t->top ? r : r - t->rows + 1;
    t->top = std::max(0, std::min(t->top, mx)); hexScroll(t); hexStatus(t); InvalidateRect(t->w, 0, FALSE);
}
static void hexPut(HexWin *t, size_t at, const Bytes &v) {
    t->undo.push_back(std::make_pair(at, Bytes(t->d.begin() + at, t->d.begin() + at + v.size()))); std::copy(v.begin(), v.end(), t->d.begin() + at);
}
#define COLH(i) ((10 + (i) * 3 + ((i) >= 8)) * t->cw)
#define COLA(i) ((61 + (i)) * t->cw)
static void hexPaint(HexWin *t) {
    PAINTSTRUCT ps; HDC dc = BeginPaint(t->w, &ps); RECT c; GetClientRect(t->w, &c); HDC m = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, c.right, c.bottom);
    HGDIOBJ ob = SelectObject(m, bm), of = SelectObject(m, mono); FillRect(m, &c, GetSysColorBrush(COLOR_WINDOW)); SetBkMode(m, TRANSPARENT);
    COLORREF tx = GetSysColor(COLOR_WINDOWTEXT);
    for (int r = 0; r <= t->rows; r++) {
        size_t o = (size_t)(t->top + r) * 16; if (o >= t->d.size()) break; int y = r * t->ch + 2; wchar_t s[32];
        if (t->disk && o % 512 == 0) { HPEN pn = CreatePen(PS_SOLID, 1, RGB(170, 185, 210)); HGDIOBJ op = SelectObject(m, pn); MoveToEx(m, 0, y, 0); LineTo(m, c.right, y); SelectObject(m, op); DeleteObject(pn); }
        SetTextColor(m, RGB(70, 100, 160)); TextOutW(m, t->cw, y, s, t->disk ? swprintf(s, 32, L"%4d:%03X", (int)(o / 512), (int)(o % 512)) : swprintf(s, 32, L"%08X", (int)o));
        for (int i = 0; i < 16 && o + i < t->d.size(); i++) {
            u8 v = t->d[o + i]; bool here = o + i == t->cur, chg = v != t->orig[o + i];
            for (int k = 0; k < 2; k++) {
                int x = k ? COLA(i) : COLH(i); SetTextColor(m, chg ? RGB(200, 30, 30) : v || k == 0 ? tx : RGB(160, 160, 160)); if (!k && !v && !chg) SetTextColor(m, RGB(150, 150, 150));
                if (here) { bool act = (k == 1) == t->asc; RECT q = { x, y, x + t->cw * (k ? 1 : 2), y + t->ch }; FillRect(m, &q, GetSysColorBrush(act ? COLOR_HIGHLIGHT : COLOR_BTNFACE)); if (act) SetTextColor(m, GetSysColor(COLOR_HIGHLIGHTTEXT)); }
                if (k) { s[0] = (v >= 32 && v < 127) || v >= 161 ? v : L'.'; TextOutW(m, x, y, s, 1); } else TextOutW(m, x, y, s, swprintf(s, 32, L"%02X", v));
            }
        }
    }
    BitBlt(dc, 0, 0, c.right, c.bottom, m, 0, 0, SRCCOPY); SelectObject(m, of); SelectObject(m, ob); DeleteObject(bm); DeleteDC(m); EndPaint(t->w, &ps);
}
static void hexFind(HexWin *t, bool ask) {
    if (ask || t->lastFind.empty()) if (!input(t->w, L"Find", L"Text to find, or hex bytes starting with $ (for example $4E 75):", t->lastFind, 200) || t->lastFind.empty()) return;
    Bytes n; bool hex = t->lastFind[0] == '$';
    if (hex) { std::string h; for (size_t i = 1; i < t->lastFind.size(); i++) if (iswxdigit(t->lastFind[i])) h += (char)t->lastFind[i];
        if (h.empty() || h.size() % 2) { say(t->w, L"Type whole bytes, two hex digits each.", MB_ICONWARNING); return; }
        for (size_t i = 0; i < h.size(); i += 2) n.push_back(strtol(h.substr(i, 2).c_str(), 0, 16)); }
    else { std::string s; narrow(t->lastFind, s); n.assign(s.begin(), s.end()); }
    size_t z = t->d.size();
    for (size_t k = 1; k <= z; k++) {           // text ignores case; wraps round to the start
        size_t p = (t->cur + k) % z, i = 0; if (p + n.size() > z) continue;
        for (; i < n.size(); i++) { int a = t->d[p + i], b = n[i]; if (!hex) { if (a < 128) a = tolower(a); if (b < 128) b = tolower(b); } if (a != b) break; }
        if (i == n.size()) { t->asc = !hex; hexGo(t, p, true); return; }
    }
    say(t->w, L"Not found.");
}
static void hexKeep(HexWin *t) { *t->out = t->d; t->saved = t->d != t->orig; DestroyWindow(t->w); }
static LRESULT CALLBACK hexProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    HexWin *t = (HexWin *)GetWindowLongPtr(w, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCT *)b)->lpCreateParams); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: hexPaint(t); return 0;
    case WM_SIZE: { if (!t || !t->st) return 0; RECT r; int h = t->ch + PX(6); GetClientRect(w, &r); MoveWindow(t->st, 0, r.bottom - h, r.right, h, TRUE); t->rows = std::max(1, (int)(r.bottom - h - 2) / t->ch); hexGo(t, t->cur); return 0; }
    case WM_MOUSEWHEEL: case WM_VSCROLL: {
        SCROLLINFO s = { sizeof s, SIF_ALL }; GetScrollInfo(w, SB_VERT, &s); int p = t->top;
        if (m == WM_MOUSEWHEEL) p -= GET_WHEEL_DELTA_WPARAM(a) / 40;
        else switch (LOWORD(a)) { case SB_LINEUP: p--; break; case SB_LINEDOWN: p++; break; case SB_PAGEUP: p -= t->rows; break; case SB_PAGEDOWN: p += t->rows; break; case SB_THUMBTRACK: case SB_THUMBPOSITION: p = s.nTrackPos; }
        t->top = std::max(0, std::min(p, (int)((t->d.size() + 15) / 16) - t->rows)); hexScroll(t); InvalidateRect(w, 0, FALSE); return 0; }
    case WM_LBUTTONDOWN: {
        SetFocus(w); int x = GET_X_LPARAM(b), r = (GET_Y_LPARAM(b) - 2) / t->ch; size_t o = (size_t)(t->top + r) * 16;
        for (int i = 0; i < 16; i++) { bool h = x >= COLH(i) - t->cw / 2 && x < COLH(i) + t->cw * 5 / 2, c = x >= COLA(i) && x < COLA(i + 1); if ((h || c) && o + i < t->d.size()) { t->asc = c; hexGo(t, o + i); break; } }
        return 0; }
    case WM_KEYDOWN: {
        long long c = t->cur; bool ct = GetKeyState(VK_CONTROL) < 0;
        switch (a) { case VK_LEFT: c--; break; case VK_RIGHT: c++; break; case VK_UP: c -= 16; break; case VK_DOWN: c += 16; break;
        case VK_PRIOR: c -= ct && t->disk ? 512 : t->rows * 16; break; case VK_NEXT: c += ct && t->disk ? 512 : t->rows * 16; break;
        case VK_HOME: c = ct ? 0 : c & ~15; break; case VK_END: c = ct ? (long long)t->d.size() - 1 : c | 15; break; case VK_TAB: t->asc = !t->asc; break; default: return 0; }
        if (a == VK_UP && c < 0) c = t->cur; if (a == VK_DOWN && c >= (long long)t->d.size()) c = t->cur;
        hexGo(t, c); return 0; }
    case WM_CHAR: {
        if (t->ro || t->d.empty() || a < 32 || a > 255 || a == 127) return 0; u8 v = t->d[t->cur];
        if (t->asc) { hexPut(t, t->cur, Bytes(1, (u8)a)); hexGo(t, t->cur + 1); }
        else { int h = a >= '0' && a <= '9' ? a - '0' : (a | 32) >= 'a' && (a | 32) <= 'f' ? (a | 32) - 'a' + 10 : -1; if (h < 0) { MessageBeep(0); return 0; }
            bool lo = t->low; hexPut(t, t->cur, Bytes(1, lo ? (v & 0xf0) | h : (v & 15) | h << 4)); if (lo) hexGo(t, t->cur + 1); else { hexGo(t, t->cur); t->low = true; } }
        return 0; }
    case WM_COMMAND: switch (LOWORD(a)) {
        case E_SAVE: if (!t->ro) hexKeep(t); break;
        case E_CLOSE: SendMessage(w, WM_CLOSE, 0, 0); break;
        case E_FIND: hexFind(t, true); break; case E_NEXT: hexFind(t, false); break;
        case E_UNDO: if (!t->undo.empty()) { size_t p = t->undo.back().first; Bytes v = t->undo.back().second; std::copy(v.begin(), v.end(), t->d.begin() + p); t->undo.pop_back(); hexGo(t, p, true); } break;
        case E_DIS: { size_t p = t->cur & ~(size_t)1, n = std::min(t->d.size() - std::min(p, t->d.size()), (size_t)16384); if (n < 2) break; wchar_t s[100]; if (t->disk) swprintf(s, 100, L"Code from block %d + $%03X", (int)(p / 512), (int)(p % 512)); else swprintf(s, 100, L"Code from offset $%X", (int)p); listing(w, s, disasm(&t->d[p], n, p, false)); break; }
        case E_GOTO: { WS v; if (!input(w, L"Go to", t->disk ? L"Block number (880 is the root block on a standard disk):" : L"Offset (decimal, or hex starting with $):", v, 12)) break;
            wchar_t *e; const wchar_t *q = v.c_str(); long long n = *q == '$' ? wcstoul(q + 1, &e, 16) : wcstoul(q, &e, 10); if (v.empty() || *e) { say(w, L"That is not a number.", MB_ICONWARNING); break; }
            if (t->disk) n *= 512;
            if (n >= (long long)t->d.size()) { say(w, L"That is past the end.", MB_ICONWARNING); break; }
            hexGo(t, n); t->top = std::min((int)(n / 16), std::max(0, (int)((t->d.size() + 15) / 16) - t->rows)); hexGo(t, n); break; }
        case E_SUM: { if (t->ro || !t->disk) break; Adf x; if (!x.load(t->d)) break; int k = blk(t); if (k >= x.nb) break;
            u32 ty = k < 2 ? 0 : t->d[k * 512 + 3];
            if (k >= 2 && ty != 2 && ty != 8 && ty != 16 && say(w, L"This does not look like an AmigaDOS block with a checksum (it may be plain file data).\n\nWrite a checksum anyway?", MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES) break;
            x.fixChecksum(k); int s = k < 2 ? 0 : k * 512; if (x.img != t->d) { hexPut(t, s, Bytes(x.img.begin() + s, x.img.begin() + s + 512)); hexGo(t, t->cur); } else say(w, L"The checksum is already right."); break; }
        } return 0;
    case WM_CLOSE:
        if (!t->ro && t->d != t->orig) { int r = say(w, L"Keep the changes?", MB_ICONQUESTION | MB_YESNOCANCEL); if (r == IDCANCEL) return 0; if (r == IDYES) { hexKeep(t); return 0; } }
        DestroyWindow(w); return 0;
    }
    return DefWindowProc(w, m, a, b);
}
bool hexEdit(HWND p, const WS &title, Bytes &d, bool disk, bool ro) {
    HexWin t = {}; t.out = &d; t.d = t.orig = d; t.disk = disk; t.ro = ro; t.rows = 1;
    HMENU mb = CreateMenu(), f = CreatePopupMenu(), e = CreatePopupMenu();
    AppendMenuW(f, ro ? MF_GRAYED : 0, E_SAVE, L"&Save to disk image and close\tCtrl+S"); AppendMenuW(f, 0, E_CLOSE, L"&Close\tEsc");
    AppendMenuW(e, 0, E_UNDO, L"&Undo\tCtrl+Z"); AppendMenuW(e, 0, E_FIND, L"&Find...\tCtrl+F"); AppendMenuW(e, 0, E_NEXT, L"Find &next\tF3"); AppendMenuW(e, 0, E_GOTO, disk ? L"&Go to block...\tCtrl+G" : L"&Go to offset...\tCtrl+G");
    AppendMenuW(e, 0, E_DIS, L"&Disassemble from here\tCtrl+D"); if (disk) AppendMenuW(e, ro ? MF_GRAYED : 0, E_SUM, L"Fix &checksum of this block\tCtrl+K");
    AppendMenuW(mb, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)e, L"&Edit");
    HDC dc = GetDC(p); HGDIOBJ o = SelectObject(dc, mono); TEXTMETRIC tm; GetTextMetrics(dc, &tm); SelectObject(dc, o); ReleaseDC(p, dc); t.cw = tm.tmAveCharWidth; t.ch = tm.tmHeight;
    t.w = makeWin(p, L"AdfHex", guarded<hexProc>, title + (ro ? L" (read only)" : L"") + (disk ? L" - Sectors" : L" - Hex"), t.cw * 79 + GetSystemMetrics(SM_CXVSCROLL) + PX(20), PX(560), mb, &t);
    SetWindowLongPtr(t.w, GWL_STYLE, GetWindowLongPtr(t.w, GWL_STYLE) | WS_VSCROLL);
    t.st = CreateWindowExW(0, L"STATIC", 0, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX, 0, 0, 1, 1, t.w, 0, inst, 0); SendMessage(t.st, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
    ACCEL ac[] = { { FCONTROL | FVIRTKEY, 'S', E_SAVE }, { FVIRTKEY, VK_ESCAPE, E_CLOSE }, { FCONTROL | FVIRTKEY, 'F', E_FIND }, { FVIRTKEY, VK_F3, E_NEXT }, { FCONTROL | FVIRTKEY, 'G', E_GOTO }, { FCONTROL | FVIRTKEY, 'Z', E_UNDO }, { FCONTROL | FVIRTKEY, 'K', E_SUM }, { FCONTROL | FVIRTKEY, 'D', E_DIS } };
    HACCEL h = CreateAcceleratorTable(ac, 8); RECT r; GetClientRect(t.w, &r); SendMessage(t.w, WM_SIZE, 0, MAKELPARAM(r.right, r.bottom)); ShowWindow(t.w, SW_SHOW); SetFocus(t.w);
    runModal(p, t.w, h); DestroyAcceleratorTable(h); return t.saved;
}
