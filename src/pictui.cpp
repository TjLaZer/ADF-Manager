// The "make an IFF picture" window, and reading PNG, JPEG, GIF and BMP through Windows
#include "main.h"
#include "pictui.h"
#include <objidl.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
bool loadWindowsPicture(const Bytes &d, Picture &p) {
    ULONG_PTR tok; Gdiplus::GdiplusStartupInput in; if (d.empty() || Gdiplus::GdiplusStartup(&tok, &in, 0) != Gdiplus::Ok) return false; bool ok = false; HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, d.size()); memcpy(GlobalLock(g), d.data(), d.size()); GlobalUnlock(g); IStream *s = 0;
    if (CreateStreamOnHGlobal(g, TRUE, &s) == S_OK) {
        { Gdiplus::Bitmap b(s); if (b.GetLastStatus() == Gdiplus::Ok && b.GetWidth() && b.GetHeight() && b.GetWidth() <= 20000 && b.GetHeight() <= 20000) {
            UINT z = b.GetPropertyItemSize(PropertyTagOrientation); if (z) { std::vector<char> q(z); Gdiplus::PropertyItem *it = (Gdiplus::PropertyItem *)&q[0]; if (b.GetPropertyItem(PropertyTagOrientation, z, it) == Gdiplus::Ok && it->length >= 2) { int o = *(WORD *)it->value; b.RotateFlip(o == 3 ? Gdiplus::Rotate180FlipNone : o == 6 ? Gdiplus::Rotate90FlipNone : o == 8 ? Gdiplus::Rotate270FlipNone : Gdiplus::RotateNoneFlipNone); } }
            double k = max(1.0, max(b.GetWidth(), b.GetHeight()) / 1920.0); int w = max(1, (int)(b.GetWidth() / k)), h = max(1, (int)(b.GetHeight() / k)); Gdiplus::Bitmap t(w, h, PixelFormat32bppRGB); { Gdiplus::Graphics g2(&t); g2.Clear(Gdiplus::Color(255, 0, 0, 0)); g2.SetInterpolationMode(k > 1 ? Gdiplus::InterpolationModeHighQualityBicubic : Gdiplus::InterpolationModeNearestNeighbor); g2.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g2.DrawImage(&b, Gdiplus::Rect(0, 0, w, h), 0, 0, b.GetWidth(), b.GetHeight(), Gdiplus::UnitPixel); }
            Gdiplus::BitmapData bd; Gdiplus::Rect r(0, 0, w, h); if (t.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppRGB, &bd) == Gdiplus::Ok) { p.w = w; p.h = h; p.sx = p.sy = 1; p.px.resize((size_t)w * h); for (int y = 0; y < h; y++) { const u32 *q = (const u32 *)((const char *)bd.Scan0 + y * bd.Stride); for (int x = 0; x < w; x++) p.px[(size_t)y * w + x] = q[x] & 0xffffff; } t.UnlockBits(&bd); const char *n = windowsPicture(d); wchar_t i[80]; swprintf(i, 80, L"%d x %d", (int)b.GetWidth(), (int)b.GetHeight()); std::string u; narrow(i, u); p.info = std::string(n ? n : "Windows") + ", " + u; ok = true; } } }
        s->Release(); } else GlobalFree(g);
    Gdiplus::GdiplusShutdown(tok); return ok;
}
bool anyPicture(const Bytes &d, const std::string &name, Picture &p, std::string &err) { if (loadIlbm(d, p, err)) return true; std::string e; if (windowsPicture(d)) { if (loadWindowsPicture(d, p)) return true; err = "Windows cannot read this picture."; return false; } if (loadSt(d, name, p, e)) return true; if (d.size() < 4 || memcmp(&d[0], "FORM", 4)) err = e; return false; }
static struct { const Picture *src; Picture out; IffOptions *o; IffAsk *a; Bytes iff; WS name; RECT box; } D;
static void remake(HWND w) {
    D.o->size = SendDlgItemMessageW(w, IDC_PSIZE, CB_GETCURSEL, 0, 0); D.o->colors = SendDlgItemMessageW(w, IDC_PCOL, CB_GETCURSEL, 0, 0); D.o->fit = SendDlgItemMessageW(w, IDC_PFIT, CB_GETCURSEL, 0, 0); D.o->dither = IsDlgButtonChecked(w, IDC_PDITH) != 0; EnableWindow(GetDlgItem(w, IDC_PFIT), D.o->size != 0);
    HCURSOR c = SetCursor(LoadCursor(0, IDC_WAIT)); std::string e; WS t; if (makeIff(*D.src, *D.o, D.iff, e) && loadIlbm(D.iff, D.out, e)) { wchar_t b[60]; swprintf(b, 60, L", %.1f KB", D.iff.size() / 1024.0); t = wide(D.out.info) + b; } else { D.iff.clear(); D.out = Picture(); t = wide(e); } if (iffColors[D.o->colors].aga) t += L". Needs an AGA Amiga"; else if (D.out.w > 400 && iffColors[D.o->colors].planes > 4) t += L". Needs AGA at this size"; SetDlgItemTextW(w, IDC_TEXT, t.c_str()); InvalidateRect(w, &D.box, FALSE); EnableWindow(GetDlgItem(w, IDYES), !D.iff.empty()); SetCursor(c);
}
static INT_PTR CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM) {
    if (m == WM_INITDIALOG) {
        SetWindowTextW(w, (L"Amiga IFF picture from " + D.name).c_str()); for (int i = 0; i < iffSizeCount; i++) SendDlgItemMessageW(w, IDC_PSIZE, CB_ADDSTRING, 0, (LPARAM)wide(iffSizes[i].name).c_str()); for (int i = 0; i < iffColorCount; i++) SendDlgItemMessageW(w, IDC_PCOL, CB_ADDSTRING, 0, (LPARAM)wide(iffColors[i].name).c_str());
        const wchar_t *f[] = { L"Keep its shape, show all of it", L"Fill the screen, trim the edges", L"Stretch to the whole screen" }; for (int i = 0; i < 3; i++) SendDlgItemMessageW(w, IDC_PFIT, CB_ADDSTRING, 0, (LPARAM)f[i]); SendDlgItemMessageW(w, IDC_PSIZE, CB_SETCURSEL, D.o->size, 0); SendDlgItemMessageW(w, IDC_PCOL, CB_SETCURSEL, D.o->colors, 0); SendDlgItemMessageW(w, IDC_PFIT, CB_SETCURSEL, D.o->fit, 0); CheckDlgButton(w, IDC_PDITH, D.o->dither);
        if (!D.a->adding) { SetDlgItemTextW(w, IDYES, L"&Convert"); ShowWindow(GetDlgItem(w, IDNO), SW_HIDE); ShowWindow(GetDlgItem(w, IDC_PALWAYS), SW_HIDE); } if (!D.a->many) ShowWindow(GetDlgItem(w, IDC_PALL), SW_HIDE); else CheckDlgButton(w, IDC_PALL, 1);
        HWND s = GetDlgItem(w, IDC_PVIEW); GetWindowRect(s, &D.box); MapWindowPoints(0, w, (POINT *)&D.box, 2); ShowWindow(s, SW_HIDE); remake(w); return TRUE; }
    if (m == WM_PAINT) { PAINTSTRUCT ps; HDC h = BeginPaint(w, &ps); int W = D.box.right - D.box.left, H = D.box.bottom - D.box.top; HDC dc = CreateCompatibleDC(h); HBITMAP b = CreateCompatibleBitmap(h, W, H); HGDIOBJ o = SelectObject(dc, b); RECT r = { 0, 0, W, H }; HBRUSH k = CreateSolidBrush(RGB(205, 210, 217)); FillRect(dc, &r, k); DeleteObject(k); if (D.out.w) { double sh = D.o->size ? 4.0 / 3 : (double)D.out.w * D.out.sx / (D.out.h * D.out.sy); int pw = W, ph = (int)(W / sh); if (ph > H) { ph = H; pw = (int)(H * sh); } RECT q = { (W - pw) / 2, (H - ph) / 2, (W - pw) / 2 + max(pw, 1), (H - ph) / 2 + max(ph, 1) }; drawPicture(dc, q, D.out); } BitBlt(h, D.box.left, D.box.top, W, H, dc, 0, 0, SRCCOPY); SelectObject(dc, o); DeleteObject(b); DeleteDC(dc); EndPaint(w, &ps); return TRUE; }
    if (m != WM_COMMAND) return FALSE; int id = LOWORD(a), n = HIWORD(a); if (((id == IDC_PSIZE || id == IDC_PCOL || id == IDC_PFIT) && n == CBN_SELCHANGE) || id == IDC_PDITH) { remake(w); return TRUE; }
    if (id == IDYES || id == IDNO || id == IDCANCEL) { D.a->all = IsDlgButtonChecked(w, IDC_PALL) != 0; D.a->always = IsDlgButtonChecked(w, IDC_PALWAYS) != 0; EndDialog(w, id); return TRUE; } return FALSE;
}
int iffDialog(HWND p, const WS &name, const Picture &src, IffAsk &ask, IffOptions &o, Bytes &iff) { D.src = &src; D.o = &o; D.a = &ask; D.name = name; D.iff.clear(); int r = DialogBoxW(inst, MAKEINTRESOURCEW(IDD_PICT), p, proc); iff.swap(D.iff); D.out = Picture(); return r; }
