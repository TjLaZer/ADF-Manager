// The icon maker's pictures: crop, scale, glow, copy, swap, move, draw. No windows here. By TjLaZer 2026.
// The functions up to clearBg follow src/iconed.cpp, so that both versions make the same icons.
#pragma once
#ifdef AMIGA
#include "../amiga/disk.h"
#include "../src/icon.h"
#include <functional>
static inline std::string utf8(const std::string &s) { return s; }      // the Amiga's own letters all the way
#else
#include "core.h"
#include "icon.h"
#endif
#include <algorithm>
#include <math.h>
#include <stdlib.h>
struct WheelZoom {                                      // turns wheel, ball and trackpad movement into single zoom steps
    double sum, last, stepped; int turn(double d, bool fine, double t) { if (!d) return 0; if (t - last > .3 || (sum > 0) != (d > 0)) sum = 0; bool fresh = t - last > .3; last = t; sum += fine ? d : d > 0 ? 24 : -24; if ((fabs(sum) < 24 && !(fresh && fabs(sum) >= 1)) || t - stepped < (fine ? .1 : .03)) return 0; int s = sum > 0 ? 1 : -1; sum = 0; stepped = t; return s; }
};
struct IconSource { IconImage src; double cx = 0, cy = 0, cw = 0, ch = 0; int unit = 1; bool exact = false; };
struct IconSnap { IconImage a, b; bool full = false; IconSource s[2]; int look = 0; };
struct IconWork {
    typedef std::string string; enum { GLOW = 4,
#ifdef AMIGA
        UNDOS = 12
#else
        UNDOS = 60
#endif
    };
    AmiIcon ic; IconImage src[2]; double cx[2] = { 0, 0 }, cy[2] = { 0, 0 }, cw[2] = { 0, 0 }, ch[2] = { 0, 0 }; int unit[2] = { 1, 1 }; bool exact[2] = { false, false };
    int cur = 0, look = 2, W = 46, H = 46, cols = 32, side = 46, tool = 0, lastX = 0, lastY = 0, zoom = 0; bool keep = true, prop = true, dither = false, isTall = false, dirty = false, busy = false, own2 = false, painted = false; u32 pen = 0xff000000; std::vector<u32> pal; std::vector<IconSnap> undo; std::string info; std::function<void(const std::string &)> tell;
    static double abs(double v) { return fabs(v); } static int abs(int v) { return v < 0 ? -v : v; }
    template <class T> static T min(T a, T b) { return b < a ? b : a; } template <class T> static T max(T a, T b) { return a < b ? b : a; }
    IconWork() { ic.img[0].w = ic.img[0].h = 46; ic.two = true; }
    void setSize(int w, int h, bool = true) { W = max(8, min(256, w)); H = max(8, min(256, h)); }
    int limit(int v, int lo, int hi) { return max(lo, min(hi, v)); }
    // what the controls do
    void setTall(bool v) { if (v == isTall) return; isTall = v; H = limit(v ? (H + 1) / 2 : H * 2, 8, 256); if (ic.img[0].empty()) ic.img[0].h = H; }
    void setFormat(int f) { ic.format = (IconFormat)f; setTall(f == IF_WB1); if (f != IF_COLOUR && (look == 1 || look == 2)) look = 0; if (f == IF_COLOUR && look == 0) look = 2; resize(); }
    void setLook(int l) { look = l; lookChanged(); bool own = l == 3; if (own || cur) { cur = own; pens(); } if (own) info = "Press Copy to Selected, or load, paste or draw a picture."; }
    void setSide(int s) { side = s; int t = isTall ? 2 : 1; if (ic.format == IF_COLOUR && s >= 64 && cols <= 32) cols = 128; if (src[0].empty()) setSize(s, s / t); else if (!prop) { double w = W, h = H * t, z = s / max(w, h); setSize(max(8, (int)(w * z + .5)), max(8, (int)(h * z / t + .5))); } else keep = true; resize(); }
    void typed(int which, int v) { if (v < (which == 2 ? 2 : 8)) return; if (which == 2) { cols = limit(v, 2, 255); rebuild(); return; } (which ? H : W) = limit(v, 8, 256); resize(which + 1); }
    void setKeep(bool v) { keep = v; if (v) prop = true; resize(); }
    void setProp(bool v) { prop = v; if (!v) { keep = false; if (src[0].empty() && !ic.img[0].empty()) fromIcon(0); } resize(); }
    void back() { if (undo.empty()) return; info = ""; IconSnap s = undo.back(); undo.pop_back(); ic.img[0] = s.a; ic.img[1] = s.b; if (s.full) { look = s.look; for (int k = 0; k < 2; k++) { src[k] = s.s[k].src; cx[k] = s.s[k].cx; cy[k] = s.s[k].cy; cw[k] = s.s[k].cw; ch[k] = s.s[k].ch; unit[k] = s.s[k].unit; exact[k] = s.s[k].exact; } } setSize(ic.img[0].w, ic.img[0].h); side = max(ic.img[0].w, ic.img[0].h * (isTall ? 2 : 1)); second(); pens(); }
    void addPen(u32 c) { pen = c; if (std::find(pal.begin(), pal.end(), c) == pal.end()) pal.push_back(c); }
    bool open(const Bytes &d, std::string &err) {
        AmiIcon i; if (!loadIcon(d, i, err)) return false; ic = i; src[0] = i.img[0]; src[1] = i.two ? i.img[1] : IconImage(); undo.clear(); cur = 0; zoom = 0; isTall = i.format == IF_WB1; unit[0] = unit[1] = isTall ? 2 : 1; exact[0] = exact[1] = true; side = max(i.img[0].w, i.img[0].h * unit[0]); if (!i.img[0].empty()) setSize(i.img[0].w, i.img[0].h); look = i.two ? 3 : 0; for (int k = 0; k < 2; k++) fitCrop(k);
        bool same = ic.sameImages; second(); ic.sameImages = same; if (ic.two && !i.two) ic.two = false; pens(); pen = pal.size() > 1 ? pal[1] : 0xff000000; painted = false; dirty = false; own2 = true; info = utf8(i.info) + ". Edit it, or bring in a new picture."; return true;
    }
    // Two colors in a pattern: 0 plain, 1 checker, 2 a quarter of the second color, 3 three quarters, 4-7 from the first color to the second (down, up, right, left)
    int pattern = 0; u32 pen2 = 0xffffffff;
    u32 inPattern(int x, int y, int l, int t, int w, int h) const { if (!pattern) return pen; if (pattern == 1) return (x + y) & 1 ? pen2 : pen; if (pattern < 4) { bool one = !(y & 1) && (x & 1) == (y >> 1 & 1); return one == (pattern == 2) ? pen2 : pen; }
        static const unsigned char o[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 }; int n = pattern < 6 ? h : w, i = pattern < 6 ? y - t : x - l; if (pattern & 1) i = n - 1 - i; return i * 34 / (n > 1 ? n - 1 : 1) > o[(y & 3) << 2 | (x & 3)] * 2 + 1 ? pen2 : pen; }
    // a fill takes the area of one color, or of a checker of two, so that a pattern can be filled again
    void flood(IconImage &s, int x, int y) {
        u32 from = s.px[y * s.w + x], other = from; auto at = [&](int a, int b, u32 none) { return a < 0 || b < 0 || a >= s.w || b >= s.h ? none : s.px[b * s.w + a]; };
        static const int dx[] = { 1, -1, 0, 0 }, dy[] = { 0, 0, 1, -1 }; int same = 0; for (int i = 0; i < 4; i++) { u32 c = at(x + dx[i], y + dy[i], from); if (c == from) continue; int n = 0; for (int k = 0; k < 4; k++) n += at(x + dx[k], y + dy[k], from) == c; if (n > same) { same = n; other = c; } } bool two = same >= 3; if (same == 2) { int n = 0, m = 0; for (int a = -1; a < 2; a += 2) for (int b = -1; b < 2; b += 2) { if (x + a < 0 || y + b < 0 || x + a >= s.w || y + b >= s.h) continue; m++; n += at(x + a, y + b, 0) == from; } two = m && n == m; }
        auto in = [&](int a, int b) { u32 c = s.px[b * s.w + a]; if (!two) return c == from; if (c != from && c != other) return false; u32 q = c == from ? other : from; int n = 0; for (int i = 0; i < 4; i++) n += at(a + dx[i], b + dy[i], q) == q; return n >= 2; };
        std::vector<unsigned char> hit(s.px.size()); std::vector<int> q; auto put = [&](int a, int b) { if (a < 0 || b < 0 || a >= s.w || b >= s.h || hit[b * s.w + a] || !in(a, b)) return; hit[b * s.w + a] = 1; q.push_back(b * s.w + a); }; put(x, y); if (q.empty()) { hit[y * s.w + x] = 1; q.push_back(y * s.w + x); }
        for (size_t i = 0; i < q.size(); i++) { int a = q[i] % s.w, b = q[i] / s.w; for (int k = 0; k < 4; k++) put(a + dx[k], b + dy[k]); } int l = s.w, t = s.h, r = 0, e = 0; for (int i : q) { int a = i % s.w, b = i / s.w; l = min(l, a); r = max(r, a); t = min(t, b); e = max(e, b); } for (int i : q) s.px[i] = inPattern(i % s.w, i / s.w, l, t, r - l + 1, e - t + 1);
    }
    // x, y: a pixel of the icon. True when the colors have to be shown again (a color was picked)
    bool paint(int x, int y, bool start, bool erase) {
        IconImage &s = ic.img[cur]; if (s.empty() || x < 0 || y < 0 || x >= s.w || y >= s.h) return false; u32 c = erase ? 0 : pen; u32 &p = s.px[y * s.w + x];
        if (tool == 2 && !erase) { addPen(p >> 24 ? p : 0); tool = 0; return true; } if (start) { snap(); if (cur == 1 && look != 3) look = 3; }
        if (tool == 1) { if (!start) return false; int was = pattern; u32 one = pen; if (erase) { pattern = 0; pen = 0; } flood(s, x, y); pattern = was; pen = one; }
        else { if (start) { lastX = x; lastY = y; } int n = max(abs(x - lastX), abs(y - lastY)); for (int i = 0; i <= n; i++) { int a = n ? lastX + (x - lastX) * i / n : x, b = n ? lastY + (y - lastY) * i / n : y; if (a >= 0 && b >= 0 && a < s.w && b < s.h) s.px[b * s.w + a] = !erase && pattern && pattern < 4 ? inPattern(a, b, 0, 0, 1, 1) : c; } lastX = x; lastY = y; } changed(true); return false;
    }
    static IconImage fromPicture(const Picture &p) { IconImage o; o.w = p.w * p.sx; o.h = p.h * p.sy; o.px.resize((size_t)o.w * o.h); u32 *t = o.px.empty() ? 0 : &o.px[0]; for (int y = 0; y < p.h; y++) for (int a = 0; a < p.sy; a++) { const u32 *q = &p.px[(size_t)y * p.w]; for (int x = 0; x < p.w; x++, q++) for (int b = 0; b < p.sx; b++) *t++ = 0xff000000 | *q; } return o; }
    int glowRoom() { return look == 2 ? GLOW : 0; }
    void fitCrop(int k) { this->cx[k] = this->cy[k] = 0; this->cw[k] = this->src[k].w; this->ch[k] = this->src[k].h; }
    void pens() {
        this->pal = iconPalette(this->ic.format); if (this->pal.empty()) { this->pal = iconColors(this->ic.img[this->cur]); if (this->pal.size() > 95) this->pal.resize(95); static const u32 base[] = { 0xff000000, 0xffffffff, 0xff6688bb, 0xffaaaaaa }; for (int i = 0; i < 4; i++) if (this->pal.size() < 12 && std::find(this->pal.begin(), this->pal.end(), base[i]) == this->pal.end()) this->pal.push_back(base[i]); this->pal.insert(this->pal.begin(), 0u); } else this->pal[0] = 0;
        if (this->pen >> 24 && iconPalette(this->ic.format).size() && std::find(this->pal.begin(), this->pal.end(), this->pen) == this->pal.end()) this->pen = this->pal[1];
        if (iconPalette(this->ic.format).size() && std::find(this->pal.begin(), this->pal.end(), this->pen2) == this->pal.end()) this->pen2 = this->pal[this->pal.size() > 2 && this->pal[1] == this->pen ? 2 : 1];
    }
    void second() {                          // the picture Workbench shows while the icon is selected
        int l = look; IconImage &a = this->ic.img[0], &b = this->ic.img[1]; this->ic.two = l > 0; if (l == 0) b = iconInvert(a, this->ic.format); if (l == 1) b = iconDarker(a); if (l == 2) b = iconGlow(a); if (l == 1 || l == 2) iconReduce(b, this->ic.format, 255, false); if (l == 3 && !a.empty() && (b.empty() || b.w != a.w || b.h != a.h)) b = iconScale(b.empty() ? a : b, 0, 0, b.empty() ? a.w : b.w, b.empty() ? a.h : b.h, a.w, a.h);
    }
    void fitSize(int from) {                 // gives the icon the shape of the crop box. from: 0 keep the longest side, 1 width was typed, 2 height was typed
        int t = isTall ? 2 : 1, w = W, h = H; if (from) this->side = max(w, h * t); if (!keep || this->src[0].empty()) return;
        double a = this->cw[0] / (this->ch[0] * this->unit[0]); int m = this->exact[0] ? 0 : 2 * glowRoom(); if (!from) { if (a >= 1) { w = this->side; from = 1; } else { h = (this->side + t - 1) / t; from = 2; } }
        if (from == 1) h = (int)((max(1, w - m)) / a / t + .5) + m; else w = (int)(max(1, h - m) * t * a + .5) + m; if (w > 256 || h > 256) { double z = min(256.0 / w, 256.0 / h); w = (int)(w * z); h = (int)(h * z); } setSize(w, h, false); this->side = max(W, H * t);
    }
    void render(int k) {                     // picture + crop box -> icon, in its own proportions, with room left over staying empty, or stretched to fill the icon
        if (this->src[k].empty()) return; int w = W, h = H, t = isTall ? 2 : 1, m = min(w, h) > 12 ? glowRoom() : 0; double cx = this->cx[k], cy = this->cy[k], cw = this->cw[k], ch = this->ch[k], u = this->unit[k], bx = cx, by = cy, bw = cw, bh = ch; const IconImage &s = this->src[k];
        if (m) { int x0 = s.w, y0 = s.h, x1 = 0, y1 = 0; int ex = min(s.w, (int)ceil(cx + cw)), ey = min(s.h, (int)ceil(cy + ch)); for (int y = (int)cy; y < ey; y++) for (int x = (int)cx; x < ex; x++) if (s.px[(size_t)y * s.w + x] >> 24 >= 128) { x0 = min(x0, x); x1 = max(x1, x + 1); y0 = min(y0, y); y1 = max(y1, y + 1); } if (x1 > x0) { bx = max(cx, (double)x0); by = max(cy, (double)y0); bw = min(cx + cw, (double)x1) - bx; bh = min(cy + ch, (double)y1) - by; } }      // only the visible part has to stay clear of the glow
        double x00 = w / cw, y00 = h * t / (ch * u), xz = min(x00, (w - 2 * m) / bw), yz = min(y00, (h - 2 * m) * t / (bh * u)); if (prop) { x00 = y00 = min(x00, y00); xz = yz = min(x00, min(xz, yz)); }
        int dw = max(1, min(w - 2 * m, (int)(bw * xz + .5))), dh = max(1, min(h - 2 * m, (int)(bh * u * yz / t + .5))); IconImage p = iconScale(s, bx, by, bw, bh, dw, dh), i; i.w = w; i.h = h; i.px.assign((size_t)w * h, 0);
        double mx = (w - cw * x00) / 2 + (bx - cx + bw / 2) * x00, my = (h - ch * u * y00 / t) / 2 + (by - cy + bh / 2) * u * y00 / t; int ax = max(m, min(w - m - dw, (int)floor(mx - dw / 2.0 + .5))), ay = max(m, min(h - m - dh, (int)floor(my - dh / 2.0 + .5))); for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) i.px[(size_t)(ay + y) * w + ax + x] = p.px[(size_t)y * dw + x];
        iconReduce(i, this->ic.format, cols, dither); this->ic.img[k] = i;
    }
    void changed(bool img) { if (this->busy) return; this->dirty = true; if (img) { this->ic.sameImages = false; this->painted = true; } }
    void snap(bool full = false) { IconSnap s; s.a = this->ic.img[0]; s.b = this->ic.img[1]; if (full) { s.full = true; s.look = look; for (int k = 0; k < 2; k++) s.s[k] = IconSource{ this->src[k], this->cx[k], this->cy[k], this->cw[k], this->ch[k], this->unit[k], this->exact[k] }; } this->undo.push_back(s); if (this->undo.size() > UNDOS) this->undo.erase(this->undo.begin()); }
    void rebuild() { if (this->painted && !this->ic.img[0].empty()) snap(); this->painted = false; if (look == 3 && this->src[1].empty() && !this->ic.img[1].empty()) fromIcon(1); render(0); if (look == 3) render(1); second(); pens(); this->dirty = true; this->ic.sameImages = false;  }
    void resize(int from = 0) { fitSize(from); rebuild(); }
    void hint() { const char *t = "Drag on the picture to choose the part you want."; if (look == 2 && !this->src[0].empty()) { bool clear = false; IconImage &s = this->ic.img[0]; int x0, y0, x1, y1; if (iconBounds(s, x0, y0, x1, y1)) for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) clear |= !(s.px[y * s.w + x] >> 24); if (!clear) t = "Click Clear background to make the glow follow the shape."; } info = t; }
    void lookChanged() {
        this->ic.sameImages = false; this->dirty = true; IconImage &a = this->ic.img[0]; int l = look; if (l == 2 && !a.empty() && (this->painted || this->own2)) {       // drawn or opened icon: keep its pixels and add room around them instead
            int x0, y0, x1, y1; if (iconBounds(a, x0, y0, x1, y1)) { int L = max(0, GLOW - x0), T = max(0, GLOW - y0), R = max(0, GLOW - (a.w - x1)), B = max(0, GLOW - (a.h - y1)); if ((L || T || R || B) && a.w + L + R <= 256 && a.h + T + B <= 256) { snap(); IconImage n; n.w = a.w + L + R; n.h = a.h + T + B; n.px.assign(n.w * n.h, 0); for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) n.px[(y + T) * n.w + x + L] = a.px[y * a.w + x]; a = n; this->src[0] = n; this->unit[0] = isTall ? 2 : 1; this->exact[0] = true; fitCrop(0); setSize(n.w, n.h); this->side = max(n.w, n.h * this->unit[0]); } } second(); pens();  }
        else if (!this->painted && !this->own2 && l != 3) resize(); else { second(); pens();  } if (!this->src[0].empty()) hint();
    }
    void useSource(const IconImage &i) { int k = this->cur; if (k == 1) { look = 3; } this->zoom = 0; this->src[k] = i; this->unit[k] = 1; this->exact[k] = false; if (!k) this->own2 = false; if (!this->ic.img[0].w) { this->ic.img[0].w = W; this->ic.img[0].h = H; } fitCrop(k); if (k == 1 && this->src[0].empty()) { this->src[0] = i; this->unit[0] = 1; this->exact[0] = false; fitCrop(0); } resize(); hint(); }
    void copyNormal() {                      // the selected picture becomes the same as the normal one
        if (this->ic.img[0].empty()) { tell("There is no picture to copy yet. Load, paste or draw one first."); return; } snap(true); look = 3; this->ic.img[1] = this->ic.img[0]; this->src[1] = this->src[0]; this->cx[1] = this->cx[0]; this->cy[1] = this->cy[0]; this->cw[1] = this->cw[0]; this->ch[1] = this->ch[0]; this->unit[1] = this->unit[0]; this->exact[1] = this->exact[0];
        cur = 1; changed(true); second(); pens();  info = "Copied. Move it with the arrows, then click Normal at the lower right.";
    }
    void swapPictures() {                    // normal <-> selected
        if (this->ic.img[0].empty()) return; bool own = look == 3; second(); if (this->ic.img[1].empty()) return; snap(true); if (!own) { this->src[1] = this->ic.img[1]; this->unit[1] = isTall ? 2 : 1; this->exact[1] = true; fitCrop(1); }
        std::swap(this->ic.img[0], this->ic.img[1]); std::swap(this->src[0], this->src[1]); std::swap(this->cx[0], this->cx[1]); std::swap(this->cy[0], this->cy[1]); std::swap(this->cw[0], this->cw[1]); std::swap(this->ch[0], this->ch[1]); std::swap(this->unit[0], this->unit[1]); std::swap(this->exact[0], this->exact[1]); for (int k = 0; k < 2; k++) if (this->src[k].empty()) { this->src[k] = this->ic.img[k]; this->unit[k] = isTall ? 2 : 1; this->exact[k] = true; fitCrop(k); }
        look = 3; changed(true); second(); pens();  info = "Swapped the Normal and Selected pictures.";
    }
    void fromIcon(int k) { this->src[k] = this->ic.img[k]; this->unit[k] = isTall ? 2 : 1; this->exact[k] = true; fitCrop(k); }      // later changes start from the icon's own pixels
    void moveBy(int dx, int dy, bool again) {       // moves the picture being shown by one pixel; the icon grows when it would lose something
        int k = this->cur; if (this->ic.img[0].empty()) return; if (k && look == 0) { copyNormal(); again = true; } IconImage &s = this->ic.img[k]; int x0, y0, x1, y1; if (!iconBounds(s, x0, y0, x1, y1)) return; int m = k ? 0 : glowRoom(), L = dx < 0 && x0 - m < 1, R = dx > 0 && x1 + m >= s.w, T = dy < 0 && y0 - m < 1, B = dy > 0 && y1 + m >= s.h; bool grow = L || R || T || B;
        if (s.w + L + R > 256 || s.h + T + B > 256) { info = "It is at the edge, and icons cannot be larger than 256."; return; } if (!again) snap(true); if (k) look = 3;
        for (int i = 0; i < 2; i++) { IconImage &a = this->ic.img[i]; if (a.empty() || (i != k && !grow)) continue; int mx = L + (i == k ? dx : 0), my = T + (i == k ? dy : 0); IconImage n; n.w = a.w + L + R; n.h = a.h + T + B; n.px.assign((size_t)n.w * n.h, 0); for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) { int u = x + mx, v = y + my; if (u >= 0 && v >= 0 && u < n.w && v < n.h) n.px[(size_t)v * n.w + u] = a.px[(size_t)y * a.w + x]; } a = n; if (i == 0 || look == 3) fromIcon(i); }
        IconImage &a = this->ic.img[0]; if (grow) { setSize(a.w, a.h); this->side = max(a.w, a.h * (isTall ? 2 : 1)); char b[120]; snprintf(b, 120, "The icon is now %d x %d, so nothing is cut off.", a.w, a.h); info = b; } changed(true); second(); 
    }
    void clearBg() {                         // empties the area reaching in from the edges that has the edge's main color, or a corner's color
        IconImage &s = this->src[this->cur]; if (s.empty()) return; std::vector<int> q; std::vector<char> seen(s.px.size()); u32 c = s.px[0]; auto near_ = [&](u32 a) { return a >> 24 && abs((int)(a >> 16 & 255) - (int)(c >> 16 & 255)) + abs((int)(a >> 8 & 255) - (int)(c >> 8 & 255)) + abs((int)(a & 255) - (int)(c & 255)) < 48; }; int co[4] = { 0, s.w - 1, (s.h - 1) * s.w, s.w * s.h - 1 };
        std::vector<int> edge; for (int x = 0; x < s.w; x++) { edge.push_back(x); edge.push_back((s.h - 1) * s.w + x); } for (int y = 0; y < s.h; y++) { edge.push_back(y * s.w); edge.push_back(y * s.w + s.w - 1); } u32 mainColor = 0; int best = 0; { std::vector<std::pair<u32, int> > n; for (size_t i = 0; i < edge.size(); i++) { u32 v = s.px[edge[i]]; if (!(v >> 24)) continue; size_t e = 0; while (e < n.size() && (n[e].first & 0xf0f0f0) != (v & 0xf0f0f0)) e++; if (e == n.size()) n.push_back(std::make_pair(v, 0)); if (++n[e].second > best) { best = n[e].second; mainColor = n[e].first; } } }
        for (int k = -1; k < 4; k++) { if (k < 0) { c = mainColor; q = edge; } else { c = s.px[co[k]]; q.assign(1, co[k]); } if (!(c >> 24)) continue; while (!q.empty()) { int p = q.back(); q.pop_back(); if (seen[p] || !near_(s.px[p])) continue; seen[p] = 1; int x = p % s.w, y = p / s.w; if (x) q.push_back(p - 1); if (x < s.w - 1) q.push_back(p + 1); if (y) q.push_back(p - s.w); if (y < s.h - 1) q.push_back(p + s.w); } } bool any = false; for (size_t i = 0; i < seen.size(); i++) if (seen[i]) { s.px[i] = 0; any = true; } if (any) { int k = this->cur, x0 = s.w, y0 = s.h, x1 = 0, y1 = 0, cx0 = (int)this->cx[k], cy0 = (int)this->cy[k], cx1 = min(s.w, (int)(this->cx[k] + this->cw[k])), cy1 = min(s.h, (int)(this->cy[k] + this->ch[k])); std::vector<char> did(s.px.size()); size_t speck = s.px.size() / 2000;
            for (int y = cy0; y < cy1; y++) for (int x = cx0; x < cx1; x++) { if (did[y * s.w + x] || !(s.px[y * s.w + x] >> 24)) continue; int a0 = x, a1 = x, b0 = y, b1 = y; size_t n = 0; q.assign(1, y * s.w + x); did[y * s.w + x] = 1; while (!q.empty()) { int p = q.back(), u = p % s.w, v = p / s.w; q.pop_back(); n++; a0 = min(a0, u); a1 = max(a1, u); b0 = min(b0, v); b1 = max(b1, v); for (int d = 0; d < 4; d++) { int e = u + (d == 0) - (d == 1), f = v + (d == 2) - (d == 3); if (e < cx0 || f < cy0 || e >= cx1 || f >= cy1) continue; int z = f * s.w + e; if (!did[z] && s.px[z] >> 24) { did[z] = 1; q.push_back(z); } } }
                bool line = min(a1 - a0, b1 - b0) < 4 && (a0 <= cx0 + 2 || b0 <= cy0 + 2 || a1 >= cx1 - 3 || b1 >= cy1 - 3); if (line || n < speck) continue; x0 = min(x0, a0); x1 = max(x1, a1 + 1); y0 = min(y0, b0); y1 = max(y1, b1 + 1); }      // leftover edge lines and specks do not count
            if (x1 - x0 > 1 && y1 - y0 > 1) { this->cx[k] = x0; this->cy[k] = y0; this->cw[k] = x1 - x0; this->ch[k] = y1 - y0; } resize(); hint(); } else tell("The edges of this picture are already empty.");
    }
};
