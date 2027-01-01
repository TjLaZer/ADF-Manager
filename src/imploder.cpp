#include "imploder.h"
#include <string.h>
#include <algorithm>
static u32 g4(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; } static u32 g2(const u8 *p) { return p[0] << 8 | p[1]; }
static void p4(Bytes &o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back(v >> i); } static void w4(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
// One stream: literals, then again and again a match, the number of literals that follow it, and its distance. Bits come from bytes of the same stream.
// The length picks the column (0-3) for the other two. The Imploder reads the stream from its end and writes the data from its end.
static const u8 litBase[4] = { 6, 10, 10, 18 }, litBits[8] = { 2, 3, 3, 4, 4, 5, 7, 14 };
struct Tables { u32 base[8]; u8 bits[12]; };             // distances: 0 + bits[0-3], 10 + bits[4-7] + base[0-3], 11 + bits[8-11] + base[4-7]. Bit 7 of bits: its first 8 are a byte of the stream
struct In { const u8 *d; size_t at; int buf; bool bad; int byte() { if (!at) { bad = true; return 0; } return d[--at]; } int bit() { buf <<= 1; int c = buf >> 8; buf &= 255; if (!buf) { int b = byte(); c = b >> 7; buf = (b << 1 | 1) & 255; } return c; } u32 bits(int n, u32 v = 0) { while (n-- > 0) v = v << 1 | bit(); return v; } };
static bool explode(In &in, const Tables &t, u32 lit, size_t size, u32 steps, Bytes *o, size_t &n) {      // to o, in the order it is written, so the data comes out backwards; or only n, how much it is. steps 0: until size
    n = 0; for (;;) {
        if (lit > size - n) return false; n += lit; while (lit-- && !in.bad) { int b = in.byte(); if (o) o->push_back(b); } if (in.bad) return false; if (steps ? !--steps : n == size) return true;
        int c, len; if (!in.bit()) { len = 2; c = 0; } else if (!in.bit()) { len = 3; c = 1; } else if (!in.bit()) { len = 4; c = 2; } else { c = 3; if (!in.bit()) len = 5; else if (!in.bit()) len = in.bits(3) + 6; else if (!(len = in.byte())) { if (!steps) return false; len = 256; } }
        if (!in.bit()) lit = in.bit(); else if (!in.bit()) lit = in.bits(litBits[c]) + 2; else lit = in.bits(litBits[c + 4]) + litBase[c];
        u32 base = 0; int k = c; if (in.bit()) { bool far = in.bit(); base = t.base[c + (far ? 4 : 0)]; k += far ? 8 : 4; } int b = t.bits[k]; u32 off = b & 128 ? in.bits(b & 15, in.byte()) : in.bits(b); off += base + 1; if (in.bad || off > n || (size_t)len > size - n) return false; n += len; if (o) for (size_t f = o->size() - off; len--; f++) o->push_back((*o)[f]); }
}
// ---------------------------------------------------------------- programs crunched by the Imploder ("normal" ones, which carry their own unpacker)
static const u8 mark[12] = { 6, 10, 10, 18, 2, 3, 3, 4, 4, 5, 7, 14 };
static size_t markAt(const Bytes &d, size_t a, size_t e) { e = std::min(e, d.size()); if (e < 12) return 0; Bytes::const_iterator i = std::search(d.begin() + std::min(a, e), d.begin() + e, mark, mark + 12); return i == d.begin() + e ? 0 : i - d.begin(); }
bool isImploded(const Bytes &d) { if (d.size() < 600 || g4(&d[0]) != 0x3f3 || g4(&d[4]) || g4(&d[8]) < 5 || g4(&d[8]) > 1000) return false; size_t m = markAt(d, 0, 6000); return m > 0x136 && g2(&d[m - 0x136 + 6]) == 0xd3fc && g2(&d[m - 0x136 + 0x16]) == 0x383c; }
bool explodeProgram(const Bytes &d, Bytes &out, std::string &err) {
    err = "This program was crunched by a version of the Imploder that is not known here."; if (!isImploded(d)) return false; u32 n = g4(&d[8]); size_t p = 20 + (size_t)n * 4, z = d.size(); if (g4(&d[12]) || g4(&d[16]) + 1 != n || p > z) return false; std::vector<std::pair<size_t, size_t> > at; std::vector<u32> type;
    while (p + 4 <= z) { u32 t = g4(&d[p]) & 0x3fffffff; p += 4; if (t == 0x3f2) continue; if (p + 4 > z) break; u32 l = g4(&d[p]) & 0x3fffffff; if (t == 0x3ec) { while (p + 4 <= z && (l = g4(&d[p]))) { if (l > z) return false; p += 8 + (size_t)l * 4; } p += 4; continue; } p += 4; if (t < 0x3e9 || t > 0x3eb || l > z * 64) return false; if (t == 0x3eb) l = 0; if (p + (size_t)l * 4 > z) return false; at.push_back(std::make_pair(p, (size_t)l * 4)); type.push_back(t); p += (size_t)l * 4; }
    if (at.size() != n) return false; size_t c = 0, m = 0; for (size_t i = 1; i + 2 < n + 1 && !m; i++) if (type[i] == 0x3e9 && (m = markAt(d, at[i].first, at[i].first + at[i].second))) c = i; if (!m || c < 2 || c + 1 >= n || type[c + 1] == 0x3eb || m - 0x136 < at[c].first || m + 0xb8 > at[c].first + at[c].second) return false;
    const u8 *q = &d[m - 0x136], *st = q + 0x1e6; Tables t; for (int i = 0; i < 8; i++) t.base[i] = g2(q + 0x188 + i * 2); for (int i = 0; i < 12; i++) { t.bits[i] = q[0x198 + i]; if (!t.bits[i] || (t.bits[i] & 127) > 17) return false; } u32 from = g4(q + 8), steps = g4(st + 4); if (from > at[c + 1].second || !steps || steps > z * 8) return false;
    size_t room = 64, len, spare = 24 + c * 16; for (size_t i = 1; i < c; i++) room += (size_t)(g4(&d[20 + i * 4]) & 0x3fffffff) * 12 + 64; In in = { &d[at[c + 1].first], from, st[2], false }, again = in; err = "This program is damaged, or it was crunched by a version of the Imploder that is not known here."; if (!explode(in, t, g2(st), room, steps, 0, len) || in.at) return false;
    Bytes o; o.reserve(spare + len + 8); o.resize(spare); if (!explode(again, t, g2(st), room, steps, &o, len)) return false;        // measured first: memory is short. The program is written over what has been read, which is why it starts a little later
    size_t k = spare, w = 0; bool bad = false; auto lng = [&]() -> u32 { if (k + 4 > o.size()) { bad = true; return 0; } k += 4; return g4(&o[k - 4]); }; auto put = [&](u32 v) { if (w + 4 > k) { bad = true; return; } w4(&o[w], v); w += 4; };
    put(0x3f3); put(0); put(c - 1); put(0); put(c - 2); for (size_t i = 1; i < c; i++) put(g4(&d[20 + i * 4]));
    for (size_t i = 1; i < c; i++) { size_t mem = (size_t)(g4(&d[20 + i * 4]) & 0x3fffffff) * 4, l = 0; bool any = false; while (!bad) { u32 v = lng(); if (v & 0x80000000) break; if (v & 0x40000000) { while (u32 cnt = lng()) { u32 to = lng(), off = 0; if (bad || to >= c - 1 || cnt > mem) return false; if (!any) put(0x3ec); any = true; put(cnt); put(to); while (cnt--) { off += lng(); if (bad || off + 4 > l || off & 1) return false; put(off); } } } else if (v) { if (l || (size_t)v * 4 > mem || k + (size_t)v * 4 > o.size()) return false; l = (size_t)v * 4; put(i == 1 ? 0x3e9 : 0x3ea); put(v); if (bad) return false; memmove(&o[w], &o[k], l); w += l; k += l; } }
        if (!l) { put(i == 1 ? 0x3e9 : 0x3eb); put(i == 1 ? 0 : mem / 4); } if (any) put(0); put(0x3f2); if (bad) return false; }
    if (k != o.size()) return false; o.resize(w); out.swap(o); err = ""; return true;
}
// ---------------------------------------------------------------- IMP! files
bool explodeData(const Bytes &d, Bytes &out) {
    if (d.size() < 58 || memcmp(&d[0], "IMP!", 4)) return false; size_t size = g4(&d[4]), e = g4(&d[8]); if (e < 12 || e & 1 || e + 46 > d.size() || !size || size > 64u << 20) return false; Bytes s(d.begin(), d.begin() + e); for (int i = 0; i < 4; i++) { s[i] = d[e + 8 + i]; s[4 + i] = d[e + 4 + i]; s[8 + i] = d[e + i]; }
    Tables t; for (int i = 0; i < 8; i++) t.base[i] = g2(&d[e + 18 + i * 2]); for (int i = 0; i < 12; i++) t.bits[i] = d[e + 34 + i]; In in = { &s[0], d[e + 16] & 128 ? e : e - 1, d[e + 17], false }; Bytes o; o.reserve(size); size_t n; if (!explode(in, t, g4(&d[e + 12]), size, 0, &o, n)) return false; std::reverse(o.begin(), o.end()); out.swap(o); return true;
}
static const u8 modes[12][12] = { { 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6 }, { 5, 6, 7, 7, 6, 6, 6, 6, 7, 7, 6, 6 }, { 5, 6, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8 }, { 5, 6, 7, 8, 7, 7, 8, 8, 8, 8, 9, 9 }, { 6, 7, 7, 8, 7, 8, 9, 9, 8, 9, 10, 10 }, { 6, 7, 7, 8, 7, 9, 9, 10, 8, 10, 11, 11 }, { 6, 7, 8, 8, 7, 9, 9, 10, 8, 10, 11, 12 }, { 6, 7, 8, 8, 7, 9, 9, 10, 9, 10, 12, 13 }, { 6, 7, 7, 8, 7, 9, 9, 12, 9, 10, 12, 14 }, { 6, 7, 8, 9, 7, 9, 10, 12, 9, 11, 13, 15 }, { 6, 7, 8, 8, 7, 10, 11, 11, 9, 12, 13, 16 }, { 6, 8, 8, 9, 7, 11, 12, 12, 9, 13, 14, 17 } };   // the Imploder's own
struct Win { std::vector<int> p, v; int a, b, mask; void init(int n) { mask = 1; while (mask < n + 2) mask <<= 1; p.assign(mask, 0); v.assign(mask, 0); mask--; a = b = 0; } void add(int at, int val) { while (b > a && v[(b - 1) & mask] >= val) b--; p[b & mask] = at; v[b & mask] = val; b++; } void drop(int below) { while (b > a && p[a & mask] < below) a++; } };      // the smallest value among the last positions
static bool implode1(const Bytes &s, int mode, Bytes &out, bool (*tick)(int), int base, int span) {      // s: backwards. The cheapest way through it, with a state for each column
#ifdef AMIGA
    const int TRIES = 60;
#else
    const int TRIES = 1000;
#endif
    const int n = s.size(), INF = 0x3fffffff; Tables t; for (int i = 0; i < 12; i++) t.bits[i] = modes[mode][i]; for (int i = 0; i < 4; i++) { t.base[i] = 1u << t.bits[i]; t.base[i + 4] = t.base[i] + (1u << t.bits[i + 4]); } u32 reach[12]; int maxOff = 0; for (int i = 0; i < 4; i++) { reach[i] = t.base[i]; reach[i + 4] = t.base[i + 4]; reach[i + 8] = t.base[i + 4] + (1u << t.bits[i + 8]); maxOff = std::max(maxOff, (int)reach[i + 8]); }
    std::vector<u32> how[4], end(n + 1); for (int i = 0; i < 4; i++) how[i].assign(n + 1, 0); std::vector<int> ring[4]; for (int i = 0; i < 4; i++) ring[i].assign(512, INF); Win win[12]; int lo[12], hi[12], cost[12]; for (int c = 0; c < 4; c++) for (int g = 0; g < 3; g++) { int k = g * 4 + c; lo[k] = g == 0 ? 0 : g == 1 ? 2 : litBase[c]; hi[k] = lo[k] + (g ? 1 << litBits[c + (g - 1) * 4] : 2) - 1; cost[k] = g ? 2 + litBits[c + (g - 1) * 4] : 2; win[k].init(std::min(hi[k] - lo[k] + 1, n + 1)); }
    std::vector<int> head(65536, -1), prev(n, -1); const u8 *a = &s[0];
    for (int j = 0; j <= n; j++) {                       // end[j]: how to be at j with a match to come next: column and literals behind it, or all literals from the start
        if (tick && !(j & (TRIES > 100 ? 4095 : 127)) && !tick(base + (int)((long long)span * j / (n + 1)))) return false; int best = 8 * j; u32 from = 0x80000000u; for (int k = 0; k < 12; k++) { int c = k & 3, p = j - lo[k]; if (p >= 0) { int v = ring[c][p & 511]; if (v != INF) win[k].add(p, v - 8 * p); } win[k].drop(j - hi[k]); if (win[k].b > win[k].a) { int x = win[k].a & win[k].mask, v = win[k].v[x] + 8 * j + cost[k]; if (v < best) { best = v; from = (u32)c << 24 | (j - win[k].p[x]); } } }
        end[j] = from; for (int c = 0; c < 4; c++) ring[c][(j + 256) & 511] = INF; if (j + 1 >= n) continue; int key = a[j] << 8 | a[j + 1], i = head[key], got = 1, tries = TRIES, lim = std::min(255, n - j); prev[j] = i; head[key] = j;
        while (i >= 0 && j - i <= maxOff && tries--) { const u8 *b = a + i, *w = a + j; int here = i; i = prev[i]; if (got > 1 && b[got] != w[got]) continue; int l = 2; while (l < lim && b[l] == w[l]) l++; if (l <= got) continue; u32 off = j - here - 1; int dc[4]; for (int c = 0; c < 4; c++) dc[c] = off < reach[c] ? 1 + t.bits[c] : off < reach[c + 4] ? 2 + t.bits[c + 4] : off < reach[c + 8] ? 2 + t.bits[c + 8] : INF;
            for (int q = got + 1; q <= l; q++) { int c = q < 5 ? q - 2 : 3; if (dc[c] == INF) continue; int v = best + dc[c] + (q < 6 ? q - 1 : q < 14 ? 8 : 13), &r = ring[c][(j + q) & 511]; if (v < r) { r = v; how[c][j + q] = (u32)q << 18 | off; } } got = l; if (l >= lim) break; }
    }
    struct Tok { int len, lit; u32 off; }; std::vector<Tok> tok; int j = n; while (!(end[j] & 0x80000000u)) { int c = end[j] >> 24, l = end[j] & 0xffffff; u32 h = how[c][j - l]; Tok k = { (int)(h >> 18), l, h & 0x3ffff }; if (!k.len) return false; tok.push_back(k); j -= l + k.len; } for (int i = 0; i < 4; i++) std::vector<u32>().swap(how[i]);
    Bytes o; o.reserve(n / 2); size_t at = 0; int left = 0; auto bit = [&](int b) { if (!left) { at = o.size(); o.push_back(0); left = 8; } o[at] |= b << --left; }; auto bits = [&](u32 v, int k) { while (k--) bit(v >> k & 1); }; u32 first = j; o.insert(o.end(), s.begin(), s.begin() + j); int p = j;
    for (size_t i = tok.size(); i--;) { const Tok &k = tok[i]; int c = k.len < 5 ? k.len - 2 : 3; if (k.len < 6) { for (int x = 2; x < k.len; x++) bit(1); bit(0); } else if (k.len < 14) { bits(30, 5); bits(k.len - 6, 3); } else { bits(31, 5); o.push_back(k.len); }
        if (k.lit < 2) { bit(0); bit(k.lit); } else if (k.lit < 2 + (1 << litBits[c])) { bits(2, 2); bits(k.lit - 2, litBits[c]); } else { bits(3, 2); bits(k.lit - litBase[c], litBits[c + 4]); }
        if (k.off < reach[c]) { bit(0); bits(k.off, t.bits[c]); } else if (k.off < reach[c + 4]) { bits(2, 2); bits(k.off - t.base[c], t.bits[c + 4]); } else { bits(3, 2); bits(k.off - t.base[c + 4], t.bits[c + 8]); } p += k.len; o.insert(o.end(), s.begin() + p, s.begin() + p + k.lit); p += k.lit; }
    if (p != n) return false; bool odd = o.size() & 1; std::reverse(o.begin(), o.end()); if (odd) o.push_back(0); size_t e = o.size(); if (e < 14) return false; o.resize(e + 50); u8 *q = &o[0]; for (int i = 0; i < 4; i++) { q[e + 8 + i] = q[i]; q[e + 4 + i] = q[4 + i]; q[e + i] = q[8 + i]; } memcpy(q, "IMP!", 4); w4(q + 4, n); w4(q + 8, e); w4(q + e + 12, first); q[e + 16] = odd ? 0 : 0xff; q[e + 17] = 0x80; for (int i = 0; i < 8; i++) { q[e + 18 + i * 2] = t.base[i] >> 8; q[e + 19 + i * 2] = t.base[i]; } memcpy(q + e + 34, t.bits, 12); u32 sum = 7; for (size_t i = 0; i < e + 46; i += 2) sum += g2(q + i); w4(q + e + 46, sum); out.swap(o); return true;
}
bool implodeData(const Bytes &d, Bytes &out, bool (*tick)(int), int base, int span) {
    if (d.size() < 64) return false; Bytes s(d.rbegin(), d.rend()), best; int top = 0; while (top < 11 && (2u << modes[top][11]) < d.size()) top++; int low = top;
#ifndef AMIGA
    low = std::max(0, top - 4);                          // the smallest of a few; an Amiga takes the one for its size
#else
    top = low = std::min(top, 8);
#endif
    for (int m = low; m <= top; m++) { Bytes o; if (!implode1(s, m, o, tick, base + span * (m - low) / (top - low + 1), span / (top - low + 1))) { if (tick && !tick(base)) return false; continue; } if (best.empty() || o.size() < best.size()) best.swap(o); } Bytes back; if (best.empty() || !explodeData(best, back) || back != d) return false; out.swap(best); return true;
}
