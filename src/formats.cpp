#include "formats.h"
#include "picture.h"
#include "imploder.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <algorithm>
#include <map>
#include <set>
#ifndef LITE                                             // LITE: the Amiga's main program, which leaves unpacking and disassembling to its other parts
#include <zlib.h>
#include <ancient/ancient.hpp>
#include <capstone/capstone.h>
extern "C" {
#include <lhasa.h>
}
#include "lvo.inc"
#endif
static u32 g4(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static u32 g2(const u8 *p) { return p[0] << 8 | p[1]; }
static std::string fmt(const char *f, ...) { char t[600]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); return t; }
static bool is(const Bytes &d, size_t o, const char *id) { return d.size() >= o + 4 && !memcmp(&d[o], id, 4); }
// ---------------------------------------------------------------- crunched files
bool isDms(const Bytes &d) { return is(d, 0, "DMS!"); }
bool isLha(const Bytes &d) { return d.size() > 22 && d[2] == '-' && d[3] == 'l' && (d[4] == 'h' || d[4] == 'z') && d[6] == '-'; }
#ifndef LITE
static bool gzipped(const Bytes &d) { return d.size() > 18 && d[0] == 0x1f && d[1] == 0x8b; }
static bool powerPacked(const Bytes &d) { static const char *id[] = { "PP20", "PP11", "PX20", "CHFC", "DEN!", "DXS9", "H.D.", "RVV!" }; for (int i = 0; i < 8; i++) if (is(d, 0, id[i])) return d[4] >= 6 || i == 2; return false; }
bool isPacked(const Bytes &d) { return d.size() > 12 && !isDms(d) && (isImploded(d) || gzipped(d) || powerPacked(d) || ancient::Decompressor::scan(d)); }
bool unpack(const Bytes &d, Bytes &out, std::string &name, std::string &err) {
    if (isImploded(d)) { name = "Imploder"; return explodeProgram(d, out, err); }
    try {
        ancient::Decompressor x(d, true, true); name = x.getName(); { size_t c = name.find(": "); if (c != std::string::npos) name = name.substr(name.compare(0, 3, "XPK") ? c + 2 : 0); }
        if (x.getRawSize() && *x.getRawSize() > (32u << 20)) { err = "The unpacked file would be too big."; return false; }
        out = x.decompress(true); return true;
    } catch (const ancient::VerificationError &) { err = "The file is damaged (its checksum is wrong)."; }
    catch (const std::exception &) { err = "The file is damaged, or uses a password."; }
    return false;
}
bool dmsToAdf(const Bytes &d, Bytes &adf, std::string &err) {
    try {
        ancient::Decompressor x(d, true, true); Bytes o = x.decompress(true);
        size_t size = x.getImageSize().value_or(o.size()), off = x.getImageOffset().value_or(0); if (size > 1900000 || off + o.size() > size) { err = "This DMS does not hold a standard floppy disk."; return false; }
        adf.assign(std::max(size, (size_t)901120), 0); std::copy(o.begin(), o.end(), adf.begin() + off); return true;
    } catch (const std::exception &) { err = d.size() > 12 && d[11] & 2 ? "This DMS is protected with a password, which is not supported." : "This DMS is damaged and cannot be unpacked."; }
    return false;
}
// ---------------------------------------------------------------- LHA
struct Mem { const u8 *p; size_t n; };
static int memRead(void *h, void *b, size_t n) { Mem *m = (Mem *)h; n = std::min(n, m->n); memcpy(b, m->p, n); m->p += n; m->n -= n; return n; }
static int memSkip(void *h, size_t n) { Mem *m = (Mem *)h; if (n > m->n) return 0; m->p += n; m->n -= n; return 1; }
void lhaAttributes(const LHAFileHeader *h, u32 &prot, std::string &com) {
    const u8 *r = h->raw_data; size_t n = h->raw_data_len; int attr = 0; prot = 0; bool ami = h->os_type == LHA_OS_TYPE_AMIGA, dos = h->os_type == 'M' || h->os_type == 'w' || h->os_type == 'W';
    if (n < 24) return;
    if (r[20] < 2) { attr = r[19]; size_t l = r[21]; const u8 *q = r + 22; if (22 + l <= n) { const u8 *z = (const u8 *)memchr(q, 0, l); if (z) com.assign((const char *)z + 1, q + l - z - 1); } }
    if (r[20] == 1 || r[20] == 2) {               // extended headers: 40 attributes, 71 comment
        size_t p = r[20] == 2 ? 24 : 22 + r[21] + 3; while (p + 2 <= n) { size_t l = r[p] | r[p + 1] << 8; if (l < 3 || p + l > n) break; const u8 *q = r + p + 2; if (q[0] == 0x40 && l >= 4 && !dos) attr = q[1]; if (q[0] == 0x71) com.assign((const char *)q + 1, l - 3); p += l; }
    }
    if (ami || (!dos && r[20] == 0 && attr != 0x20)) prot = attr & 0xff;
    size_t z = com.find('\0'); if (z != std::string::npos) com.resize(z); if (com.size() > 79) com.resize(79);
}
AmiDate fromUnix(unsigned t) { AmiDate a = { 0, 0, 0 }; time_t k = t; struct tm *m = localtime(&k); if (!m || t < 252460800u) return a; int y = m->tm_year + 1900; a.days = (y - 1978) * 365 + (y - 1977) / 4 + m->tm_yday; a.mins = m->tm_hour * 60 + m->tm_min; a.ticks = m->tm_sec * 50; return a; }
bool lhaToVolume(const Bytes &d, const std::string &label, Adf &v, std::string &err) {
    static const LHAInputStreamType io = { memRead, memSkip, 0 }; Mem m = { d.data(), d.size() }; v = Adf(); v.beginArchive(label);
    LHAInputStream *in = lha_input_stream_new(&io, &m); LHAReader *r = lha_reader_new(in); lha_reader_set_dir_policy(r, LHA_READER_DIR_PLAIN); size_t total = 0; int bad = 0;
    for (LHAFileHeader *h; (h = lha_reader_next_file(r)) != 0;) {
        int dir = v.root; std::string p = h->path ? h->path : ""; bool isdir = !strcmp(h->compress_method, LHA_COMPRESS_TYPE_DIR); if (h->symlink_target) continue;
        u32 prot; std::string com; lhaAttributes(h, prot, com); AmiDate dt = fromUnix(h->timestamp);
        for (size_t i = 0; i < p.size();) { size_t e = p.find('/', i); if (e == std::string::npos) e = p.size(); std::string s = p.substr(i, e - i); i = e + 1; if (s.empty() || s == ".") continue; size_t c = s.rfind(':'); if (c != std::string::npos) s = s.substr(c + 1); if (!s.empty()) dir = v.archiveDir(dir, s, dt); }
        if (isdir || !h->filename) continue;
        if (h->length > (64u << 20) || (total += h->length) > (128u << 20)) { err = "The archive is too big to open here."; lha_reader_free(r); lha_input_stream_free(in); return false; }
        Bytes o(h->length); size_t n = 0, k; while (n < o.size() && (k = lha_reader_read(r, &o[n], o.size() - n)) > 0) n += k; bool ok = n == o.size(); o.resize(n);
        if (ok) { unsigned c = 0; for (size_t i = 0; i < n; i++) { c ^= o[i]; for (int b = 0; b < 8; b++) c = c & 1 ? c >> 1 ^ 0xa001 : c >> 1; } ok = c == h->crc; } if (!ok) bad++;
        v.archiveFile(dir, h->filename, o, dt, prot, com, ok);
    }
    lha_reader_free(r); lha_input_stream_free(in); if (v.list(v.root).empty()) { err = "No files could be read from this archive. It may be damaged."; return false; } if (bad) err = fmt("%d file(s) in this archive are damaged.", bad); return true;
}
#else
static const char *packer(const Bytes &d) { static const char *id[][2] = { { "PP20", "PowerPacker" }, { "PX20", "PowerPacker" }, { "IMP!", "Imploder" }, { "ATN!", "Imploder" }, { "CrM2", "Crunch-Mania" }, { "CrM!", "Crunch-Mania" }, { "Crm2", "Crunch-Mania" }, { "Crm!", "Crunch-Mania" }, { "XPKF", "XPK" }, { "RNC\1", "RNC" }, { "RNC\2", "RNC" }, { "S404", "StoneCracker" }, { "S403", "StoneCracker" }, { "S401", "StoneCracker" }, { "S310", "StoneCracker" }, { "TPWM", "TurboPacker" }, { "Ice!", "Pack-Ice" }, { "ICE!", "Pack-Ice" }, { "FIRE", "Fire" }, { "LSD!", "LSD" }, { "MMCM", "MMCMP" } }; if (d.size() < 14) return 0; if (d[0] == 0x1f && d[1] == 0x8b) return "GZip"; for (auto &x : id) if (is(d, 0, x[0])) return x[1]; return 0; }
bool isPacked(const Bytes &d) { return packer(d) != 0 || isImploded(d); }
#endif
// ---------------------------------------------------------------- pictures
static bool chunks(const Bytes &d, size_t a, size_t e, std::map<std::string, std::pair<size_t, size_t> > &m) {
    e = std::min(e, d.size()); while (a + 8 <= e) { size_t n = g4(&d[a + 4]), k = std::min(n, e - a - 8); std::string id((const char *)&d[a], 4); if (!m.count(id)) m[id] = std::make_pair(a + 8, k); if (n > e) break; a += 8 + n + (n & 1); } return !m.empty();
}
static bool picForm(const Bytes &d, size_t &at) {
    if (!is(d, 0, "FORM") || d.size() < 40) return false; if (is(d, 8, "ILBM") || is(d, 8, "PBM ")) { at = 0; return true; }
    if (is(d, 8, "ANIM") && is(d, 12, "FORM") && is(d, 20, "ILBM")) { at = 12; return true; } return false;
}
bool loadIlbm(const Bytes &d, Picture &p, std::string &err) {
    size_t at; std::map<std::string, std::pair<size_t, size_t> > c; err = "This picture is damaged or not supported.";
    if (!picForm(d, at)) return false; chunks(d, at + 12, at + 8 + (size_t)g4(&d[at + 4]), c); if (!c.count("BMHD") || c["BMHD"].second < 20 || !c.count("BODY")) return false;
    const u8 *h = &d[c["BMHD"].first]; int w = g2(h), ht = g2(h + 2), np = h[8], mask = h[9], comp = h[10]; bool pbm = is(d, at + 8, "PBM "); if (!w || !ht || w > 8192 || ht > 8192 || comp > 1 || !np || (np > 8 && np != 24) || (pbm && np > 8)) return false;
    u32 camg = c.count("CAMG") && c["CAMG"].second >= 4 ? g4(&d[c["CAMG"].first]) : 0; std::vector<u32> pal(256, 0); int nc = 0;
    if (c.count("CMAP")) { const u8 *q = &d[c["CMAP"].first]; nc = std::min((int)c["CMAP"].second / 3, 256); int lo = 0; for (int i = 0; i < nc * 3; i++) lo |= q[i] & 15; for (int i = 0; i < nc; i++) { u32 v = 0; for (int k = 0; k < 3; k++) { int x = q[i * 3 + k]; if (!lo) x |= x >> 4; v = v << 8 | x; } pal[i] = v; } }
    else for (int i = 0, n = np < 8 ? 1 << np : 256; i < n; i++) pal[i] = (u32)(n > 1 ? i * 255 / (n - 1) : 0) * 0x10101;
    bool ham = camg & 0x800 && (np == 6 || np == 8), ehb = !ham && np == 6 && (camg & 0x80 || (nc && nc <= 32)); if (ehb) for (int i = 0; i < 32; i++) pal[i + 32] = pal[i] >> 1 & 0x7f7f7f;
    size_t rb = pbm ? (w + 1) & ~1 : (w + 15) / 16 * 2, rows = pbm ? 1 : np + (mask == 1), need = rb * rows * ht, o = c["BODY"].first, e = o + c["BODY"].second; Bytes b; b.reserve(need);
    if (comp) while (b.size() < need && o < e) { int n = (signed char)d[o++]; if (n >= 0) { size_t k = std::min((size_t)n + 1, e - o); b.insert(b.end(), d.begin() + o, d.begin() + o + k); o += k; } else if (n != -128 && o < e) b.insert(b.end(), 1 - n, d[o++]); }
    else b.assign(d.begin() + o, d.begin() + std::min(e, o + need));
    bool part = b.size() < need; b.resize(need); p.w = w; p.h = ht; p.px.assign((size_t)w * ht, 0);
    for (int y = 0; y < ht; y++) { const u8 *r = &b[y * rb * rows]; u32 hold = pal[0]; if (!pbm && np <= 8 && !ham) { u32 *t = &p.px[(size_t)y * w], *z = t + w; for (int x = 0; t < z; x++) { u8 b[8]; const u8 *s = r + x; for (int k = 0; k < np; k++, s += rb) b[k] = *s; for (int i = 0; i < 8 && t < z; i++) { unsigned v = 0; for (int k = np; k--;) { v += v + (b[k] >> 7); b[k] += b[k]; } *t++ = pal[v]; } } continue; }
      for (int x = 0; x < w; x++) {
        u32 v = 0; if (pbm) v = r[x]; else for (int k = 0; k < np; k++) v |= (u32)(r[k * rb + x / 8] >> (7 - x % 8) & 1) << k; u32 rgb;
        if (np == 24) rgb = (v & 0xff) << 16 | (v & 0xff00) | v >> 16;
        else if (ham) { int s = np - 2; u32 m = v >> s, q = v & ((1 << s) - 1), l = s == 4 ? q * 17 : q << 2 | q >> 4; if (!m) hold = pal[q]; else { int sh = m == 1 ? 0 : m == 2 ? 16 : 8; hold = (hold & ~(0xffu << sh)) | l << sh; } rgb = hold; }
        else rgb = pal[v]; p.px[(size_t)y * w + x] = rgb; } }
    bool lace = camg & 4, hi = camg & 0x8000, sup = (camg & 0x8020) == 0x8020; if (!c.count("CAMG")) { hi = w > 400; lace = ht > 300; } p.sx = p.sy = 1; int col = sup ? 4 : hi ? 2 : 1, row = lace ? 2 : 1; if (row > col) p.sx = row / col; else p.sy = col / row;
    p.info = fmt("%d x %d, ", w, ht) + (np == 24 ? "24-bit" : ham ? np == 6 ? "HAM" : "HAM8" : ehb ? "64 colors (half-brite)" : fmt("%d colors", 1 << np)); if (sup) p.info += ", super hi-res"; else if (hi) p.info += ", hi-res"; if (lace) p.info += ", interlaced"; if (at) p.info += ", first frame of an animation"; if (part) p.info += " (incomplete)"; return true;
}
#ifdef AMIGA
enum { HEXW = 15 };                                     // most screens show 77 letters
#else
enum { HEXW = 26 };
#endif
#ifndef LITE
static void be4(Bytes &o, u32 v) { for (int i = 24; i >= 0; i -= 8) o.push_back(v >> i); }
static void chunk(Bytes &o, const char *id, const Bytes &d) { be4(o, d.size()); size_t a = o.size(); o.insert(o.end(), id, id + 4); o.insert(o.end(), d.begin(), d.end()); be4(o, crc32(0, &o[a], o.size() - a)); }
Bytes toPng(const Picture &p, bool shape) {
    int sx = shape ? p.sx : 1, sy = shape ? p.sy : 1; Bytes raw; raw.reserve((size_t)(p.w * sx * 3 + 1) * p.h * sy); for (int y = 0; y < p.h * sy; y++) { raw.push_back(0); for (int x = 0; x < p.w; x++) for (int k = 0; k < sx; k++) { u32 v = p.px[(size_t)(y / sy) * p.w + x]; raw.push_back(v >> 16); raw.push_back(v >> 8); raw.push_back(v); } }
    uLongf n = compressBound(raw.size()); Bytes z(n), o = { 137, 80, 78, 71, 13, 10, 26, 10 }, h; compress2(&z[0], &n, &raw[0], raw.size(), 9); z.resize(n); be4(h, p.w * sx); be4(h, p.h * sy); h.push_back(8); h.push_back(2); h.resize(13); chunk(o, "IHDR", h); chunk(o, "IDAT", z); chunk(o, "IEND", Bytes()); return o;
}
#endif
// ---------------------------------------------------------------- sounds
static void fib(const u8 *s, size_t n, std::vector<signed char> &o) { static const signed char t[16] = { -34, -21, -13, -8, -5, -3, -2, -1, 0, 1, 2, 3, 5, 8, 13, 21 }; if (n < 2) return; int x = (signed char)s[1]; for (size_t i = 2; i < n; i++) { x += t[s[i] >> 4]; o.push_back(x); x += t[s[i] & 15]; o.push_back(x); } }
bool load8svx(const Bytes &d, Sound &s, std::string &err) {
    err = "This sound is damaged or not supported."; if (!is(d, 0, "FORM") || !is(d, 8, "8SVX")) return false; std::map<std::string, std::pair<size_t, size_t> > c; chunks(d, 12, 8 + (size_t)g4(&d[4]), c); if (!c.count("VHDR") || c["VHDR"].second < 20 || !c.count("BODY") || !c["BODY"].second) return false;
    const u8 *h = &d[c["VHDR"].first], *b = &d[c["BODY"].first]; size_t n = c["BODY"].second; int comp = h[15], oct = h[14]; s.rate = g2(h + 12); if (comp > 1) return false; if (s.rate < 500) s.rate = 8363; s.ch = c.count("CHAN") && c["CHAN"].second >= 4 && g4(&d[c["CHAN"].first]) == 6 ? 2 : 1;
    std::vector<signed char> x[2]; for (int k = 0; k < s.ch; k++) { const u8 *q = b + n / s.ch * k; size_t z = n / s.ch; if (comp) fib(q, z, x[k]); else x[k].assign((const signed char *)q, (const signed char *)q + z); }
    if (oct > 1) { size_t one = (size_t)g4(h) + g4(h + 4); for (int k = 0; k < s.ch; k++) if (one && one < x[k].size()) x[k].resize(one); } size_t m = s.ch == 2 ? std::min(x[0].size(), x[1].size()) : x[0].size(); if (!m) return false; s.pcm.clear(); for (size_t i = 0; i < m; i++) for (int k = 0; k < s.ch; k++) s.pcm.push_back(x[k][i]);
    s.info = fmt("%d Hz, %s, %d.%d seconds", s.rate, s.ch == 2 ? "stereo" : "mono", (int)((m * 10 + s.rate / 2) / s.rate / 10), (int)((m * 10 + s.rate / 2) / s.rate % 10)); if (oct > 1) s.info += fmt(", first of %d octaves", oct); return true;
}
Bytes toWav(const Sound &s) {
    Bytes o; auto l4 = [&](u32 v) { for (int i = 0; i < 4; i++) o.push_back(v >> i * 8); }; auto id = [&](const char *t) { o.insert(o.end(), t, t + 4); }; u32 n = s.pcm.size();
    id("RIFF"); l4(36 + n + (n & 1)); id("WAVE"); id("fmt "); l4(16); l4(1 | s.ch << 16); l4(s.rate); l4(s.rate * s.ch); l4(s.ch | 8 << 16); id("data"); l4(n); for (u32 i = 0; i < n; i++) o.push_back((u8)(s.pcm[i] + 128)); if (n & 1) o.push_back(128); return o;
}
// ---------------------------------------------------------------- what is it?
Kind identify(const Bytes &d, const std::string &name, std::string &t) {
    size_t at; std::string e; { size_t i = name.rfind('.'); if (i != std::string::npos) for (e = name.substr(i); i < name.size(); i++) e[i - (name.size() - e.size())] = tolower((u8)name[i]); }
    if (d.empty()) { t = "Empty"; return K_OTHER; } if (isDms(d)) { t = "DMS disk"; return K_DISK; } if (isLha(d)) { t = "LHA archive"; return K_ARCHIVE; }
    if (d.size() == 901120 || d.size() == 1802240) { t = "ADF disk"; return K_DISK; } if (d.size() > 18 && d[0] == 0x1f && d[1] == 0x8b && e == ".adz") { t = "ADZ disk"; return K_DISK; }
    if (picForm(d, at)) { const u8 *q = is(d, at + 12, "BMHD") ? &d[at + 20] : 0; t = at ? "Animation" : "Picture"; if (q && !at) t += fmt(" %d x %d", g2(q), g2(q + 2)); return K_PICTURE; } if (is(d, 0, "FORM") && is(d, 8, "8SVX")) { t = "Sound"; return K_SOUND; }
    if (is(d, 0, "FORM") && d.size() > 12) { t = "IFF " + std::string((const char *)&d[8], 4); for (size_t i = 0; i < t.size(); i++) if ((u8)t[i] < 32 || (u8)t[i] > 126) t[i] = '?'; return K_OTHER; }
    if (const char *w = windowsPicture(d)) { t = std::string(w) + " picture"; return K_PICTURE; }
    if (isImploded(d)) { t = "Imploder program"; return K_PACKED; }
#ifdef LITE
    if (const char *w = packer(d)) { t = w; return !strcmp(w, "GZip") && e == ".adz" ? K_DISK : K_PACKED; }
#else
    if (isPacked(d)) { t = "Crunched"; if (gzipped(d)) t = "GZip"; else if (powerPacked(d)) t = "PowerPacker"; else try { ancient::Decompressor x(d, true, false); t = x.getName(); size_t c = t.find(": "); if (c != std::string::npos) t = t.compare(0, 3, "XPK") ? t.substr(c + 2) : t.substr(0, c); } catch (...) {} return K_PACKED; }
#endif
    if (d.size() > 3 && g4(&d[0]) == 0x3f3) { t = "Program"; return K_PROGRAM; } if (isBasic(d)) { t = "AmigaBASIC"; return K_BASIC; } if (d.size() > 4 && g2(&d[0]) == 0xe310) { t = "Workbench icon"; return K_ICON; } if (is(d, 1080, "M.K.") || is(d, 1080, "M!K!") || is(d, 1080, "FLT4")) { t = "Music module"; return K_OTHER; }
    if (d.size() > 4 && g2(&d[0]) == 0x0f00) { t = "Font"; return K_OTHER; } if (stPicture(d, name, t)) return K_PICTURE;
    size_t n = std::min(d.size(), (size_t)4096), odd = 0; bool nul = false; for (size_t i = 0; i < n; i++) { u8 c = d[i]; nul |= !c; odd += (c < 32 && c != 10 && c != 9 && c != 27 && c != 12 && c != 13) || c == 127 || (c > 127 && c < 160); } if (!nul && odd * 50 <= n) { t = "Text"; return K_TEXT; } t = "Data"; return K_OTHER;
}
#ifndef LITE
// ---------------------------------------------------------------- 68000 code
static const char *customReg(u32 a) {
    static std::map<u32, std::string> m; if (m.empty()) {
        static const char *n = "000 BLTDDAT 002 DMACONR 004 VPOSR 006 VHPOSR 008 DSKDATR 00a JOY0DAT 00c JOY1DAT 00e CLXDAT 010 ADKCONR 012 POT0DAT 014 POT1DAT 016 POTGOR 018 SERDATR 01a DSKBYTR 01c INTENAR 01e INTREQR 020 DSKPTH 022 DSKPTL 024 DSKLEN 026 DSKDAT 028 REFPTR 02a VPOSW 02c VHPOSW 02e COPCON 030 SERDAT 032 SERPER 034 POTGO 036 JOYTEST 040 BLTCON0 042 BLTCON1 044 BLTAFWM 046 BLTALWM 048 BLTCPTH 04a BLTCPTL 04c BLTBPTH 04e BLTBPTL 050 BLTAPTH 052 BLTAPTL 054 BLTDPTH 056 BLTDPTL 058 BLTSIZE 05a BLTCON0L 05c BLTSIZV 05e BLTSIZH 060 BLTCMOD 062 BLTBMOD 064 BLTAMOD 066 BLTDMOD 070 BLTCDAT 072 BLTBDAT 074 BLTADAT 07c DENISEID 07e DSKSYNC 080 COP1LCH 082 COP1LCL 084 COP2LCH 086 COP2LCL 088 COPJMP1 08a COPJMP2 08e DIWSTRT 090 DIWSTOP 092 DDFSTRT 094 DDFSTOP 096 DMACON 098 CLXCON 09a INTENA 09c INTREQ 09e ADKCON 100 BPLCON0 102 BPLCON1 104 BPLCON2 106 BPLCON3 108 BPL1MOD 10a BPL2MOD 10c BPLCON4 1dc BEAMCON0 1e4 DIWHIGH 1fc FMODE ";
        for (const char *p = n; *p;) { char r[16]; unsigned x; int k; sscanf(p, "%x %15s %n", &x, r, &k); m[0xdff000 + x] = x ? r : "custom chips"; p += k; }
        for (int i = 0; i < 4; i++) { const char *s[] = { "LCH", "LCL", "LEN", "PER", "VOL", "DAT" }; for (int k = 0; k < 6; k++) m[0xdff0a0 + i * 16 + k * 2] = fmt("AUD%d%s", i, s[k]); }
        for (int i = 0; i < 8; i++) { m[0xdff0e0 + i * 4] = fmt("BPL%dPTH", i + 1); m[0xdff0e2 + i * 4] = fmt("BPL%dPTL", i + 1); m[0xdff110 + i * 2] = fmt("BPL%dDAT", i + 1); m[0xdff120 + i * 4] = fmt("SPR%dPTH", i); m[0xdff122 + i * 4] = fmt("SPR%dPTL", i); const char *s[] = { "POS", "CTL", "DATA", "DATB" }; for (int k = 0; k < 4; k++) m[0xdff140 + i * 8 + k * 2] = fmt("SPR%d%s", i, s[k]); }
        for (int i = 0; i < 32; i++) m[0xdff180 + i * 2] = fmt("COLOR%02d", i);
        const char *cia[] = { "PRA", "PRB", "DDRA", "DDRB", "TALO", "TAHI", "TBLO", "TBHI", "TODLO", "TODMID", "TODHI", 0, "SDR", "ICR", "CRA", "CRB" }; for (int i = 0; i < 16; i++) if (cia[i]) { m[0xbfe001 + i * 256] = std::string("CIAA ") + cia[i]; m[0xbfd000 + i * 256] = std::string("CIAB ") + cia[i]; }
    }
    std::map<u32, std::string>::iterator i = m.find(a & 0xffffff); return i == m.end() ? 0 : i->second.c_str();
}
static bool printable(u8 c) { return (c >= 32 && c < 127) || c >= 161; }
static std::string quote(const u8 *d, size_t n) { std::string s; for (size_t i = 0; i < n; i++) s += d[i] == '\'' ? '`' : (char)d[i]; return s; }
// First pass (targets empty) only collects addresses that the code refers to, so that the second one never decodes across them.
static std::string pass(const u8 *d, size_t n, u32 base, bool boot, const std::vector<std::pair<u32, std::string> > *notes, std::set<u32> &tg, bool emit) {
    csh cs; if (cs_open(CS_ARCH_M68K, (cs_mode)(CS_MODE_BIG_ENDIAN | CS_MODE_M68K_060), &cs) != CS_ERR_OK) return ""; cs_option(cs, CS_OPT_DETAIL, CS_OPT_ON); cs_insn *in = cs_malloc(cs);
    std::string o; o.reserve(n * 20); size_t p = 0, ni = 0; bool exec = boot; u32 areg[8]; bool known[8] = {}; 
    auto line = [&](u32 a, const u8 *b, int k, const std::string &t, const std::string &c) { if (!emit) return; std::string h; for (int i = 0; i < k && i < 10; i += 2) h += i + 1 < k ? fmt("%02X%02X ", b[i], b[i + 1]) : fmt("%02X ", b[i]); std::string l = fmt("%06X  %-*s %s", a, HEXW, h.c_str(), t.c_str()); if (!c.empty()) { if (l.size() < HEXW + 46u) l.resize(HEXW + 46, ' '); l += " ; " + c; } o += l + "\n"; };
    while (p < n) {
        u32 pc = base + p; std::string note; while (notes && ni < notes->size() && (*notes)[ni].first < pc) ni++;
        size_t z = p, t = p; size_t lim = n; if (emit) { std::set<u32>::iterator i = tg.upper_bound(pc); if (i != tg.end() && *i - base < n) lim = *i - base; }
        while (z < lim && !d[z]) z++; while (t < lim && d[t] >= 32 && d[t] < 127) t++; u32 w0 = p + 1 < n ? g2(d + p) : 0; if (w0 == 0x4e75 || w0 == 0x4e71 || w0 == 0x4e73) t = p;
        if (t < lim && printable(d[t]) && t - p >= 8) while (t < lim && printable(d[t])) t++;
        if (z - p >= 16) { size_t k = (z - p) & ~1; line(pc, d + p, 0, fmt("dcb.b      %u, 0", (unsigned)k), ""); p += k; continue; }
        if (t - p >= 8 && (t - p >= 24 || (t < lim && (!d[t] || d[t] == 10 || d[t] == 13)))) {      // text among the code
            size_t k = std::min(t - p, (size_t)60); std::string s = "dc.b       '" + quote(d + p, k) + "'"; p += k; if (p == t) while (p < lim && (!d[p] || d[p] == 10 || d[p] == 13) && p - t < 3) s += fmt(",%d", d[p++]); if (p & 1 && p < lim && !d[p]) { s += ",0"; p++; } line(pc, d, 0, s, ""); if (p & 1 && p < n && p == t + 1 && !printable(d[p])) { line(base + p, d + p, 1, fmt("dc.b       $%02x", d[p]), ""); p++; } continue; }
        u8 win[24] = { 0 }; memcpy(win, d + p, std::min(n - p, sizeof win)); const uint8_t *q = win; size_t left = sizeof win; uint64_t ad = pc;
        if (p & 1 || lim - p < 2 || (lim - p >= 4 && !g4(d + p)) || !cs_disasm_iter(cs, &q, &left, &ad, in) || in->size < 2 || in->size > lim - p || in->id == M68K_INS_INVALID) { int k = p & 1 || lim - p < 2 ? 1 : 2; line(pc, d + p, k, k == 1 ? fmt("dc.b       $%02x", d[p]) : fmt("dc.w       $%04x", g2(d + p)), ""); p += k; continue; }
        const cs_m68k &m = in->detail->m68k; int dst = -1;
        for (int i = 0; i < m.op_count; i++) { const cs_m68k_op &x = m.operands[i]; u32 a = 0; bool have = false, pcrel = false;
            if (x.type == M68K_OP_MEM) { if (x.address_mode == M68K_AM_PCI_DISP) { a = pc + 2 + x.mem.disp; have = pcrel = true; } else if (x.address_mode == M68K_AM_ABSOLUTE_DATA_LONG || x.address_mode == M68K_AM_ABSOLUTE_DATA_SHORT) { a = x.imm; have = true; } else if (x.address_mode == M68K_AM_REGI_ADDR_DISP || x.address_mode == M68K_AM_REGI_ADDR) { int r = x.address_mode == M68K_AM_REGI_ADDR ? x.reg - M68K_REG_A0 : (int)x.mem.base_reg - M68K_REG_A0; if (r >= 0 && r < 8 && known[r]) { a = areg[r] + (x.address_mode == M68K_AM_REGI_ADDR ? 0 : x.mem.disp); have = true; } } }
            if (x.type == M68K_OP_IMM && (x.imm >> 12 == 0xdff || x.imm >> 16 == 0xbf)) { a = x.imm; have = true; }
            if (have && !pcrel) { const char *r = customReg(a); if (r) note += (note.empty() ? "" : ", ") + std::string(r); }
            if (pcrel && a >= base && a < base + n) { if (!emit) tg.insert(a); size_t s = a - base, k = s; while (k < n && printable(d[k]) && k - s < 40) k++; if (k - s >= 4) note += "'" + quote(d + s, k - s) + "'"; }
            if (x.type == M68K_OP_REG && i == m.op_count - 1 && x.reg >= M68K_REG_A0 && x.reg <= M68K_REG_A7) dst = x.reg - M68K_REG_A0; }
        std::string op = in->op_str, mn = in->mnemonic;
        if (!emit) { size_t c = op.rfind('$'); if ((mn[0] == 'b' && mn.find('.') == 3) || !mn.compare(0, 2, "db") || (mn[0] == 'j' && op.find("(pc)") != std::string::npos)) if (c != std::string::npos) { u32 a = strtoul(op.c_str() + c + 1, 0, 16); if (a > base && a < base + n && !(a & 1)) tg.insert(a); } }
        if (mn == "jsr" && op.size() > 7 && op[0] == '-' && op.find("(a6)") != std::string::npos && exec) { int v = strtol(op.c_str() + 2, 0, 16); for (size_t i = 0; i < sizeof execCalls / sizeof *execCalls; i++) if (execCalls[i].off == v) note = std::string("exec ") + execCalls[i].name; }
        if (dst >= 0 && mn.compare(0, 3, "cmp") && mn.compare(0, 3, "tst")) {   // follow address registers that are loaded with a constant
            known[dst] = false; if (dst == 6) exec = false; const cs_m68k_op &x = m.operands[0];
            if ((mn == "lea.l" && x.type == M68K_OP_MEM && (x.address_mode == M68K_AM_ABSOLUTE_DATA_LONG)) || (mn == "movea.l" && x.type == M68K_OP_IMM)) { known[dst] = true; areg[dst] = x.imm; }
            if (dst == 6 && mn == "movea.l" && x.type == M68K_OP_MEM && (x.address_mode == M68K_AM_ABSOLUTE_DATA_SHORT || x.address_mode == M68K_AM_ABSOLUTE_DATA_LONG) && x.imm == 4) exec = true; }
        if (mn.compare(0, 5, "movem") == 0) { size_t c = op.rfind(", "); if (c != std::string::npos && op.compare(c + 2, 1, "a") && op.find("a6") != std::string::npos && op[op.size() - 1] != ')') { exec = false; memset(known, 0, sizeof known); } }
        while (notes && ni < notes->size() && (*notes)[ni].first < pc + in->size) { note += (note.empty() ? "" : ", ") + (*notes)[ni].second; ni++; }
        line(pc, d + p, in->size, fmt("%-10s %s", mn.c_str(), op.c_str()), note); p += in->size;
        if (mn == "rts" || mn == "rte" || mn == "rtr" || (mn == "jmp") || mn == "bra.w" || mn == "bra.b") { o += "\n"; memset(known, 0, sizeof known); if (!boot) exec = false; }
    }
    cs_free(in, 1); cs_close(&cs); return o;
}
std::string disasm(const u8 *d, size_t n, u32 base, bool boot, const std::vector<std::pair<u32, std::string> > *notes, const std::vector<u32> *into) {
    std::set<u32> tg; if (into) tg.insert(into->begin(), into->end()); if (notes) for (size_t i = 0; i < notes->size(); i++) if (!(*notes)[i].second.compare(0, 6, "symbol")) tg.insert((*notes)[i].first);
    pass(d, n, base, boot, notes, tg, false); return pass(d, n, base, boot, notes, tg, true);
}
std::string disasmFile(const Bytes &d) {
    if (d.size() < 24 || g4(&d[0]) != 0x3f3) return "; Not an AmigaDOS program: shown as plain 68000 code from the first byte.\n; Data in the file will look like nonsense instructions.\n\n" + disasm(d.data(), d.size(), 0, false);
    size_t p = 4, n = d.size(); auto rd = [&]() -> u32 { if (p + 4 > n) { p = n + 4; return 0; } p += 4; return g4(&d[p - 4]); }; while (u32 k = rd()) { p += (size_t)std::min(k, 0x100000u) * 4; if (p > n) break; }
    u32 count = rd(), first = rd(), last = rd(); std::string o = fmt("; AmigaDOS program, %u bytes, %u hunks\n", (unsigned)n, count); if (last < first || last - first > 2000) return o + "; The program header is damaged.\n"; for (u32 i = first; i <= last; i++) rd();
    struct H { u32 type; size_t at, len; std::vector<std::pair<u32, std::string> > notes; }; std::vector<H> hs; int cur = -1; bool odd = false;
    while (p + 4 <= n) { u32 t = rd() & 0x3fffffff; if (t == 0x3e9 || t == 0x3ea || t == 0x3eb) { u32 l = rd() & 0x3fffffff; H h; h.type = t; h.at = p; h.len = (size_t)l * 4; if (t != 0x3eb) { if (h.len > n - std::min(p, n)) { odd = true; h.len = p < n ? n - p : 0; } p += h.len; } hs.push_back(h); cur = hs.size() - 1; }
        else if (t == 0x3ec || t == 0x3f7 || t == 0x3fc) { bool sh = t != 0x3ec; auto r = [&]() -> u32 { if (!sh) return rd(); if (p + 2 > n) { p = n + 4; return 0; } p += 2; return g2(&d[p - 2]); }; while (u32 k = r()) { u32 to = r(); while (k-- && p <= n) { u32 off = r(); if (cur >= 0 && off + 4 <= hs[cur].len && hs[cur].type != 0x3eb) hs[cur].notes.push_back(std::make_pair(off, fmt("-> hunk %u + $%x", to, g4(&d[hs[cur].at + off])))); } if (p > n) break; } if (sh) p = (p + 3) & ~(size_t)3; }
        else if (t == 0x3f0) { while (u32 k = rd()) { size_t l = (size_t)(k & 0xffffff) * 4; if (p + l + 4 > n) { p = n; break; } std::string s((const char *)&d[p], l); s = s.c_str(); p += l; u32 v = rd(); if (cur >= 0) hs[cur].notes.push_back(std::make_pair(v, "symbol " + s)); } } else if (t == 0x3f1 || t == 0x3e8) p += (size_t)std::min(rd(), 0x1000000u) * 4; else if (t == 0x3f2) continue; else { odd = true; break; } }
    std::map<u32, std::vector<u32> > into; for (size_t i = 0; i < hs.size(); i++) for (size_t k = 0; k < hs[i].notes.size(); k++) { unsigned a, b; if (sscanf(hs[i].notes[k].second.c_str(), "-> hunk %u + $%x", &a, &b) == 2) into[a].push_back(b); }
    for (size_t i = 0; i < hs.size(); i++) { H &h = hs[i]; std::stable_sort(h.notes.begin(), h.notes.end(), [](const std::pair<u32, std::string> &a, const std::pair<u32, std::string> &b) { return a.first < b.first; }); o += fmt("\n; ---------------- hunk %u: %s, %u bytes", (unsigned)i, h.type == 0x3e9 ? "code" : h.type == 0x3ea ? "data" : "empty space (bss)", (unsigned)h.len); o += h.type == 0x3eb ? "\n" : fmt(", at file offset $%x\n\n", (unsigned)h.at); 
        if (h.type == 0x3e9) o += disasm(&d[0] + h.at, h.len, 0, false, &h.notes, &into[first + i]); else if (h.type == 0x3ea) { size_t show = std::min(h.len, (size_t)65536); for (size_t a = 0; a < show; a += 16) { o += fmt("%06X  ", (unsigned)a); std::string s; for (size_t k = 0; k < 16; k++) if (a + k < show) { u8 c = d[h.at + a + k]; o += fmt("%02X", c); if (k & 1) o += " "; s += printable(c) ? (char)c : '.'; } else o += k & 1 ? "   " : "  "; o += " " + s + "\n"; } if (show < h.len) o += "; (rest of the data left out)\n"; } }
    if (odd) o += "\n; The rest of the file is not in a form this listing understands (overlays, or data added after the program).\n"; return o;
}
std::string bootReport(const Bytes &img, bool ok) {
    static const u8 std2[82] = { 0x43,0xfa,0x00,0x3e,0x70,0x25,0x4e,0xae,0xfd,0xd8,0x4a,0x80,0x67,0x0c,0x22,0x40,0x08,0xe9,0x00,0x06,0x00,0x22,0x4e,0xae,0xfe,0x62,0x43,0xfa,0x00,0x18,0x4e,0xae,0xff,0xa0,0x4a,0x80,0x67,0x0a,0x20,0x40,0x20,0x68,0x00,0x16,0x70,0x00,0x4e,0x75,0x70,0xff,0x4e,0x75,'d','o','s','.','l','i','b','r','a','r','y',0,'e','x','p','a','n','s','i','o','n','.','l','i','b','r','a','r','y',0 };
    Bytes b(img.begin(), img.begin() + 1024); std::string o, all((const char *)&b[0], 1024); bool dos = !memcmp(&b[0], "DOS", 3); Adf s; s.img.assign(1024, 0); memcpy(&s.img[0], &b[0], 1024); s.fs = dos && b[3] < 8 ? b[3] : 0; s.installBoot(); bool one = !memcmp(&s.img[12], &b[12], 38), two = !memcmp(&b[12], std2, 78), empty = true; for (int i = 12; i < 1024; i++) empty &= !b[i];
    o = "; Boot block\n;\n; Starts with: " + (dos ? fmt("DOS%d (%s%s)", b[3], b[3] & 1 ? "FFS" : "OFS", b[3] >= 4 ? ", directory cache" : b[3] >= 2 ? ", international" : "") : std::string("no DOS marker, so an Amiga will not boot it")) + "\n; Checksum:    " + (ok ? "correct, the disk is bootable" : "wrong, so the disk will not boot") + "\n; Code:        ";
    o += empty ? "none" : one ? "standard (any Kickstart)" : two ? "standard (Kickstart 2.0 or newer install)" : "custom: this disk starts from its own code"; o += "\n";
    static const char *vir[][2] = { { "Something wonderful has happened", "SCA virus" }, { "Virus by Byte Bandit", "Byte Bandit virus" }, { "The LAMER Exterminator", "Lamer Exterminator virus" } }; for (int i = 0; i < 3; i++) if (all.find(vir[i][0]) != std::string::npos) o += std::string("; WARNING:     contains text known from the ") + vir[i][1] + "\n";
    if (empty) return o; int code = 1024; while (code > 12 && !b[code - 1]) code--; code = std::min(1024, (code + 1) & ~1); std::string l = disasm(&b[12], code - 12, 12, true);
    if (!one && !two) { if (l.find("DSKLEN") != std::string::npos) o += "; Loads:       reads tracks through the disk hardware (own track loader)\n"; else if (l.find("exec DoIO") != std::string::npos || l.find("exec SendIO") != std::string::npos) o += "; Loads:       reads sectors through trackdisk.device\n"; }
    return o + "\n" + l;
}
#endif
