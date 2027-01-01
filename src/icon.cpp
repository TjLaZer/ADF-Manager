#include "icon.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <map>
static u32 g4(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u32 g2(const u8 *p) { return p[0] << 8 | p[1]; }
static void p4(Bytes &o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back(v >> i); }
static void p2(Bytes &o, u32 v) { o.push_back(v >> 8); o.push_back(v); }
bool isIcon(const Bytes &d) { return d.size() >= 78 && g2(&d[0]) == 0xe310 && g2(&d[2]) == 1; }
std::vector<u32> iconPalette(IconFormat f) {
    static const u32 a[] = { 0xffaaaaaa, 0xff000000, 0xffffffff, 0xff6688bb }, b[] = { 0xff0055aa, 0xffffffff, 0xff000022, 0xffff8800 }, c[] = { 0xff959595, 0xff000000, 0xffffffff, 0xff3b67a2, 0xff7b7b7b, 0xffafafaf, 0xffaa907c, 0xffffa997 };
    if (f == IF_WB2) return std::vector<u32>(a, a + 4); if (f == IF_WB1) return std::vector<u32>(b, b + 4); if (f == IF_MAGIC) return std::vector<u32>(c, c + 8); return std::vector<u32>();
}
u32 iconBackground(IconFormat f) { return f == IF_COLOUR ? 0xffaaaaaa : iconPalette(f)[0]; }
static inline int dist(u32 a, u32 b) { short r = (short)(a >> 16 & 255) - (short)(b >> 16 & 255), g = (short)(a >> 8 & 255) - (short)(b >> 8 & 255), l = (short)(a & 255) - (short)(b & 255); return ((int)r * r + (int)g * g * 2) * 3 + (int)l * l; }
static int nearest(const std::vector<u32> &p, u32 c) { int b = 0, bd = 1 << 30; for (size_t i = 0; i < p.size(); i++) { int d = dist(p[i], c); if (d < bd) { bd = d; b = i; if (!d) break; } } return b; }
std::vector<u32> iconColors(const IconImage &i) { std::map<u32, int> m; for (size_t k = 0; k < i.px.size(); k++) if (i.px[k] >> 24) m[i.px[k] | 0xff000000]++; std::vector<std::pair<int, u32> > v; for (std::map<u32, int>::iterator k = m.begin(); k != m.end(); ++k) v.push_back(std::make_pair(-k->second, k->first)); std::sort(v.begin(), v.end()); std::vector<u32> o; for (size_t k = 0; k < v.size(); k++) o.push_back(v[k].second); return o; }
// ---------------------------------------------------------------- reading
struct Bits { const u8 *p; size_t n, at; u32 get(int k) { u32 v = 0; while (k--) { v = v << 1 | (at < n * 8 ? p[at >> 3] >> (7 - (at & 7)) & 1 : 0); at++; } return v; } bool end() const { return at >= n * 8; } };
static Bytes unrle(const u8 *p, size_t n, int bits, size_t want) { Bits b = { p, n, 0 }; Bytes o; while (o.size() < want && !b.end()) { int c = b.get(8); if (c < 128) while (c-- >= 0 && o.size() < want) o.push_back(b.get(bits)); else if (c > 128) { u8 v = b.get(bits); for (c = 257 - c; c-- > 0 && o.size() < want;) o.push_back(v); } } o.resize(want); return o; }
static bool newIcon(const std::vector<std::string> &t, char which, IconImage &im) {
    std::vector<std::string> l; for (size_t i = 0; i < t.size(); i++) if (t[i].size() > 4 && !t[i].compare(0, 2, "IM") && t[i][2] == which && t[i][3] == '=') l.push_back(t[i].substr(4)); if (l.empty() || l[0].size() < 6) return false;
    const std::string &a = l[0]; bool tr = a[0] == 'B'; int w = (u8)a[1] - 0x21, h = (u8)a[2] - 0x21, nc = (((u8)a[3] - 0x21) << 6) + (u8)a[4] - 0x21; if (w < 1 || h < 1 || nc < 1 || nc > 256) return false;
    auto decode = [](const std::string &s, size_t at, int bits, size_t want, Bytes &o) { std::vector<bool> b; for (size_t i = at; i < s.size(); i++) { u8 c = s[i]; int v; if (c >= 0x20 && c <= 0x6f) v = c - 0x20; else if (c >= 0xa1 && c <= 0xd0) v = c - 0x51; else if (c > 0xd0) { b.insert(b.end(), (c - 0xd0) * 7, false); continue; } else continue; for (int k = 6; k >= 0; k--) b.push_back(v >> k & 1); } for (size_t i = 0; i + bits <= b.size() && o.size() < want; i += bits) { int v = 0; for (int k = 0; k < bits; k++) v = v << 1 | b[i + k]; o.push_back(v); } };
    Bytes pal, px; size_t li = 0, at = 5; while (li < l.size() && pal.size() < (size_t)nc * 3) { decode(l[li], at, 8, nc * 3, pal); li++; at = 0; } int bits = 1; while ((1 << bits) < nc) bits++; while (li < l.size() && px.size() < (size_t)w * h) decode(l[li++], 0, bits, w * h, px);
    pal.resize(nc * 3); px.resize(w * h); im.w = w; im.h = h; im.px.resize(w * h); for (int i = 0; i < w * h; i++) { int c = std::min((int)px[i], nc - 1); im.px[i] = tr && !px[i] ? 0 : 0xff000000 | (u32)pal[c * 3] << 16 | pal[c * 3 + 1] << 8 | pal[c * 3 + 2]; } return true;
}
bool loadIcon(const Bytes &d, AmiIcon &ic, std::string &err) {
    err = "This icon file is damaged."; if (!isIcon(d)) { err = "This is not a Workbench icon."; return false; } ic = AmiIcon(); size_t p = 78, n = d.size(); const u8 *b = &d[0];
    ic.gw = g2(b + 12); ic.gh = g2(b + 14); ic.gflags = g2(b + 16); ic.rev = b[47]; ic.type = b[48]; bool tool = g4(b + 50), tts = g4(b + 54), drw = g4(b + 66), win = g4(b + 70), sel = g4(b + 26); ic.x = g4(b + 58); ic.y = g4(b + 62); ic.stack = g4(b + 74);
    if (drw) { if (p + 56 > n) return false; ic.drawer.assign(d.begin() + p, d.begin() + p + 56); p += 56; }
    int depth[2] = { 0, 0 }; std::vector<Bytes> pens(2); IconImage cl[2]; for (int k = 0; k < (sel ? 2 : 1); k++) { if (k == 0 && !g4(b + 22)) continue; if (p + 20 > n) return false; int w = g2(b + p + 4), h = g2(b + p + 6), dp = g2(b + p + 8); size_t rb = (w + 15) / 16 * 2, z = g4(b + p + 10) ? rb * h * dp : 0; if (w > 2048 || h > 2048 || dp > 8 || p + 20 + z > n) return false; ic.raw[k].assign(d.begin() + p, d.begin() + p + 20 + z); const u8 *q = b + p + 20; cl[k].w = w; cl[k].h = h; pens[k].assign((size_t)w * h, 0); if (z) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int e = 0; e < dp; e++) pens[k][y * w + x] |= (q[(e * h + y) * rb + x / 8] >> (7 - x % 8) & 1) << e; depth[k] = dp; p += 20 + z; }
    auto str = [&](std::string &s) { if (p + 4 > n) return false; size_t l = g4(b + p); p += 4; if (l > n - p) return false; s.assign((const char *)b + p, l); s = s.c_str(); p += l; return true; };
    if (tool && !str(ic.tool)) return false; if (tts) { if (p + 4 > n) return false; u32 c = g4(b + p) / 4; p += 4; if (c > 5000) return false; bool ni = false; for (u32 i = 1; i < c; i++) { std::string s; if (!str(s)) return false; if (!s.compare(0, 4, "IM1=") || !s.compare(0, 4, "IM2=")) ni = true; if (!ni && s.find("DON'T EDIT THE FOLLOWING LINES") != std::string::npos) { ni = true; if (!ic.types.empty() && ic.types.back() == " ") { ic.newicon.push_back(" "); ic.types.pop_back(); } } (ni ? ic.newicon : ic.types).push_back(s); } } if (win && !str(ic.window)) return false;
    if (drw && ic.rev && p + 6 <= n && memcmp(b + p, "FORM", 4)) { ic.drawer2.assign(d.begin() + p, d.begin() + p + 6); p += 6; }
    int nc = 0; std::vector<u32> firstPal; if (p + 12 <= n && !memcmp(b + p, "FORM", 4) && !memcmp(b + p + 8, "ICON", 4)) {
        ic.form.assign(d.begin() + p, d.end()); size_t e = std::min(n, p + 8 + (size_t)g4(b + p + 4)), q = p + 12; int w = 0, h = 0, k = 0; while (q + 8 <= e && k < 2) { size_t l = g4(b + q + 4); const u8 *c = b + q + 8; if (l > e - q - 8) break; if (!memcmp(b + q, "FACE", 4) && l >= 6) { w = c[0] + 1; h = c[1] + 1; ic.frameless = c[2] & 1; }
            else if (!memcmp(b + q, "IMAG", 4) && l >= 10 && w) { int tc = c[0], num = c[1] + 1, fl = c[2], fi = c[3], fp = c[4], dp = c[5]; size_t li = g2(c + 6) + 1, lp = g2(c + 8) + 1; if (!(fl & 2)) lp = 0; if (10 + li + lp > l || dp > 8 || !dp) break; Bytes px = fi ? unrle(c + 10, li, dp, w * h) : Bytes(c + 10, c + 10 + std::min(li, (size_t)w * h)); px.resize(w * h); std::vector<u32> pal(256, 0xff000000); if (lp) { Bytes r = fp ? unrle(c + 10 + li, lp, 8, num * 3) : Bytes(c + 10 + li, c + 10 + li + std::min(lp, (size_t)num * 3)); r.resize(num * 3); for (int i = 0; i < num; i++) pal[i] = 0xff000000 | (u32)r[i * 3] << 16 | r[i * 3 + 1] << 8 | r[i * 3 + 2]; if (!k) firstPal = pal; } else if (!firstPal.empty()) pal = firstPal;
                IconImage &im = ic.img[k]; im.w = w; im.h = h; im.px.resize(w * h); for (int i = 0; i < w * h; i++) im.px[i] = fl & 1 && px[i] == tc ? 0 : pal[px[i]]; if (!k) nc = num; k++; } q += 8 + l + (l & 1); } }
    char t[80]; if (!ic.img[0].empty()) { ic.format = IF_COLOUR; ic.two = !ic.img[1].empty(); snprintf(t, sizeof t, "%d x %d, %d colors", ic.img[0].w, ic.img[0].h, nc); ic.info = t; }
    else if (newIcon(ic.newicon, '1', ic.img[0])) { ic.format = IF_COLOUR; ic.two = newIcon(ic.newicon, '2', ic.img[1]); snprintf(t, sizeof t, "%d x %d, NewIcons", ic.img[0].w, ic.img[0].h); ic.info = t; }
    else { if (cl[0].w < 1 || cl[0].h < 1) { err = "This icon has no picture in it."; return false; } ic.format = depth[0] > 2 ? IF_MAGIC : ic.rev ? IF_WB2 : IF_WB1; std::vector<u32> pal = iconPalette(ic.format); ic.two = sel; for (int k = 0; k < (sel ? 2 : 1); k++) { cl[k].px.resize(pens[k].size()); for (size_t i = 0; i < pens[k].size(); i++) { int v = pens[k][i]; if (v >= (int)pal.size()) v = depth[k] > 3 && v >= (1 << depth[k]) - 4 ? 4 + (v & 3) : v % pal.size(); cl[k].px[i] = v ? pal[v] : 0; } ic.img[k] = cl[k]; } snprintf(t, sizeof t, "%d x %d, %d colors", cl[0].w, cl[0].h, 1 << depth[0]); ic.info = t; }
    ic.sameImages = true; return true;
}
// ---------------------------------------------------------------- writing
struct BitOut { Bytes o; u32 acc = 0; int n = 0; void put(u32 v, int k) { while (k--) { acc = acc << 1 | (v >> k & 1); if (++n == 8) { o.push_back(acc); n = 0; acc = 0; } } } void flush() { if (n) put(0, 8 - n); } };
static Bytes rle(const Bytes &d, int bits) {
    BitOut b; size_t i = 0, n = d.size(); while (i < n) { size_t r = 1; while (i + r < n && r < 128 && d[i + r] == d[i]) r++; if (r >= 3 || (r == 2 && bits > 6)) { b.put(257 - r, 8); b.put(d[i], bits); i += r; continue; } size_t e = i; while (e < n && e - i < 128 && !(e + 2 < n && d[e] == d[e + 1] && d[e] == d[e + 2])) e++; b.put(e - i - 1, 8); for (; i < e; i++) b.put(d[i], bits); } b.flush(); return b.o;
}
static void planar(Bytes &o, const IconImage &im, const std::vector<u32> &pal, int depth) {
    int rb = (im.w + 15) / 16 * 2; p2(o, 0); p2(o, 0); p2(o, im.w); p2(o, im.h); p2(o, depth); p4(o, 1); o.push_back((1 << depth) - 1); o.push_back(0); p4(o, 0); size_t at = o.size(); o.resize(at + (size_t)rb * im.h * depth);
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) { u32 c = im.px[y * im.w + x]; int v = c >> 24 ? nearest(pal, c) : 0; for (int k = 0; k < depth; k++) if (v >> k & 1) o[at + (size_t)(k * im.h + y) * rb + x / 8] |= 0x80 >> (x % 8); }
}
static bool imag(Bytes &o, const IconImage &im) {
    std::vector<u32> pal = iconColors(im); std::sort(pal.begin(), pal.end()); bool tr = false; for (size_t i = 0; i < im.px.size(); i++) tr |= !(im.px[i] >> 24); if (tr) pal.insert(pal.begin(), 0xffaaaaaa); if (pal.empty()) pal.push_back(0xff000000); if (pal.size() < 2) pal.push_back(0xff000000); if (pal.size() > 256) return false;
    std::map<u32, int> ix; for (size_t i = tr ? 1 : 0; i < pal.size(); i++) ix[pal[i]] = i; Bytes px, rgb; for (size_t i = 0; i < im.px.size(); i++) px.push_back(im.px[i] >> 24 ? ix[im.px[i] | 0xff000000] : 0); for (size_t i = 0; i < pal.size(); i++) { rgb.push_back(pal[i] >> 16); rgb.push_back(pal[i] >> 8); rgb.push_back(pal[i]); }
    int depth = 1; while ((1 << depth) < (int)pal.size()) depth++; Bytes a = rle(px, depth), b = rle(rgb, 8); bool pb = b.size() < rgb.size(); if (!pb) b = rgb; if (a.size() > 65536) return false;
    o.insert(o.end(), { 'I', 'M', 'A', 'G' }); p4(o, 10 + a.size() + b.size()); o.push_back(0); o.push_back(pal.size() - 1); o.push_back((tr ? 1 : 0) | 2); o.push_back(1); o.push_back(pb); o.push_back(depth); p2(o, a.size() - 1); p2(o, b.size() - 1); o.insert(o.end(), a.begin(), a.end()); o.insert(o.end(), b.begin(), b.end()); if ((a.size() + b.size()) & 1) o.push_back(0); return true;
}
bool saveIcon(const AmiIcon &ic, Bytes &o, std::string &err) {
    const IconImage &a = ic.img[0]; bool keep = ic.sameImages && !ic.raw[0].empty(); if (!keep && a.empty()) { err = "There is no picture in the icon yet."; return false; } if (!keep && (a.w > 256 || a.h > 256)) { err = "Icons can be at most 256 x 256."; return false; } o.clear(); bool two = keep ? !ic.raw[1].empty() : ic.two && !ic.img[1].empty() && ic.img[1].w == a.w && ic.img[1].h == a.h; bool drw = ic.type == WB_DISK || ic.type == WB_DRAWER || ic.type == WB_GARBAGE; Bytes dr = ic.drawer, d2 = ic.drawer2;
    if (drw && dr.empty()) { p2(dr, 50); p2(dr, 50); p2(dr, 400); p2(dr, 120); dr.push_back(255); dr.push_back(255); p4(dr, 0); p4(dr, 0x0240027f); for (int i = 0; i < 5; i++) p4(dr, 0); p2(dr, 90); p2(dr, 40); p2(dr, 0xffff); p2(dr, 0xffff); p2(dr, 1); p4(dr, 0); p4(dr, 0); } if (!drw) { dr.clear(); d2.clear(); }
    int rev = keep ? ic.rev : ic.format == IF_WB1 ? 0 : 1; if (drw && rev && d2.empty()) d2.assign(6, 0); if (!rev) d2.clear();
    p2(o, 0xe310); p2(o, 1); p4(o, 0); p2(o, 0); p2(o, 0); p2(o, keep ? ic.gw : a.w); p2(o, keep ? ic.gh : a.h); p2(o, keep ? ic.gflags : two ? 6 : 4); p2(o, 1); p2(o, 1); p4(o, 1); p4(o, two ? 1 : 0); p4(o, 0); p4(o, 0); p4(o, 0); p2(o, 0); p4(o, rev); o.push_back(ic.type); o.push_back(0);
    std::vector<std::string> tt = ic.types; if (keep) tt.insert(tt.end(), ic.newicon.begin(), ic.newicon.end()); p4(o, ic.tool.empty() ? 0 : 1); p4(o, tt.empty() ? 0 : 1); p4(o, ic.x); p4(o, ic.y); p4(o, drw ? 1 : 0); p4(o, ic.window.empty() ? 0 : 1); p4(o, ic.stack); o.insert(o.end(), dr.begin(), dr.end());
    IconFormat f = ic.format == IF_COLOUR ? IF_WB2 : ic.format; std::vector<u32> pal = iconPalette(f); for (int k = 0; k < (two ? 2 : 1); k++) if (keep) o.insert(o.end(), ic.raw[k].begin(), ic.raw[k].end()); else planar(o, ic.img[k], pal, pal.size() > 4 ? 3 : 2);
    auto str = [&](const std::string &s) { p4(o, s.size() + 1); o.insert(o.end(), s.begin(), s.end()); o.push_back(0); }; if (!ic.tool.empty()) str(ic.tool); if (!tt.empty()) { p4(o, (tt.size() + 1) * 4); for (size_t i = 0; i < tt.size(); i++) str(tt[i]); } if (!ic.window.empty()) str(ic.window); o.insert(o.end(), d2.begin(), d2.end());
    if (keep) o.insert(o.end(), ic.form.begin(), ic.form.end()); else if (ic.format == IF_COLOUR) { Bytes b; if (!imag(b, a) || (two && !imag(b, ic.img[1]))) { err = "The picture has too many colors or is too big for a color icon."; return false; } int mc = std::max(iconColors(a).size(), two ? iconColors(ic.img[1]).size() : 0) + 1; o.insert(o.end(), { 'F', 'O', 'R', 'M' }); p4(o, 4 + 14 + b.size()); o.insert(o.end(), { 'I', 'C', 'O', 'N', 'F', 'A', 'C', 'E' }); p4(o, 6); o.push_back(a.w - 1); o.push_back(a.h - 1); o.push_back(ic.frameless ? 1 : 0); o.push_back(0); p2(o, std::max(2, std::min(mc, 256)) * 3 - 1); o.insert(o.end(), b.begin(), b.end()); }
    return true;
}
// ---------------------------------------------------------------- picture work
#ifdef AMIGA                                            // whole numbers only: a 68000 would need minutes for the version below
IconImage iconScale(const IconImage &s, double x, double y, double w, double h, int tw, int th) {
    IconImage o; o.w = tw; o.h = th; o.px.assign(tw * th, 0); if (s.empty() || w <= 0 || h <= 0) return o; struct Span { short at[6], wt[6]; int n; }; std::vector<Span> xs(tw), ys(th);
    auto spans = [](std::vector<Span> &v, int lo, int len, int n, int max) { for (int i = 0; i < n; i++) { Span &p = v[i]; int a = lo + len / n * i + len % n * i / n, b = lo + len / n * (i + 1) + len % n * (i + 1) / n; p.n = 0; if (len <= n * 256) { int m = (a + b) / 512; if (m >= 0 && m < max) { p.at[0] = m; p.wt[0] = 256; p.n = 1; } continue; } int first = a >> 8, last = (b - 1) >> 8, step = (last - first) / 5 + 1; for (int k = first; k <= last && p.n < 6; k += step) if (k >= 0 && k < max) { int q = std::min(b, (k + 1) * 256) - std::max(a, k * 256); if (q > 0) { p.at[p.n] = k; p.wt[p.n++] = q; } } } };
    spans(xs, (int)(x * 256), (int)(w * 256), tw, s.w); spans(ys, (int)(y * 256), (int)(h * 256), th, s.h);
    for (int j = 0; j < th; j++) for (int i = 0; i < tw; i++) { const Span &p = xs[i], &q = ys[j]; u32 r = 0, g = 0, b = 0, t = 0, all = 0; for (int v = 0; v < q.n; v++) { const u32 *l = &s.px[(size_t)q.at[v] * s.w]; for (int u = 0; u < p.n; u++) { u32 k = (u32)((unsigned short)p.wt[u] * (unsigned short)q.wt[v]) >> 8, c = l[p.at[u]]; all += k; if (c >> 24 < 128) continue; t += k; r += (unsigned short)(c >> 16 & 255) * (unsigned short)k; g += (unsigned short)(c >> 8 & 255) * (unsigned short)k; b += (unsigned short)(c & 255) * (unsigned short)k; } } if (t && t * 2 >= all) o.px[j * tw + i] = 0xff000000 | std::min(255u, (r + t / 2) / t) << 16 | std::min(255u, (g + t / 2) / t) << 8 | std::min(255u, (b + t / 2) / t); }
    return o;
}
#else
IconImage iconScale(const IconImage &s, double x, double y, double w, double h, int tw, int th) {
    IconImage o; o.w = tw; o.h = th; o.px.assign(tw * th, 0); if (s.empty() || w <= 0 || h <= 0) return o; double fx = w / tw, fy = h / th;
    for (int j = 0; j < th; j++) for (int i = 0; i < tw; i++) { double x0 = x + i * fx, y0 = y + j * fy, x1 = x0 + fx, y1 = y0 + fy; if (fx <= 1) x0 = (int)(x0 + fx / 2), x1 = x0 + 1; if (fy <= 1) y0 = (int)(y0 + fy / 2), y1 = y0 + 1; double r = 0, g = 0, b = 0, a = 0, t = 0;      // average of the area each pixel covers
        for (int v = std::max(0, (int)y0); v < y1 - 1e-9 && v < s.h; v++) for (int u = std::max(0, (int)x0); u < x1 - 1e-9 && u < s.w; u++) { double k = (std::min(x1, u + 1.0) - std::max(x0, (double)u)) * (std::min(y1, v + 1.0) - std::max(y0, (double)v)); u32 c = s.px[(size_t)v * s.w + u]; double q = k * (c >> 24) / 255; r += q * (c >> 16 & 255); g += q * (c >> 8 & 255); b += q * (c & 255); a += q; t += k; }
        if (t > 0 && a / t >= .5) o.px[j * tw + i] = 0xff000000 | (u32)(r / a + .5) << 16 | (u32)(g / a + .5) << 8 | (u32)(b / a + .5); }
    return o;
}
#endif
static std::vector<u32> medianCut(const IconImage &im, int n) {
    std::vector<std::vector<u32> > box(1); for (size_t i = 0; i < im.px.size(); i++) if (im.px[i] >> 24) box[0].push_back(im.px[i]); if (box[0].empty()) return std::vector<u32>(); auto spread = [](const std::vector<u32> &v, int &ch) { int best = -1; for (int c = 0; c < 3; c++) { int lo = 255, hi = 0; for (size_t i = 0; i < v.size(); i++) { int x = v[i] >> (c * 8) & 255; lo = std::min(lo, x); hi = std::max(hi, x); } int s = (hi - lo) * (c == 1 ? 3 : 2); if (s > best) { best = s; ch = c; } } return best; };
    std::vector<double> rank; std::vector<int> chan; auto judge = [&](size_t i) { int c = 0, s = spread(box[i], c); if (i >= rank.size()) { rank.resize(i + 1); chan.resize(i + 1); } rank[i] = s > 0 ? s * __builtin_sqrt((double)box[i].size()) : 0; chan[i] = c; }; judge(0);
    while ((int)box.size() < n) { double bs = 0; int bi = -1; for (size_t i = 0; i < box.size(); i++) if (rank[i] > bs) { bs = rank[i]; bi = i; } if (bi < 0) break; int sh = chan[bi] * 8; size_t many[256] = { 0 }, m = 0; std::vector<u32> v, lo, hi; v.swap(box[bi]); for (size_t i = 0; i < v.size(); i++) many[v[i] >> sh & 255]++; int mv = 0; while (m + many[mv] <= v.size() / 2) m += many[mv++]; if (!m) mv++;      // splits below the middle value, or right after it when it is the lowest one
        for (size_t i = 0; i < v.size(); i++) ((int)(v[i] >> sh & 255) < mv ? lo : hi).push_back(v[i]); box[bi].swap(lo); box.push_back(hi); judge(bi); judge(box.size() - 1); }
    std::vector<u32> p; for (size_t i = 0; i < box.size(); i++) { u32 r = 0, g = 0, b = 0, k = box[i].size(); for (size_t j = 0; j < k; j++) { r += box[i][j] >> 16 & 255; g += box[i][j] >> 8 & 255; b += box[i][j] & 255; } p.push_back(0xff000000 | (r + k / 2) / k << 16 | (g + k / 2) / k << 8 | (b + k / 2) / k); } return p;
}
void iconReduce(IconImage &im, IconFormat f, int n, bool dither) { if (im.empty()) return;
    std::vector<u32> pal = iconPalette(f); if (pal.empty()) { n = std::max(2, std::min(n, 255)); pal = iconColors(im); if ((int)pal.size() > n) pal = medianCut(im, n); } if (pal.empty()) return; u32 was = 0; int hit = -1; std::vector<int> e(((size_t)im.w + 2) * (im.h + 1) * 3, 0); int st = (im.w + 2) * 3;
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) { u32 &c = im.px[y * im.w + x]; if (!(c >> 24)) { c = 0; continue; } int *q = &e[y * st + (x + 1) * 3], v[3]; for (int k = 0; k < 3; k++) v[k] = std::max(0, std::min(255, (int)(c >> (16 - k * 8) & 255) + (dither ? q[k] / 16 : 0))); u32 now = (u32)v[0] << 16 | v[1] << 8 | v[2]; if (hit < 0 || now != was) { hit = nearest(pal, now); was = now; } int i = hit; if (dither) for (int k = 0; k < 3; k++) { int d = v[k] - (int)(pal[i] >> (16 - k * 8) & 255); q[k + 3] += d * 7; q[k + st - 3] += d * 3; q[k + st] += d * 5; q[k + st + 3] += d; } c = f != IF_COLOUR && !i ? 0 : pal[i] | 0xff000000; }
}
IconImage iconDarker(const IconImage &i) { IconImage o = i; for (size_t k = 0; k < o.px.size(); k++) if (o.px[k] >> 24) o.px[k] = 0xff000000 | ((o.px[k] >> 1 & 0x7f7f7f) + (o.px[k] >> 3 & 0x1f1f1f)); return o; }
// Built like the genuine OS 3.5/3.9 icons: the object 40 steps darker, then a white, a yellow and a gold ring, and a last gold ring with every other pixel left out
IconImage iconGlow(const IconImage &i) { if (i.empty()) return i;
    static const u32 ring[] = { 0, 0xffffffff, 0xffefe714, 0xffdfba45, 0xffdfba45 }; IconImage o = i;
    for (int y = 0; y < i.h; y++) for (int x = 0; x < i.w; x++) {
        u32 c = i.px[y * i.w + x]; if (c >> 24) { u32 q = 0xff000000; for (int k = 0; k < 24; k += 8) q |= (u32)std::max(0, (int)(c >> k & 255) - 40) << k; o.px[y * i.w + x] = q; continue; }
        int d = 9; for (int v = -4; v <= 4; v++) for (int u = -4; u <= 4; u++) { int m = abs(u) + abs(v), a = x + u, b = y + v; if (m < d && m <= 4 && a >= 0 && b >= 0 && a < i.w && b < i.h && i.px[b * i.w + a] >> 24) d = m; }
        if (d < 4 || (d == 4 && ((x + y) & 1))) o.px[y * i.w + x] = ring[d]; }
    return o;
}
bool iconBounds(const IconImage &i, int &x0, int &y0, int &x1, int &y1) { x0 = i.w; y0 = i.h; x1 = y1 = 0; if (i.empty()) return false; for (int y = 0; y < i.h; y++) for (int x = 0; x < i.w; x++) if (i.px[(size_t)y * i.w + x] >> 24 >= 128) { x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1); } return x1 > x0; }
IconImage iconInvert(const IconImage &i, IconFormat f) { IconImage o = i; std::vector<u32> p = iconPalette(f); if (p.empty()) p = iconPalette(IF_WB2); for (size_t k = 0; k < o.px.size(); k++) if (f == IF_COLOUR) { if (o.px[k] >> 24) o.px[k] ^= 0xffffff; } else { int v = o.px[k] >> 24 ? nearest(p, o.px[k]) : 0; o.px[k] = p[p.size() - 1 - v]; } return o; }
