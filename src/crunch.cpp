#include "crunch.h"
#include <string.h>
#include <algorithm>
#include "imploder.h"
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
bool isCrunched(const Bytes &d) { if (d.size() < 480 || g4(&d[0]) != 0x3f3) return false; size_t at = 20 + (size_t)std::min(g4(&d[8]), 3000u) * 4 + 8; return (at + sizeof loader <= d.size() && !memcmp(&d[at], loader, sizeof loader)) || (at + sizeof loaderImp <= d.size() && !memcmp(&d[at], loaderImp, sizeof loaderImp)); }
static bool endsWith(const std::string &s, const char *e) { size_t n = strlen(e); if (s.size() < n) return false; for (size_t i = 0; i < n; i++) if (tolower((u8)s[s.size() - n + i]) != e[i]) return false; return true; }
bool crunchable(const Bytes &d, const std::string &name, std::string &why) {
    static const char *sys[] = { ".library", ".device", ".resource", ".datatype", ".class", ".gadget", ".image", ".font", ".mui", ".mcc", ".mcp", ".handler", "-handler", ".audio", ".chip", ".card", ".monitor", "filesystem" }; for (size_t i = 0; i < sizeof sys / sizeof *sys; i++) if (endsWith(name, sys[i])) { why = "it is part of the system, not a program that is started"; return false; }
    if (isCrunched(d) || isImploded(d)) { why = "it is crunched already"; return false; } std::vector<Hunk> h; if (!parse(d, h, why)) return false; const Bytes &c = h[0].data; if (c.size() < 8) return false;
    if ((c[0] == 0x70 && c[2] == 0x4e && c[3] == 0x75)) { why = "it is a system file, not a program that is started"; return false; }                 // fonts, libraries and drivers begin by returning at once
    for (size_t k = 0; k < h.size(); k++) for (size_t i = 0; i < h[k].rel.size(); i++) if (h[k].rel[i].to == k) for (size_t j = 0; j < h[k].rel[i].at.size(); j++) { u32 o = h[k].rel[i].at[j]; const Bytes &x = h[k].data; if (o >= 2 && x[o - 2] == 0x4a && x[o - 1] == 0xfc && g4(&x[o]) == o - 2) { why = "it is a library, driver or resident module"; return false; } }
    return true;
}
// ---------------------------------------------------------------- packing: literals and matches with interleaved gamma codes, cheapest path
static int gbits(u32 v) { int n = 1; while (v >>= 1) n += 2; return n; }
struct Out { Bytes o; size_t at = 0; int left = 0; void bit(int b) { if (!left) { at = o.size(); o.push_back(0); left = 8; } o[at] |= b << --left; } void gamma(u32 v) { int k = 31; while (!(v >> k)) k--; while (k--) { bit(0); bit(v >> k & 1); } bit(1); } };
struct Step { int from, len; u32 off; int kind; };                                      // kind 0 literals, 1 repeated offset, 2 new offset
static bool pack(const Bytes &d, Bytes &res, bool (*tick)(int), int base, int span) {
#ifdef AMIGA
    const int TRIES = 100;                                                               // the longest searches would take a 68000 many minutes
#else
    const int TRIES = 1200;
#endif
    // cheapest way to reach every byte, ending with a literal (L) or a match (M). Costs carry the kind in the lowest bits; a length is the distance to where the step began. 22 bytes for each byte of the program
    const int n = d.size(), MAXOFF = 65536; const u32 INF = 0x3fffffff; const u8 *s = n ? &d[0] : 0; std::vector<u32> Lc(n + 1, INF), Mc(n + 1, INF); std::vector<int> Lf(n + 1, -1), Mf(n + 1, -1); std::vector<unsigned short> lo(n + 1, 0), mo(n + 1, 0), prev(n, 0); std::vector<int> head(65536, -1); 
    u8 gb[4096]; gb[0] = 1; for (int i = 1; i < 4096; i++) gb[i] = gbits(i); auto g = [&](u32 v) -> int { return v < 4096 ? gb[v] : gbits(v); };
    Mc[0] = 0; int idle = 0; u32 *mc = &Mc[0]; int *mf = &Mf[0]; unsigned short *mo_ = &mo[0];     // idle: inside a very long match there is nothing worth looking for
    for (int i = 0; i < n; i++) {
        if (tick && !(i & (TRIES > 1000 ? 4095 : 127)) && !tick(base + (int)((long long)span * i / n))) return false; u32 lc = Lc[i] >> 2, mm = (mc[i] & 0x7fffffff) >> 2; bool haveL = Lc[i] != INF, haveM = mc[i] != INF;
        // one more literal, either continuing a run or starting one after a match
        if (haveL) { int r = i - Lf[i]; Lc[i + 1] = (lc - g(r) + g(r + 1) + 8) << 2; Lf[i + 1] = Lf[i]; lo[i + 1] = lo[i]; } if (haveM) { u32 c = mm + (i ? 1 : 0) + 1 + 8; if (Lc[i + 1] == INF || c < Lc[i + 1] >> 2) { Lc[i + 1] = c << 2; Lf[i + 1] = i; lo[i + 1] = mo_[i]; } }
        if (i >= idle && haveL && lo[i] + 1 <= i) { int o = lo[i] + 1, l = 0; const u8 *a = s + i, *b = a - o; while (i + l < n && a[l] == b[l]) { l++; if (l < 64 || i + l == n || a[l] != b[l] || !(l & 63)) { u32 c = lc + 1 + g(l); if (mc[i + l] == INF || c < (mc[i + l] & 0x7fffffff) >> 2) { mc[i + l] = c << 2 | 1; mf[i + l] = i; mo_[i + l] = o - 1; } } if (l > 20000) break; } if (l > 600) idle = i + l - 300; }
        if (i + 1 < n) { u32 b0 = haveL ? lc : INF, b1 = i && haveM ? mm : INF, bc = std::min(b0, b1); int pv = b1 <= b0, key = s[i] << 8 | s[i + 1], best = 1, tries = TRIES, j = head[key]; const u8 *a = s + i; if (bc < INF && i >= idle) while (j >= 0 && i - j <= MAXOFF && tries--) { const u8 *b = s + j; int here = j; j = prev[j] ? j - prev[j] : -1; if (best > 1 && (i + best >= n || b[best] != a[best])) continue; int l = 0, lim = std::min(n - i, 65000); while (l < lim && b[l] == a[l]) l++; if (l <= best) continue; u32 o = i - here, cb = bc + 1 + g((o - 1) / 256 + 1) + 8, bits = 2 | (pv ? 0x80000000u : 0);
                for (int q = best + 1; q <= l; q++) { if (q > 96 && q < l && (q & 31)) continue; u32 c = (cb + g(q - 1)) << 2, &m = mc[i + q]; if (m == INF || c < (m & 0x7ffffffc)) { m = c | bits; mf[i + q] = i; mo_[i + q] = o - 1; } } best = l; if (l > 600) idle = std::max(idle, i + l - 300); if (l > 2000 || i + l >= n) break; } int far = head[key] < 0 ? 0 : i - head[key]; prev[i] = far > 65535 ? 0 : far; head[key] = i; }
    }
    std::vector<Step> path; int i = n; bool lit = Lc[n] != INF && (mc[n] == INF || Lc[n] >> 2 <= (mc[n] & 0x7fffffff) >> 2); while (i > 0) { u32 c = lit ? Lc[i] : mc[i]; int from = lit ? Lf[i] : mf[i]; if (c == INF || from < 0) return false; Step w = { from, i - from, lit ? 0u : mo_[i] + 1u, lit ? 0 : (int)(c & 3) }; path.push_back(w); lit = w.kind == 1 || (w.kind == 2 && !(c >> 31)); i = from; }
    std::reverse(path.begin(), path.end()); Out o; { std::vector<u32>().swap(Lc); std::vector<u32>().swap(Mc); std::vector<int>().swap(Lf); std::vector<int>().swap(Mf); } int at = 0; bool firstLit = true; for (size_t k = 0; k < path.size(); k++) { const Step &w = path[k]; if (w.kind == 0) { if (!firstLit) o.bit(0); firstLit = false; o.gamma(w.len); o.o.insert(o.o.end(), d.begin() + at, d.begin() + at + w.len); } else if (w.kind == 1) { o.bit(0); o.gamma(w.len); } else { o.bit(1); o.gamma((w.off - 1) / 256 + 1); o.o.push_back((w.off - 1) & 255); o.gamma(w.len - 1); } at += w.len; }
    o.bit(1); o.gamma(257); res = o.o; return true;
}
static bool packImp(const Bytes &d, Bytes &res, bool (*tick)(int), int base, int span) {      // an IMP! file without its checksum, or the bytes as they are
    if (implodeData(d, res, tick, base, span) && res.size() < d.size()) { res.resize(res.size() - 4); return true; } if (tick && !tick(base)) return false; res.clear(); p4(res, 0); p4(res, d.size()); res.insert(res.end(), d.begin(), d.end()); if (res.size() & 1) res.push_back(0); return true;
}
static bool unpackCheck(const Bytes &s, const Bytes &want) {                    // the same steps as the 68000 code
    size_t p = 0; int left = 0; u8 cur = 0; bool bad = false; auto byte = [&]() -> u8 { if (p >= s.size()) { bad = true; return 255; } return s[p++]; }; auto bit = [&]() { if (!left) { cur = byte(); left = 8; } return cur >> --left & 1; }; auto gamma = [&]() { u32 v = 1; while (!bad && !bit()) v = v * 2 + bit(); return v; };
    Bytes o; u32 off = 1; auto copy = [&](u32 l) { if (off > o.size()) { bad = true; return; } while (l-- && o.size() <= want.size()) o.push_back(o[o.size() - off]); };
    bool lit = true; while (!bad && o.size() <= want.size()) { if (lit) { u32 l = gamma(); while (l-- && !bad) o.push_back(byte()); if (!bit()) { copy(gamma()); lit = !bit(); continue; } } u32 h = gamma(); if (h == 257) break; off = (h - 1) * 256 + byte() + 1; copy(gamma() + 1); lit = !bit(); }
    return !bad && o == want && p == s.size();
}
bool crunchProgram(const Bytes &d, Bytes &out, std::string &err, bool (*tick)(int), bool imp) {
    std::vector<Hunk> h; if (!parse(d, h, err)) return false; size_t total = 0, done = 0; for (size_t i = 0; i < h.size(); i++) { Bytes &x = h[i].data; while (!x.empty() && !x.back()) x.pop_back(); total += x.size(); } if (!total) return false;       // zeros at the end come free with an empty hunk
    Bytes packed, table, rel; err = "the crunched version did not pass its own check, so the original was kept"; for (size_t i = 0; i < h.size(); i++) { Bytes z; if (h[i].data.empty()) { table.push_back(0); continue; } int a = (int)(done * 100 / total); done += h[i].data.size(); if (!(imp ? packImp : pack)(h[i].data, z, tick, a, (int)(done * 100 / total) - a)) { if (tick) err = ""; return false; } if (!imp && !unpackCheck(z, h[i].data)) return false; packed.insert(packed.end(), z.begin(), z.end()); table.push_back(1); } table.push_back(2);
    for (size_t i = 0; i < h.size(); i++) { std::vector<std::vector<u32> > by(h.size()); for (size_t k = 0; k < h[i].rel.size(); k++) { std::vector<u32> &v = by[h[i].rel[k].to]; v.insert(v.end(), h[i].rel[k].at.begin(), h[i].rel[k].at.end()); } for (size_t t = 0; t < by.size(); t++) { std::vector<u32> &v = by[t]; if (v.empty()) continue; std::sort(v.begin(), v.end()); rel.push_back((t + 1) >> 8); rel.push_back(t + 1); p4(rel, v.size()); u32 last = 0; for (size_t k = 0; k < v.size(); k++) { u32 dl = v[k] - last; last = v[k]; if (dl && dl / 2 < 256) rel.push_back(dl / 2); else { rel.push_back(0); p4(rel, dl); } } } rel.push_back(0); rel.push_back(0); }
    Bytes z; if (!(imp ? packImp : pack)(rel, z, 0, 0, 0) || (!imp && !unpackCheck(z, rel))) return false; packed.insert(packed.end(), z.begin(), z.end()); while (packed.size() & 3) packed.push_back(0); Bytes code(imp ? loaderImp : loader, imp ? loaderImp + sizeof loaderImp : loader + sizeof loader); code.insert(code.end(), table.begin(), table.end()); while (code.size() & 3) code.push_back(0); size_t rs = (rel.size() + 3) & ~(size_t)3;
    out.clear(); u32 n = h.size() + 3; p4(out, 0x3f3); p4(out, 0); p4(out, n); p4(out, 0); p4(out, n - 1); p4(out, code.size() / 4); p4(out, packed.size() / 4); p4(out, rs / 4); for (size_t i = 0; i < h.size(); i++) p4(out, h[i].flags | std::max(h[i].mem / 4, 1u));
    p4(out, 0x3e9); p4(out, code.size() / 4); out.insert(out.end(), code.begin(), code.end()); p4(out, 0x3f2); p4(out, 0x3ea); p4(out, packed.size() / 4); out.insert(out.end(), packed.begin(), packed.end()); p4(out, 0x3f2); p4(out, 0x3eb); p4(out, rs / 4); p4(out, 0x3f2); for (size_t i = 0; i < h.size(); i++) { p4(out, 0x3eb); p4(out, std::max(h[i].mem / 4, 1u)); p4(out, 0x3f2); }
    err = ""; return true;
}
