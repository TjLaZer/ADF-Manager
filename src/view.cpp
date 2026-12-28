// Listing window, picture window and file saving helper
#include "main.h"
#include "safety.h"
#include <commdlg.h>
#include <algorithm>
void listing(HWND p, const WS &title, const std::string &s) { Bytes d(s.begin(), s.end()); textEdit(p, title, d, true); }
bool saveBytes(HWND p, const wchar_t *title, const wchar_t *filter, const wchar_t *ext, WS name, const Bytes &d) {
    for (size_t i = 0; i < name.size(); i++) if (name[i] < 32 || wcschr(L"\\/:*?\"<>|", name[i])) name[i] = '_'; wchar_t t[2048]; wcsncpy(t, name.c_str(), 2047); t[2047] = 0;
    OPENFILENAMEW o = { sizeof o }; o.hwndOwner = p; o.lpstrTitle = title; o.lpstrFilter = filter; o.lpstrFile = t; o.nMaxFile = 2048; o.lpstrDefExt = ext; o.Flags = OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR; if (!GetSaveFileNameW(&o)) return false;
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); DWORD n = 0; bool k = h != INVALID_HANDLE_VALUE && (d.empty() || (WriteFile(h, d.data(), d.size(), &n, 0) && n == d.size())); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!k) say(p, WS(L"Could not write:\n") + t, MB_ICONERROR); return k;
}
void drawPicture(HDC dc, const RECT &r, const Picture &p) {
    BITMAPINFO b = {}; b.bmiHeader.biSize = sizeof b.bmiHeader; b.bmiHeader.biWidth = p.w; b.bmiHeader.biHeight = -p.h; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; int w = r.right - r.left, h = r.bottom - r.top;
    SetStretchBltMode(dc, w < p.w || h < p.h ? HALFTONE : COLORONCOLOR); SetBrushOrgEx(dc, 0, 0, 0); StretchDIBits(dc, r.left, r.top, w, h, 0, 0, p.w, p.h, &p.px[0], &b, DIB_RGB_COLORS, SRCCOPY);
}
struct PicWin { HWND w; const Picture *p; WS title; int zoom; };      // zoom 0: as large as fits
static LRESULT CALLBACK picProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    PicWin *t = (PicWin *)GetWindowLongPtr(w, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: SetWindowLongPtr(w, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCT *)b)->lpCreateParams); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: InvalidateRect(w, 0, FALSE); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT c; GetClientRect(w, &c); int pw = t->p->w * t->p->sx, ph = t->p->h * t->p->sy; double z = t->zoom; if (!t->zoom) { z = std::min((double)c.right / pw, (double)c.bottom / ph); if (z >= 1) z = (int)z; }
        int x = (int)(pw * z), y = (int)(ph * z); RECT r = { (c.right - x) / 2, (c.bottom - y) / 2, 0, 0 }; if (t->zoom) { r.left = std::max(r.left, 0L); r.top = std::max(r.top, 0L); } r.right = r.left + std::max(x, 1); r.bottom = r.top + std::max(y, 1);
        HDC md = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, std::max(c.right, 1L), std::max(c.bottom, 1L)); HGDIOBJ o = SelectObject(md, bm); FillRect(md, &c, (HBRUSH)GetStockObject(DKGRAY_BRUSH)); drawPicture(md, r, *t->p); BitBlt(dc, 0, 0, c.right, c.bottom, md, 0, 0, SRCCOPY); SelectObject(md, o); DeleteObject(bm); DeleteDC(md); EndPaint(w, &ps); return 0; }
    case WM_COMMAND: if (LOWORD(a) == E_CLOSE) DestroyWindow(w); if (LOWORD(a) == E_EXPORT) saveBytes(w, L"Save picture as PNG", L"PNG pictures (*.png)\0*.png\0", L"png", t->title + L".png", toPng(*t->p, true)); if (LOWORD(a) >= E_Z0 && LOWORD(a) <= E_Z0 + 4) { t->zoom = LOWORD(a) - E_Z0; InvalidateRect(w, 0, FALSE); } return 0;
    case WM_LBUTTONDBLCLK: DestroyWindow(w); return 0;
    }
    return DefWindowProc(w, m, a, b);
}
void pictureView(HWND p, const WS &title, const Picture &pic) {
    PicWin t = { 0, &pic, title, 0 }; HMENU mb = CreateMenu(), f = CreatePopupMenu(), z = CreatePopupMenu(); AppendMenuW(f, 0, E_EXPORT, L"&Save as PNG...\tCtrl+S"); AppendMenuW(f, 0, E_CLOSE, L"&Close\tEsc"); AppendMenuW(z, 0, E_Z0, L"&Fit window\t0"); const wchar_t *n[] = { L"&1x\t1", L"&2x\t2", L"&3x\t3", L"&4x\t4" }; for (int i = 0; i < 4; i++) AppendMenuW(z, 0, E_Z0 + 1 + i, n[i]); AppendMenuW(mb, MF_POPUP, (UINT_PTR)f, L"&File"); AppendMenuW(mb, MF_POPUP, (UINT_PTR)z, L"&Zoom");
    WNDCLASSW c = {}; c.style = CS_DBLCLKS; c.lpfnWndProc = guarded<picProc>; c.hInstance = inst; c.lpszClassName = L"AdfPicture"; c.hCursor = LoadCursor(0, IDC_ARROW); c.hIcon = LoadIcon(inst, MAKEINTRESOURCE(IDI_APP)); RegisterClassW(&c);
    RECT wa; SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0); int pw = pic.w * pic.sx, ph = pic.h * pic.sy, k = std::max(1, std::min({ 3, (int)(wa.right - wa.left - PX(60)) / pw, (int)(wa.bottom - wa.top - PX(120)) / ph })); RECT r = { 0, 0, std::max(pw * k, PX(260)), std::max(ph * k, PX(160)) }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, TRUE); int w = std::min(r.right - r.left, wa.right - wa.left), h = std::min(r.bottom - r.top, wa.bottom - wa.top);
    WS cap = title + L" - " + wide(pic.info); t.w = CreateWindowExW(0, c.lpszClassName, cap.c_str(), WS_OVERLAPPEDWINDOW, wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h, p, mb, inst, &t);
    ACCEL ac[8] = { { FVIRTKEY, VK_ESCAPE, E_CLOSE }, { FVIRTKEY, VK_RETURN, E_CLOSE }, { FCONTROL | FVIRTKEY, 'S', E_EXPORT } }; for (int i = 0; i < 5; i++) { ac[3 + i].fVirt = FVIRTKEY; ac[3 + i].key = '0' + i; ac[3 + i].cmd = E_Z0 + i; } HACCEL ha = CreateAcceleratorTable(ac, 8); ShowWindow(t.w, SW_SHOW); SetFocus(t.w); runModal(p, t.w, ha); DestroyAcceleratorTable(ha);
}
