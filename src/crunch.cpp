#include "crunch.h"
#include <string.h>
#include <algorithm>
#include "unpack.inc"
static u32 g4(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void p4(Bytes &o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back(v >> i); }
struct Rel { u32 to; std::vector<u32> at; };
struct Hunk { u32 flags = 0, mem = 0, type = 0; Bytes data; std::vector<Rel> rel; };
static bool parse(const Bytes &d, std::vector<Hunk> &h, std::string &why) {
    size_t p = 4, n = d.size(); bool bad = false; auto rd = [&]() -> u32 { if (p + 4 > n) { bad = true; return 0; } p += 4; return g4(&d[p - 4]); }; why = "it is not a standard Amiga program";
    if (n < 32 || g4(&d[0]) != 0x3f3 || rd()) return false; u32 cnt = rd(), first = rd(), last = rd(); if (bad || first || last + 1 != cnt || !cnt || cnt > 2000) return false; h.assign(cnt, Hunk());
    for (u32 i = 0; i < cnt; i++) { u32 v = rd(); if (v >> 30 == 3) { why = "it uses special memory settings"; return false; } h[i].flags = v & 0xc0000000; h[i].mem = (v & 0x3fffffff) * 4; if (h[i].mem > 16u << 20) return false; }
    int cur = -1; bool open = false; while (p < n && !bad) { u32 t = rd() & 0x3fffffff; switch (t) {
        case 0x3e9: case 0x3ea: case 0x3eb: { if (++cur >= (int)cnt) return false; u32 l = (rd() & 0x3fffffff); if (bad || l > 4u << 20) return false; h[cur].type = t; open = true; if (t != 0x3eb) { if (l * 4 > n - p || l * 4 > h[cur].mem) return false; h[cur].data.assign(d.begin() + p, d.begin() + p + l * 4); p += l * 4; } break; }
        case 0x3ec: case 0x3f7: case 0x3fc: { if (cur < 0) return false; bool sh = t != 0x3ec; auto r = [&]() -> u32 { if (!sh) return rd(); if (p + 2 > n) { bad = true; return 0; } p += 2; return d[p - 2] << 8 | d[p - 1]; }; while (u32 k = r()) { Rel x; x.to = r(); if (x.to >= cnt || k > n) return false; while (k-- && !bad) { u32 o = r(); if (o + 4 > h[cur].data.size() || o & 1) return false; x.at.push_back(o); } h[cur].rel.push_back(x); if (bad) return false; } if (sh) p = (p + 3) & ~(size_t)3; break; }
        case 0x3f0: while (u32 k = rd()) { p += (size_t)(k & 0xffffff) * 4 + 4; if (p > n) return false; } break; case 0x3e8: case 0x3f1: { u32 l = rd(); if (l > n) return false; p += (size_t)l * 4; break; } case 0x3f2: open = false; if (cur + 1 == (int)cnt && p < n) { why = "it has extra data after the program, which it probably loads itself"; return false; } break;
        case 0x3f5: case 0x3f6: why = "it loads parts of itself while running (overlays)"; return false; default: return false; } } (void)open; if (bad || cur + 1 != (int)cnt || h[0].type != 0x3e9) return false; return true;
}
bool isCrunched(const Bytes &d) { size_t n = sizeof loader; if (d.size() < n + 60 || g4(&d[0]) != 0x3f3) return false; size_t at = 20 + (size_t)std::min(g4(&d[8]), 3000u) * 4 + 8; return at + n <= d.size() && !memcmp(&d[at], loader, n); }
static bool endsWith(const std::string &s, const char *e) { size_t n = strlen(e); if (s.size() < n) return false; for (size_t i = 0; i < n; i++) if (tolower((u8)s[s.size() - n + i]) != e[i]) return false; return true; }
bool crunchable(const Bytes &d, const std::string &name, std::string &why) {
    static const char *sys[] = { ".library", ".device", ".resource", ".datatype", ".class", ".gadget", ".image", ".font", ".mui", ".mcc", ".mcp", ".handler", "-handler", ".audio", ".chip", ".card", ".monitor", "filesystem" }; for (size_t i = 0; i < sizeof sys / sizeof *sys; i++) if (endsWith(name, sys[i])) { why = "it is part of the system, not a program that is started"; return false; }
    if (isCrunched(d)) { why = "it is crunched already"; return false; } std::vector<Hunk> h; if (!parse(d, h, why)) return false; const Bytes &c = h[0].data; if (c.size() < 8) return false;
    if ((c[0] == 0x70 && c[2] == 0x4e && c[3] == 0x75)) { why = "it is a system file, not a program that is started"; return false; }                 // fonts, libraries and drivers begin by returning at once
    for (size_t k = 0; k < h.size(); k++) for (size_t i = 0; i < h[k].rel.size(); i++) if (h[k].rel[i].to == k) for (size_t j = 0; j < h[k].rel[i].at.size(); j++) { u32 o = h[k].rel[i].at[j]; const Bytes &x = h[k].data; if (o >= 2 && x[o - 2] == 0x4a && x[o - 1] == 0xfc && g4(&x[o]) == o - 2) { why = "it is a library, driver or resident module"; return false; } }
    return true;
}
// ---------------------------------------------------------------- packing: literals and matches with interleaved gamma codes, cheapest path
static int gbits(u32 v) { int n = 1; while (v >>= 1) n += 2; return n; }
struct Out { Bytes o; size_t at = 0; int left = 0; void bit(int b) { if (!left) { at = o.size(); o.push_back(0); left = 8; } o[at] |= b << --left; } void gamma(u32 v) { int k = 31; while (!(v >> k)) k--; while (k--) { bit(0); bit(v >> k & 1); } bit(1); } };
struct Way { u32 cost; int from; u32 off; u32 len; char kind; char prev; };                                                                              // kind 0 literals, 1 repeated offset, 2 new offset
static bool pack(const Bytes &d, Bytes &res, bool (*tick)(int), int base, int span) {
    int n = d.size(); const u32 INF = 0x3fffffff; std::vector<Way> L(n + 1), M(n + 1); std::vector<u32> lo(n + 1, 1), mo(n + 1, 1); for (int i = 0; i <= n; i++) L[i].cost = M[i].cost = INF; std::vector<int> head(65536, -1), prev(n, -1); std::vector<int> run(n + 1, 0);
    const int MAXOFF = 65536; M[0].cost = 0; M[0].from = -1; int idle = 0;                                   // inside a very long match there is nothing worth looking for
    for (int i = 0; i < n; i++) {
        if (tick && !(i & 4095) && !tick(base + (int)((long long)span * i / n))) return false;
        // one more literal, either continuing a run or starting one after a match
        for (int s = 0; s < 2; s++) { u32 c; int st, r; char pv; u32 off; if (!s) { if (L[i].cost >= INF) continue; st = L[i].from; r = L[i].len + 1; c = L[i].cost - gbits(L[i].len) + gbits(r) + 8; pv = L[i].prev; off = lo[i]; } else { if (M[i].cost >= INF) continue; st = i; r = 1; c = M[i].cost + (i ? 1 : 0) + 1 + 8; pv = 1; off = mo[i]; } if (c < L[i + 1].cost) { L[i + 1].cost = c; L[i + 1].from = st; L[i + 1].len = r; L[i + 1].kind = 0; L[i + 1].prev = pv; lo[i + 1] = off; } }
        if (i >= idle && L[i].cost < INF && (int)lo[i] <= i) { u32 o = lo[i]; int l = 0; while (i + l < n && d[i + l] == d[i + l - o]) { l++; if (l < 64 || i + l == n || d[i + l] != d[i + l - o] || !(l & 63)) { u32 c = L[i].cost + 1 + gbits(l); if (c < M[i + l].cost) { Way w = { c, i, o, (u32)l, 1, 0 }; M[i + l] = w; mo[i + l] = o; } } if (l > 20000) break; } if (l > 600) idle = i + l - 300; }
        if (i + 1 < n) { u32 b0 = L[i].cost, b1 = i ? M[i].cost : INF; u32 bc = std::min(b0, b1); char pv = b1 <= b0; int key = d[i] << 8 | d[i + 1]; int best = 1, tries = 1200; if (bc < INF && i >= idle) for (int j = head[key]; j >= 0 && i - j <= MAXOFF && tries--; j = prev[j]) { if (best > 1 && (i + best >= n || d[j + best] != d[i + best])) continue; int l = 0; while (i + l < n && l < 65000 && d[j + l] == d[i + l]) l++; if (l <= best) continue; u32 o = i - j, cb = bc + 1 + gbits((o - 1) / 256 + 1) + 8;
                for (int q = best + 1; q <= l; q++) { if (q > 96 && q < l && (q & 31)) continue; u32 c = cb + gbits(q - 1); if (c < M[i + q].cost) { Way w = { c, i, o, (u32)q, 2, pv }; M[i + q] = w; mo[i + q] = o; } } best = l; if (l > 600) idle = std::max(idle, i + l - 300); if (l > 2000 || i + l >= n) break; } prev[i] = head[key]; head[key] = i; }
    }
    std::vector<Way> path; int i = n; int s = L[n].cost <= M[n].cost ? 0 : 1; while (i > 0) { const Way &w = s ? M[i] : L[i]; if (w.cost >= INF || w.from < 0) return false; path.push_back(w); i = w.from; s = w.kind == 1 ? 0 : w.kind == 0 ? 1 : w.prev; }
    std::reverse(path.begin(), path.end()); Out o; int at = 0; bool firstLit = true; for (size_t k = 0; k < path.size(); k++) { const Way &w = path[k]; if (w.kind == 0) { if (!firstLit) o.bit(0); firstLit = false; o.gamma(w.len); o.o.insert(o.o.end(), d.begin() + at, d.begin() + at + w.len); } else if (w.kind == 1) { o.bit(0); o.gamma(w.len); } else { o.bit(1); o.gamma((w.off - 1) / 256 + 1); o.o.push_back((w.off - 1) & 255); o.gamma(w.len - 1); } at += w.len; }
    o.bit(1); o.gamma(257); res = o.o; return true;
}
static bool unpackCheck(const Bytes &s, const Bytes &want) {                    // the same steps as the 68000 code
    size_t p = 0; int left = 0; u8 cur = 0; bool bad = false; auto byte = [&]() -> u8 { if (p >= s.size()) { bad = true; return 255; } return s[p++]; }; auto bit = [&]() { if (!left) { cur = byte(); left = 8; } return cur >> --left & 1; }; auto gamma = [&]() { u32 v = 1; while (!bad && !bit()) v = v * 2 + bit(); return v; };
    Bytes o; u32 off = 1; auto copy = [&](u32 l) { if (off > o.size()) { bad = true; return; } while (l-- && o.size() <= want.size()) o.push_back(o[o.size() - off]); };
    bool lit = true; while (!bad && o.size() <= want.size()) { if (lit) { u32 l = gamma(); while (l-- && !bad) o.push_back(byte()); if (!bit()) { copy(gamma()); lit = !bit(); continue; } } u32 h = gamma(); if (h == 257) break; off = (h - 1) * 256 + byte() + 1; copy(gamma() + 1); lit = !bit(); }
    return !bad && o == want && p == s.size();
}
bool crunchProgram(const Bytes &d, Bytes &out, std::string &err, bool (*tick)(int)) {
    std::vector<Hunk> h; if (!parse(d, h, err)) return false; size_t total = 0, done = 0; for (size_t i = 0; i < h.size(); i++) { Bytes &x = h[i].data; while (!x.empty() && !x.back()) x.pop_back(); total += x.size(); } if (!total) return false;       // zeros at the end come free with an empty hunk
    Bytes packed, table, rel; err = "the crunched version did not pass its own check, so the original was kept"; for (size_t i = 0; i < h.size(); i++) { Bytes z; if (h[i].data.empty()) { table.push_back(0); continue; } int a = (int)(done * 100 / total); done += h[i].data.size(); if (!pack(h[i].data, z, tick, a, (int)(done * 100 / total) - a)) { if (tick) err = ""; return false; } if (!unpackCheck(z, h[i].data)) return false; packed.insert(packed.end(), z.begin(), z.end()); table.push_back(1); } table.push_back(2);
    for (size_t i = 0; i < h.size(); i++) { std::vector<std::vector<u32> > by(h.size()); for (size_t k = 0; k < h[i].rel.size(); k++) { std::vector<u32> &v = by[h[i].rel[k].to]; v.insert(v.end(), h[i].rel[k].at.begin(), h[i].rel[k].at.end()); } for (size_t t = 0; t < by.size(); t++) { std::vector<u32> &v = by[t]; if (v.empty()) continue; std::sort(v.begin(), v.end()); rel.push_back((t + 1) >> 8); rel.push_back(t + 1); p4(rel, v.size()); u32 last = 0; for (size_t k = 0; k < v.size(); k++) { u32 dl = v[k] - last; last = v[k]; if (dl && dl / 2 < 256) rel.push_back(dl / 2); else { rel.push_back(0); p4(rel, dl); } } } rel.push_back(0); rel.push_back(0); }
    Bytes z; if (!pack(rel, z, 0, 0, 0) || !unpackCheck(z, rel)) return false; packed.insert(packed.end(), z.begin(), z.end()); while (packed.size() & 3) packed.push_back(0); Bytes code(loader, loader + sizeof loader); code.insert(code.end(), table.begin(), table.end()); while (code.size() & 3) code.push_back(0); size_t rs = (rel.size() + 3) & ~(size_t)3;
    out.clear(); u32 n = h.size() + 3; p4(out, 0x3f3); p4(out, 0); p4(out, n); p4(out, 0); p4(out, n - 1); p4(out, code.size() / 4); p4(out, packed.size() / 4); p4(out, rs / 4); for (size_t i = 0; i < h.size(); i++) p4(out, h[i].flags | std::max(h[i].mem / 4, 1u));
    p4(out, 0x3e9); p4(out, code.size() / 4); out.insert(out.end(), code.begin(), code.end()); p4(out, 0x3f2); p4(out, 0x3ea); p4(out, packed.size() / 4); out.insert(out.end(), packed.begin(), packed.end()); p4(out, 0x3f2); p4(out, 0x3eb); p4(out, rs / 4); p4(out, 0x3f2); for (size_t i = 0; i < h.size(); i++) { p4(out, 0x3eb); p4(out, std::max(h[i].mem / 4, 1u)); p4(out, 0x3f2); }
    err = ""; return true;
}
