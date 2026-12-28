#include "picture.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>
#include <map>
typedef unsigned short u16;
static u32 g2(const u8 *p) { return p[0] << 8 | p[1]; }
static u32 g4(const u8 *p) { return g2(p) << 16 | g2(p + 2); }
static std::string ext(const std::string &n) { size_t i = n.rfind('.'); std::string e = i == std::string::npos ? "" : n.substr(i + 1); for (size_t k = 0; k < e.size(); k++) e[k] = tolower((u8)e[k]); return e; }
static std::string dim(int w, int h) { return std::to_string(w) + " x " + std::to_string(h); }
// ---------------------------------------------------------------- Atari ST
static void stPalette(const u8 *q, int n, u32 *pal) {      // 3 bits a gun on the ST; the STE keeps its extra low bit on top
    bool ste = false; for (int i = 0; i < n; i++) ste |= (g2(q + i * 2) & 0x888) != 0; for (int i = 0; i < n; i++) { u32 v = g2(q + i * 2), o = 0; for (int k = 8; k >= 0; k -= 4) { int x = v >> k & 15; x = ste ? ((x & 7) << 1 | x >> 3) * 17 : (x & 7) * 255 / 7; o = o << 8 | x; } pal[i] = o; }
}
static const int resW[3] = { 320, 640, 640 }, resH[3] = { 200, 200, 400 }, resP[3] = { 4, 2, 1 };
static bool screen(const u8 *s, int res, const u32 *pal, const char *kind, Picture &p) {      // interleaved ST screen memory
    int w = resW[res], h = resH[res], n = resP[res]; p.w = w; p.h = h; p.sx = 1; p.sy = res == 1 ? 2 : 1; p.px.assign(w * h, 0); int rb = w * n / 8;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const u8 *q = s + y * rb + x / 16 * n * 2 + (x >> 3 & 1); int v = 0; for (int k = 0; k < n; k++) v |= (q[k * 2] >> (7 - (x & 7)) & 1) << k; p.px[y * w + x] = pal[v]; }
    p.info = std::string("Atari ST ") + kind + ", " + dim(w, h) + ", " + std::to_string(1 << n) + " colors"; return true;
}
static void monoPal(const u8 *q, u32 *pal) { bool rev = q && !(g2(q) & 1); pal[0] = rev ? 0 : 0xffffff; pal[1] = rev ? 0xffffff : 0; }
static bool degasPacked(const Bytes &d, Bytes &o) {        // PackBits, line by line and plane by plane
    int res = d[1]; int pb = resW[res] / 8, n = resP[res]; size_t p = 34; o.assign(32000, 0); Bytes l(pb);
    for (int y = 0; y < resH[res]; y++) for (int k = 0; k < n; k++) { int x = 0; while (x < pb) { if (p >= d.size()) return false; int c = (signed char)d[p++]; if (c >= 0) { if (x + c + 1 > pb || p + c + 1 > d.size()) return false; while (c-- >= 0) l[x++] = d[p++]; } else if (c != -128) { if (p >= d.size() || x + 1 - c > pb) return false; memset(&l[x], d[p++], 1 - c); x += 1 - c; } } for (x = 0; x < pb; x++) o[y * pb * n + x / 2 * n * 2 + k * 2 + (x & 1)] = l[x]; }
    return d.size() - p <= 64;
}
static bool tiny(const Bytes &d, Bytes *o, size_t &pal, int &res) {
    if (d.size() < 42 || d[0] > 5) return false; res = d[0]; pal = 1; if (res > 2) { res -= 3; pal = 5; } size_t c = pal + 36, nc = g2(&d[pal + 32]), nd = g2(&d[pal + 34]) * 2, dp = c + nc, e = dp + nd, ce = dp; if (nc < 3 || nc > 10667 || !nd || nd > 32000 || e > d.size() || d.size() - e > 128) return false;
    std::vector<u16> w; while (w.size() < 16000) { if (c >= ce) return false; int k = (signed char)d[c++]; int n; bool lit; if (k < 0) { n = -k; lit = true; } else if (k > 1) { n = k; lit = false; } else { if (c + 2 > ce) return false; n = g2(&d[c]); c += 2; lit = k == 1; } if (!n || w.size() + n > 16000) return false; if (lit) { while (n--) { if (dp + 2 > e) return false; w.push_back(g2(&d[dp])); dp += 2; } } else { if (dp + 2 > e) return false; w.insert(w.end(), n, g2(&d[dp])); dp += 2; } }
    if (o) { o->resize(32000); size_t i = 0; for (int b = 0; b < 8; b += 2) for (int x = b; x < 160; x += 8) for (int y = x; y < 32000; y += 160) { (*o)[y] = w[i] >> 8; (*o)[y + 1] = w[i++]; } } return true;
}
static bool crack(const Bytes &d, Bytes &o, size_t p) {
    if (!d[2]) { if (d.size() < p + 32000) return false; o.assign(d.begin() + p, d.begin() + p + 32000); return true; } if (d.size() < p + 4) return false; u8 esc = d[p], fill = d[p + 1]; int step = g2(&d[p + 2]) & 0x7fff; p += 4; o.assign(32000, fill); if (!step || step > 32000) { return !step; }
    int pos = 0, col = 0, done = 0; auto put = [&](u8 v, int n) { while (n-- && done < 32000) { o[pos] = v; done++; pos += step; if (pos >= 32000) pos = ++col; if (col >= step) break; } };
    while (done < 32000) { if (p >= d.size()) return false; int c = d[p++]; if (c != esc) { put(c, 1); continue; } if (p >= d.size()) return false; c = d[p++]; auto b = [&]() -> int { return p < d.size() ? d[p++] : 0; }; if (c == esc) put(c, 1); else if (c == 0) { int n = b() + 1; put(b(), n); } else if (c == 1) { int n = b() << 8; n += b() + 1; put(b(), n); } else if (c == 2) { int n = b(); if (!n) break; n = n << 8; n += b() + 1; put(fill, n); } else put(b(), c + 1); } return true;
}
static bool stad(const Bytes &d, Bytes &o) {
    bool vert = d[3] == '5'; u8 a = d[4], v = d[5], s = d[6]; size_t p = 7; Bytes r; while (r.size() < 32000) { if (p >= d.size()) return false; u8 c = d[p++]; int n = 1; if (c == a) { if (p >= d.size()) return false; n = d[p++] + 1; c = v; } else if (c == s) { if (p + 1 >= d.size()) return false; c = d[p++]; n = d[p++] + 1; } r.insert(r.end(), n, c); } r.resize(32000);
    if (!vert) { o = r; return true; } o.resize(32000); size_t i = 0; for (int x = 0; x < 80; x++) for (int y = 0; y < 400; y++) o[y * 80 + x] = r[i++]; return true;
}
static bool spectrum(const Bytes &scr, const Bytes &pal, const char *kind, Picture &p) {        // 48 colors on every line
    p.w = 320; p.h = 199; p.sx = p.sy = 1; p.px.assign(320 * 199, 0); std::vector<u32> c(199 * 48); stPalette(&pal[0], 199 * 48, &c[0]);
    for (int y = 0; y < 199; y++) for (int x = 0; x < 320; x++) { const u8 *q = &scr[(y + 1) * 160 + x / 16 * 8 + (x >> 3 & 1)]; int v = 0; for (int k = 0; k < 4; k++) v |= (q[k * 2] >> (7 - (x & 7)) & 1) << k; int x1 = 10 * v + (v & 1 ? -5 : 1); p.px[y * 320 + x] = c[y * 48 + v + (x < x1 ? 0 : x < x1 + 160 ? 16 : 32)]; }
    p.info = std::string("Atari ST ") + kind + ", 320 x 199, 512 colors"; return true;
}
static bool spc(const Bytes &d, Bytes &scr, Bytes &pal) {
    if (d.size() < 12) return false; size_t n = g4(&d[4]), m = g4(&d[8]), p = 12; if (n > d.size() || m > d.size() || 12 + n + m > d.size() + 2) return false; Bytes r; size_t e = std::min(12 + n, d.size()); while (p < e && r.size() < 31840) { int c = (signed char)d[p++]; if (c >= 0) { if (p + c + 1 > e) return false; r.insert(r.end(), d.begin() + p, d.begin() + p + c + 1); p += c + 1; } else { if (p >= e) return false; r.insert(r.end(), 2 - c, d[p++]); } } if (r.size() < 31840) return false;
    scr.assign(32000, 0); for (int k = 0; k < 4; k++) for (int y = 0; y < 199; y++) for (int x = 0; x < 40; x++) scr[(y + 1) * 160 + x / 2 * 8 + k * 2 + (x & 1)] = r[k * 7960 + y * 40 + x]; p = 12 + n; pal.assign(199 * 96, 0); for (int i = 0; i < 199 * 3; i++) { if (p + 2 > d.size()) return false; u32 v = g2(&d[p]); p += 2; for (int k = 0; k < 15; k++) if (v >> k & 1) { if (p + 2 > d.size()) return false; pal[i * 32 + k * 2] = d[p]; pal[i * 32 + k * 2 + 1] = d[p + 1]; p += 2; } } return true;
}
static bool gemHead(const Bytes &d) { if (d.size() < 20 || g2(&d[0]) != 1) return false; u32 h = g2(&d[2]), n = g2(&d[4]), pat = g2(&d[6]), w = g2(&d[12]), t = g2(&d[14]); return h >= 8 && h < 1024 && h * 2 < d.size() && (n == 1 || n == 2 || n == 4 || n == 8) && pat >= 1 && pat <= 8 && w && t && w <= 4096 && t <= 4096 && g2(&d[8]) && g2(&d[10]) && g2(&d[8]) < 2000 && g2(&d[10]) < 2000; }
static bool gem(const Bytes &d, Picture &p) {
    int n = g2(&d[4]), pat = g2(&d[6]), w = g2(&d[12]), h = g2(&d[14]), rb = (w + 7) / 8; size_t q = g2(&d[2]) * 2; std::vector<u32> pal(256, 0); static const u8 pen[16] = { 0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13 }; int nc = 1 << n; auto slot = [&](int i) { return i == 1 ? nc - 1 : n == 2 ? (i > 1 ? i - 1 : i) : i < 16 && n >= 4 ? (int)pen[i] : i == 255 ? 15 : i; };
    if (n == 1) { pal[0] = 0xffffff; pal[1] = 0; } else if (n == 8) { for (int i = 0; i < 256; i++) pal[i] = (255 - i) * 0x10101; } else { static const u16 t[16] = { 0x777, 0x700, 0x070, 0x770, 0x007, 0x707, 0x077, 0x555, 0x333, 0x733, 0x373, 0x773, 0x337, 0x737, 0x377, 0 }; u8 b[32]; for (int i = 0; i < 16; i++) { u16 v = n == 2 && i == 3 ? 0 : t[i]; b[i * 2] = v >> 8; b[i * 2 + 1] = v; } stPalette(b, 16, &pal[0]); }
    bool x = false; if (q >= 22 + (size_t)nc * 6 && !memcmp(&d[16], "XIMG", 4) && !g2(&d[20])) { x = true; for (int i = 0; i < nc; i++) { u32 v = 0; for (int k = 0; k < 3; k++) v = v << 8 | std::min(g2(&d[22 + i * 6 + k * 2]), 1000u) * 255 / 1000; pal[slot(i)] = v; } } else if (q >= 18 + (size_t)nc * 2 && n > 1 && q == 18 + (size_t)nc * 2) stPalette(&d[18], nc, &pal[0]); (void)x;
    p.w = w; p.h = h; p.sx = p.sy = 1; if (g2(&d[10]) * 10 >= g2(&d[8]) * 17) p.sy = 2; p.px.assign((size_t)w * h, 0); Bytes l(rb * n);
    for (int y = 0; y < h;) { int rep = 1; if (q + 4 <= d.size() && !d[q] && !d[q + 1] && d[q + 2] == 255) { rep = std::max((int)d[q + 3], 1); q += 4; }
        for (int k = 0; k < n; k++) { int o = 0; while (o < rb) { if (q >= d.size()) return y > 0; int c = d[q++]; auto put = [&](u8 v) { if (o < rb) l[k * rb + o++] = v; }; if (!c) { int m = q < d.size() ? d[q++] : 0; if (!m || q + pat > d.size()) return y > 0; while (m--) for (int z = 0; z < pat; z++) put(d[q + z]); q += pat; } else if (c == 128) { int m = q < d.size() ? d[q++] : 0; if (!m) return y > 0; while (m-- && q < d.size()) put(d[q++]); } else for (int m = c & 127; m--;) put(c & 128 ? 255 : 0); } }
        for (; rep-- && y < h; y++) for (int i = 0; i < w; i++) { int v = 0; for (int k = 0; k < n; k++) v |= (l[k * rb + i / 8] >> (7 - i % 8) & 1) << k; p.px[(size_t)y * w + i] = pal[v]; } }
    p.info = "GEM image, " + dim(w, h) + ", " + std::to_string(nc) + " colors"; return true;
}
static bool palOk(const u8 *q, int n) { for (int i = 0; i < n; i++) if (q[i * 2] & 0xf0) return false; return true; }
static bool stLoad(const Bytes &d, const std::string &name, Picture *p, std::string &t) {
    size_t n = d.size(); if (n < 20) return false; std::string e = ext(name); u32 pal[16]; Bytes s, c; u32 r = g2(&d[0]);
    if (n >= 32034 && n <= 32100 && r <= 2 && palOk(&d[2], 16) && n != 32000) { t = "DEGAS picture"; if (!p) return true; if (r == 2) monoPal(&d[2], pal); else stPalette(&d[2], 16, pal); return screen(&d[34], r, pal, "DEGAS", *p); }
    if (n >= 32128 && n <= 32256 && !r && g2(&d[2]) <= 2 && palOk(&d[4], 16)) { t = "NEOchrome picture"; if (!p) return true; r = g2(&d[2]); if (r == 2) monoPal(&d[4], pal); else stPalette(&d[4], 16, pal); return screen(&d[128], r, pal, "NEOchrome", *p); }
    if (n > 100 && r >= 0x8000 && r <= 0x8002 && palOk(&d[2], 16) && degasPacked(d, s)) { t = "DEGAS picture"; if (!p) return true; r &= 3; if (r == 2) monoPal(&d[2], pal); else stPalette(&d[2], 16, pal); return screen(&s[0], r, pal, "DEGAS", *p); }
    if (n == 51104 && palOk(&d[32000], 199 * 48)) { t = "Spectrum 512 picture"; if (!p) return true; return spectrum(Bytes(d.begin(), d.begin() + 32000), Bytes(d.begin() + 32000, d.end()), "Spectrum 512", *p); }
    if (d[0] == 'S' && d[1] == 'P' && !g2(&d[2]) && spc(d, s, c)) { t = "Spectrum 512 picture"; if (!p) return true; return spectrum(s, c, "Spectrum 512", *p); }
    if (d[0] == 'C' && d[1] == 'A' && d[2] < 2 && d[3] < 3) { r = d[3]; int k = r == 2 ? 0 : 1 << resP[r]; if (n > (size_t)4 + k * 2 && palOk(&d[4], k) && crack(d, s, 4 + k * 2)) { t = "Crack Art picture"; if (!p) return true; if (r == 2) monoPal(0, pal); else stPalette(&d[4], k, pal); return screen(&s[0], r, pal, "Crack Art", *p); } }
    if (!memcmp(&d[0], "pM8", 3) && (d[3] == '5' || d[3] == '6') && stad(d, s)) { t = "STAD picture"; if (!p) return true; monoPal(0, pal); return screen(&s[0], 2, pal, "STAD", *p); }
    if (e == "doo" && n == 32000) { t = "Doodle picture"; if (!p) return true; monoPal(0, pal); return screen(&d[0], 2, pal, "Doodle", *p); }
    if (gemHead(d) && (e == "img" || e == "ximg")) { t = "GEM image"; Picture q; if (!p) return true; return gem(d, *p); }
    { size_t at; int z; if (n < 45000 && tiny(d, p ? &s : 0, at, z) && palOk(&d[at], 16)) { t = "Tiny picture"; if (!p) return true; if (z == 2) monoPal(&d[at], pal); else stPalette(&d[at], 16, pal); return screen(&s[0], z, pal, "Tiny", *p); } }
    return false;
}
bool stPicture(const Bytes &d, const std::string &name, std::string &t) { return stLoad(d, name, 0, t); }
bool loadSt(const Bytes &d, const std::string &name, Picture &p, std::string &err) { std::string t; err = "This picture is damaged or not supported."; return stLoad(d, name, &p, t); }
const char *windowsPicture(const Bytes &d) { if (d.size() < 32) return 0; if (!memcmp(&d[0], "\x89PNG\r\n\x1a\n", 8)) return "PNG"; if (d[0] == 255 && d[1] == 0xd8 && d[2] == 255) return "JPEG"; if (!memcmp(&d[0], "GIF87a", 6) || !memcmp(&d[0], "GIF89a", 6)) return "GIF"; if (d[0] == 'B' && d[1] == 'M' && !d[6] && !d[7] && !d[8] && !d[9] && d[14] >= 12 && d[14] <= 124 && !d[15]) return "BMP"; return 0; }
// ---------------------------------------------------------------- making an IFF
const IffSize iffSizes[] = { { "Same size as the picture", 0, 0 }, { "320 x 200 (lo-res, NTSC)", 320, 200 }, { "320 x 256 (lo-res, PAL)", 320, 256 }, { "640 x 200 (hi-res, NTSC)", 640, 200 }, { "640 x 256 (hi-res, PAL)", 640, 256 }, { "320 x 400 (lo-res interlaced, NTSC)", 320, 400 }, { "320 x 512 (lo-res interlaced, PAL)", 320, 512 }, { "640 x 400 (hi-res interlaced, NTSC)", 640, 400 }, { "640 x 512 (hi-res interlaced, PAL)", 640, 512 } }; const int iffSizeCount = sizeof iffSizes / sizeof *iffSizes;
const IffColors iffColors[] = { { "2", 1, false, false }, { "4", 2, false, false }, { "8", 3, false, false }, { "16", 4, false, false }, { "32", 5, false, false }, { "HAM (4096 colors)", 6, true, false }, { "64 (AGA)", 6, false, true }, { "128 (AGA)", 7, false, true }, { "256 (AGA)", 8, false, true }, { "HAM8 (AGA)", 8, true, true } }; const int iffColorCount = sizeof iffColors / sizeof *iffColors;
struct F3 { float c[3]; };
static void resample(const std::vector<F3> &s, int sw, int sh, std::vector<F3> &o, int w, int h, double x0, double y0, double cw, double ch) {          // cw x ch of the source at x0,y0 becomes w x h
    auto axis = [](int n, int sn, double a, double len, std::vector<std::vector<std::pair<int, float> > > &t) { double k = len / n; t.resize(n); for (int i = 0; i < n; i++) { double b = a + i * k, e = b + k; if (k < 1) { t[i].push_back(std::make_pair(std::max(0, std::min(sn - 1, (int)floor((b + e) / 2))), 1.f)); continue; } double sum = 0; for (int j = std::max(0, (int)floor(b)); j < e - 1e-9 && j < sn; j++) { double v = std::min(e, j + 1.0) - std::max(b, (double)j); if (v > 0) { t[i].push_back(std::make_pair(j, (float)v)); sum += v; } } if (t[i].empty()) t[i].push_back(std::make_pair(std::max(0, std::min(sn - 1, (int)b)), 1.f)); else for (auto &z : t[i]) z.second /= sum; } };
    std::vector<std::vector<std::pair<int, float> > > X, Y; axis(w, sw, x0, cw, X); axis(h, sh, y0, ch, Y); std::vector<F3> m((size_t)w * sh); std::vector<char> use(sh, 0); for (auto &r : Y) for (auto &z : r) use[z.first] = 1;
    for (int y = 0; y < sh; y++) if (use[y]) for (int x = 0; x < w; x++) { F3 v = { { 0, 0, 0 } }; for (auto &z : X[x]) for (int k = 0; k < 3; k++) v.c[k] += s[(size_t)y * sw + z.first].c[k] * z.second; m[(size_t)y * w + x] = v; }
    o.assign((size_t)w * h, F3()); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { F3 v = { { 0, 0, 0 } }; for (auto &z : Y[y]) for (int k = 0; k < 3; k++) v.c[k] += m[(size_t)z.first * w + x].c[k] * z.second; o[(size_t)y * w + x] = v; }
}
static int snap(float v, bool aga) { int i = std::max(0, std::min(255, (int)(v + .5f))); return aga ? i : (i * 15 + 127) / 255 * 17; }
static u32 pack3(const F3 &f, bool aga) { return snap(f.c[0], aga) << 16 | snap(f.c[1], aga) << 8 | snap(f.c[2], aga); }
static const float W3[3] = { .30f, .59f, .20f };
static float dist(const F3 &a, u32 p) { float s = 0; for (int k = 0; k < 3; k++) { float e = a.c[k] - (int)(p >> (16 - k * 8) & 255); s += e * e * W3[k]; } return s; }
static std::vector<u32> palette(const std::vector<F3> &im, int n, bool aga) {
    std::map<u32, int> ex; for (size_t i = 0; i < im.size() && (int)ex.size() <= n; i++) ex[pack3(im[i], aga)]++; std::vector<u32> pal; if ((int)ex.size() <= n) for (auto &z : ex) pal.push_back(z.first);
    else {
        struct Cell { double c[3]; double n; }; std::vector<Cell> hs(32768); for (auto &z : hs) memset(&z, 0, sizeof z); for (auto &f : im) { int q[3]; for (int k = 0; k < 3; k++) q[k] = std::max(0, std::min(31, (int)(f.c[k] / 8))); Cell &z = hs[q[0] << 10 | q[1] << 5 | q[2]]; for (int k = 0; k < 3; k++) z.c[k] += f.c[k]; z.n++; }
        std::vector<Cell> pt; for (auto &z : hs) if (z.n) { for (int k = 0; k < 3; k++) z.c[k] /= z.n; pt.push_back(z); } struct Box { int a, b; }; std::vector<Box> bx(1, Box{ 0, (int)pt.size() });
        while ((int)bx.size() < n) { double best = 0; int bi = -1, ba = 0; for (size_t i = 0; i < bx.size(); i++) { if (bx[i].b - bx[i].a < 2) continue; for (int k = 0; k < 3; k++) { double s = 0, q = 0, c = 0; for (int j = bx[i].a; j < bx[i].b; j++) { s += pt[j].c[k] * pt[j].n; q += pt[j].c[k] * pt[j].c[k] * pt[j].n; c += pt[j].n; } double v = (q - s * s / c) * W3[k]; if (v > best) { best = v; bi = i; ba = k; } } } if (bi < 0) break; Box b = bx[bi]; std::sort(pt.begin() + b.a, pt.begin() + b.b, [ba](const Cell &x, const Cell &y) { return x.c[ba] < y.c[ba]; }); double s = 0, c = 0; for (int j = b.a; j < b.b; j++) { s += pt[j].c[ba] * pt[j].n; c += pt[j].n; } s /= c; int m = b.a + 1; while (m < b.b - 1 && pt[m].c[ba] < s) m++; bx[bi].b = m; bx.push_back(Box{ m, b.b }); }
        std::vector<F3> c; for (auto &b : bx) { double s[4] = { 0, 0, 0, 0 }; for (int j = b.a; j < b.b; j++) { for (int k = 0; k < 3; k++) s[k] += pt[j].c[k] * pt[j].n; s[3] += pt[j].n; } F3 f; for (int k = 0; k < 3; k++) f.c[k] = s[k] / s[3]; c.push_back(f); }
        for (int it = 0; it < 8; it++) { std::vector<double> s(c.size() * 4, 0); for (auto &z : pt) { float bd = 1e30f; int bi = 0; for (size_t i = 0; i < c.size(); i++) { float e = 0; for (int k = 0; k < 3; k++) { float v = z.c[k] - c[i].c[k]; e += v * v * W3[k]; } if (e < bd) { bd = e; bi = i; } } for (int k = 0; k < 3; k++) s[bi * 4 + k] += z.c[k] * z.n; s[bi * 4 + 3] += z.n; } for (size_t i = 0; i < c.size(); i++) if (s[i * 4 + 3]) for (int k = 0; k < 3; k++) c[i].c[k] = s[i * 4 + k] / s[i * 4 + 3]; }
        for (auto &f : c) pal.push_back(pack3(f, aga)); std::sort(pal.begin(), pal.end()); pal.erase(std::unique(pal.begin(), pal.end()), pal.end());
    }
    auto lum = [](u32 p) { return (p >> 16) * 30 + (p >> 8 & 255) * 59 + (p & 255) * 11; }; std::stable_sort(pal.begin(), pal.end(), [&](u32 a, u32 b) { return lum(a) < lum(b); }); return pal;        // darkest first: color 0 is also the border
}
static void put4(Bytes &o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back(v >> i); }
static void chunk(Bytes &o, const char *id, const Bytes &d) { o.insert(o.end(), id, id + 4); put4(o, d.size()); o.insert(o.end(), d.begin(), d.end()); if (d.size() & 1) o.push_back(0); }
bool makeIff(const Picture &p, const IffOptions &op, Bytes &out, std::string &err) {
    err = "This picture could not be converted."; if (p.w < 1 || p.h < 1) return false; const IffColors &co = iffColors[op.colors]; int sw = p.w, sh = p.h, W = iffSizes[op.size].w, H = iffSizes[op.size].h; std::vector<F3> s(p.px.size()), im; for (size_t i = 0; i < s.size(); i++) for (int k = 0; k < 3; k++) s[i].c[k] = p.px[i] >> (16 - k * 8) & 255;
    if (!W) { W = sw; H = sh; if (W > 1280 || H > 1024) { double z = std::min(1280.0 / W, 1024.0 / H); W = std::max(1, (int)(W * z)); H = std::max(1, (int)(H * z)); } resample(s, sw, sh, im, W, H, 0, 0, sw, sh); }
    else if (sw == W && sh == H) im = s;
    else {
        double shape = (double)sw * p.sx / (sh * p.sy), full = 4.0 / 3, grid = (double)W / H; for (double g : { grid, grid / 2, grid * 2, 1.6, 1.25 }) if (fabs(shape - g) < .012) full = shape;                       // drawn for a whole screen: use all of it
        double rel = shape / full; int w = W, h = H; if (op.fit == 0) { if (rel > 1) h = std::max(1, (int)(H / rel + .5)); else w = std::max(1, (int)(W * rel + .5)); } double cw = sw, ch = sh; if (op.fit == 1) { if (rel > 1) cw = sw / rel; else ch = sh * rel; }
        std::vector<F3> t; resample(s, sw, sh, t, w, h, (sw - cw) / 2, (sh - ch) / 2, cw, ch); im.assign((size_t)W * H, F3()); for (auto &z : im) z.c[0] = z.c[1] = z.c[2] = 0; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) im[(size_t)(y + (H - h) / 2) * W + x + (W - w) / 2] = t[(size_t)y * w + x];
    }
    int np = co.planes, nc = co.ham ? 1 << (np - 2) : 1 << np; bool aga = co.aga; std::vector<u32> pal = palette(im, nc, aga); if (co.ham && aga) for (auto &z : pal) z &= 0xfcfcfc; std::vector<u8> ix((size_t)W * H); std::vector<F3> e0(W + 2), e1(W + 2); for (auto &z : e0) z = F3{ { 0, 0, 0 } };
    bool exact = true; if (!co.ham && op.dither) { for (size_t i = 0; i < im.size() && exact; i++) exact = std::find(pal.begin(), pal.end(), pack3(im[i], aga)) != pal.end(); } std::map<u32, int> memo; bool dith = op.dither && (co.ham || !exact);
    for (int y = 0; y < H; y++) { for (auto &z : e1) z = F3{ { 0, 0, 0 } }; u32 hold = pal[0]; for (int x = 0; x < W; x++) {
        F3 v = im[(size_t)y * W + x]; if (dith) for (int k = 0; k < 3; k++) v.c[k] = std::max(0.f, std::min(255.f, v.c[k] + e0[x + 1].c[k])); int bi = 0; u32 got; auto near = [&]() { u32 key = pack3(v, true); auto it = memo.find(key); if (it != memo.end()) return it->second; F3 q = { { (float)(key >> 16), (float)(key >> 8 & 255), (float)(key & 255) } }; float bd = 1e30f; int b = 0; for (size_t i = 0; i < pal.size(); i++) { float t = dist(q, pal[i]); if (t < bd) { bd = t; b = i; } } if (memo.size() < 400000) memo[key] = b; return b; };
        bi = near(); got = pal[bi]; if (co.ham) { float bd = dist(v, got); int bits = np - 2; for (int k = 0; k < 3; k++) { int lv = bits == 4 ? std::max(0, std::min(15, (int)(v.c[k] / 17 + .5f))) : std::max(0, std::min(63, (int)(v.c[k] / 4.047f + .5f))), full = bits == 4 ? lv * 17 : lv << 2 | lv >> 4, sf = 16 - k * 8; u32 c = (hold & ~(0xffu << sf)) | full << sf; float t = dist(v, c); if (t < bd) { bd = t; got = c; bi = (k == 0 ? 2 : k == 1 ? 3 : 1) << bits | lv; } } hold = got; }
        ix[(size_t)y * W + x] = bi; if (dith) for (int k = 0; k < 3; k++) { float er = (v.c[k] - (int)(got >> (16 - k * 8) & 255)) * (co.ham ? .7f : .9f); e0[x + 2 <= W + 1 ? x + 2 : W + 1].c[k] += er * 7 / 16; e1[x].c[k] += er * 3 / 16; e1[x + 1].c[k] += er * 5 / 16; e1[x + 2].c[k] += er / 16; } } e0.swap(e1); }
    Bytes b, h, cm, body, cg; int rb = (W + 15) / 16 * 2; h = { (u8)(W >> 8), (u8)W, (u8)(H >> 8), (u8)H, 0, 0, 0, 0, (u8)np, 0, 1, 0, 0, 0, 10, 11, 0, 0, 0, 0 }; bool hi = W > 400, lace = H > 290; int pw = std::max(W, hi ? 640 : 320), ph = std::max(H, H > 512 ? H : H > 400 ? 512 : lace ? 400 : H > 200 ? 256 : 200); h[14] = hi ? lace ? 10 : 5 : lace ? 20 : 10; h[15] = 11; h[16] = pw >> 8; h[17] = pw; h[18] = ph >> 8; h[19] = ph;
    pal.resize(nc, 0); for (u32 v : pal) { cm.push_back(v >> 16); cm.push_back(v >> 8); cm.push_back(v); } put4(cg, (hi ? 0x8000 : 0) | (lace ? 4 : 0) | (co.ham ? 0x800 : 0));
    Bytes l(rb); for (int y = 0; y < H; y++) for (int k = 0; k < np; k++) { std::fill(l.begin(), l.end(), 0); for (int x = 0; x < W; x++) if (ix[(size_t)y * W + x] >> k & 1) l[x / 8] |= 128 >> (x & 7);
        for (int i = 0; i < rb;) { int r = 1; while (i + r < rb && r < 128 && l[i + r] == l[i]) r++; if (r >= 3 || (r == 2 && i + 2 == rb)) { body.push_back(257 - r); body.push_back(l[i]); i += r; continue; } int j = i; while (j < rb && j - i < 128 && !(j + 2 < rb && l[j] == l[j + 1] && l[j] == l[j + 2])) j++; body.push_back(j - i - 1); body.insert(body.end(), l.begin() + i, l.begin() + j); i = j; } }
    b.insert(b.end(), "ILBM", "ILBM" + 4); chunk(b, "BMHD", h); chunk(b, "CMAP", cm); chunk(b, "CAMG", cg); chunk(b, "BODY", body); out.assign("FORM", "FORM" + 4); put4(out, b.size()); out.insert(out.end(), b.begin(), b.end()); err = ""; return true;
}
