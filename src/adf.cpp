#include "adf.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <algorithm>
#ifdef AMIGA
static inline u32 g(const u8 *p) { return *(const u32 *)p; }       // blocks start at even addresses
#else
static u32 g(const u8 *p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
#endif
static void s(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static std::string fmt(const char *f, ...) {
    char t[512]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); return t;
}
static u32 total(const u8 *p) { u32 t = 0; for (int i = 0; i < 512; i += 4) t += g(p + i); return t; }
static std::string bstr(const u8 *p, int max) { int n = p[0] > max ? max : p[0]; return std::string((const char *)p + 1, n); }
static void setb(u8 *p, const std::string &v, int max) {
    memset(p, 0, max + 1); int n = std::min((int)v.size(), max); p[0] = n; memcpy(p + 1, v.data(), n);
}
static void setdate(u8 *p, AmiDate d) { s(p, d.days); s(p + 4, d.mins); s(p + 8, d.ticks); }
static int secOf(const u8 *p) { return (int)g(p + 508); }
static bool knownSec(int t) { return t == 2 || t == -3 || t == 3 || t == 4 || t == -4; }

// Boot code: find dos.library and hand over to it (runs on every Kickstart)
static const u8 bootcode[] = {
    0x43,0xfa,0x00,0x18, 0x4e,0xae,0xff,0xa0, 0x4a,0x80, 0x67,0x0a, 0x20,0x40, 0x20,0x68,0x00,0x16,
    0x70,0x00, 0x4e,0x75, 0x70,0xff, 0x60,0xfa, 'd','o','s','.','l','i','b','r','a','r','y',0 };
static u32 bootsum(const u8 *p) {
    u32 t = 0;
    for (int i = 0; i < 1024; i += 4) { if (i == 4) continue; u32 v = g(p + i), o = t; t += v; if (t < o) t++; }
    return ~t;
}

bool Adf::load(const DiskImg &d) {
    if (d.size() >= 8) {
        if (!memcmp(&d[0], "UAE-", 4)) { err = "This is an extended ADF (raw/protected tracks). Only standard ADFs hold files that can be edited."; return false; }
        if (!memcmp(&d[0], "CAPS", 4)) { err = "This is an IPF image, not an ADF."; return false; }
        if (!memcmp(&d[0], "DMS!", 4)) { err = "This is a DMS archive. Unpack it to an ADF first."; return false; }
    }
    if (d.size() < 901120) { err = fmt("The file is %u bytes. A standard ADF is 901120 bytes (or 1802240 for high density).", (unsigned)d.size()); return false; }
    if (d.size() > 1900000) { err = "The file is too big for a floppy image. Hard disk images (HDF) are not supported."; return false; }
    img = d; nb = d.size() >= 1802240 ? 3520 : 1760; root = nb / 2; rescan(); return true;
}
void Adf::rescan() {
    auto b = [this](int n) { return ((const Adf *)this)->b(n); };       // reading must not make the image copy a block
    if (archive) return;
    fs = -1; dos = bmOk = false; errors = 0; ref.assign(nb, 0);
    const u8 *r = b(root);
    const u8 *z = b(0); if (!memcmp(z, "DOS", 3) && z[3] < 8) fs = z[3];
    dos = fs >= 0 && fs < 6 && g(r) == 2 && secOf(r) == 1 && total(r) == 0 && g(r + 12) == 72;
    if (!dos) return;
    int m = bmBlock();
    bmOk = m && g(r + 312) == 0xffffffff && total(b(m)) == 0;
    walk(0);
}
const char *Adf::readOnlyWhy() const {
    if (archive) return "This is an archive, which can be read but not changed here.\n\nCopy the files to a disk to work on them.";
    if (fs >= 4) return "This disk uses the directory-cache format, which this program can read but not change.\n\nTo edit it, copy the files to a new disk.";
    return 0;
}
int Adf::bmBlock() const { u32 m = g(b(root) + 316); return ok(m) ? (int)m : 0; }
bool Adf::mapFree(int n) const { int m = bmBlock(); if (!m) return false; n -= 2; return g(b(m) + 4 + n / 32 * 4) >> (n % 32) & 1; }
void Adf::setMap(int n, bool fr) {
    int m = bmBlock(); if (!m) return; n -= 2; u8 *p = b(m) + 4 + n / 32 * 4; u32 v = g(p), k = 1u << (n % 32);
    s(p, fr ? v | k : v & ~k); sum(m, 0);
}
void Adf::sum(int n, int at) { u8 *p = b(n); s(p + at, 0); s(p + at, 0u - total(p)); }
int Adf::freeBlocks() const { int c = 0; if (dos && !archive && bmBlock()) for (int i = 2; i < nb; i++) c += !ref[i] && mapFree(i); return c; }
int Adf::alloc(int hint) {
    // like AmigaDOS: from the middle of the disk outward to the end, then the first half
    if (hint < root) hint = root;
    for (int k = 0; k < nb - 2; k++) {
        int n = hint + k; if (n >= nb) n = n - nb + 2;
        if (!ref[n] && mapFree(n)) { ref[n] = 1; setMap(n, false); memset(b(n), 0, 512); return n; }
    }
    err = "There is not enough free space on the disk."; return 0;
}
void Adf::release(int n) { if (n < 2 || n >= nb) return; if (ref[n] > 0) ref[n]--; if (!ref[n]) setMap(n, true); }

static int up(int c, bool intl) {
    if (c >= 'a' && c <= 'z') return c - 32;
    if (intl && c >= 224 && c <= 254 && c != 247) return c - 32;
    return c;
}
int Adf::hash(const std::string &n) const {
    u32 h = n.size(); for (size_t i = 0; i < n.size(); i++) h = (h * 13 + up((u8)n[i], intl())) & 0x7ff; return h % 72;
}
bool Adf::sameName(const std::string &x, const std::string &y) const {
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); i++) if (up((u8)x[i], intl()) != up((u8)y[i], intl())) return false;
    return true;
}
bool Adf::goodName(const std::string &n, std::string &why) {
    if (n.empty()) { why = "The name is empty."; return false; }
    if (n.size() > 30) { why = "Amiga names can be at most 30 characters long."; return false; }
    for (size_t i = 0; i < n.size(); i++) {
        u8 c = n[i];
        if (c == '/' || c == ':') { why = "Amiga names cannot contain / or :"; return false; }
        if (c < 32 || c == 127) { why = "The name contains a control character."; return false; }
    }
    return true;
}
std::string Adf::label() const { return archive ? arcLabel : dos ? bstr(b(root) + 432, 30) : ""; }
long long Adf::blocksFor(unsigned long long z) const {
    long long d = (z + dataPer() - 1) / dataPer(); return 1 + d + (d > 72 ? (d - 1) / 72 : 0);
}
bool Adf::entry(int n, Entry &e) const {
    if (archive) { const Node *k = nd(n); if (k) e = k->e; return k != 0; }
    if (!ok(n)) return false; const u8 *p = b(n); int t = secOf(p);
    if (g(p) != 2 || !knownSec(t)) return false;
    e.name = bstr(p + 432, 30); e.comment = t == -3 || t == 2 ? bstr(p + 328, 79) : ""; e.block = n; e.sec = t;
    e.size = t == -3 ? g(p + 324) : 0; e.prot = g(p + 320);
    e.date.days = g(p + 420); e.date.mins = g(p + 424); e.date.ticks = g(p + 428); return true;
}
std::vector<Entry> Adf::list(int dir) const {
    std::vector<Entry> v; if (!dos) return v; if (archive) { for (size_t i = 0; i < node.size(); i++) if (node[i].up == dir) v.push_back(node[i].e); return v; }
    std::vector<char> seen(nb);
    for (int i = 0; i < 72; i++)
        for (u32 n = g(b(dir) + 24 + i * 4); ok(n) && !seen[n]; n = g(b(n) + 496)) {
            seen[n] = 1; Entry e; if (!entry(n, e)) break;
            // a drawer with the wrong parent could make the tree loop; Check Disk reports those
            if (!(e.isDir() && g(b(n) + 500) != (u32)dir)) v.push_back(e);
        }
    return v;
}
bool Adf::find(int dir, const std::string &name, Entry &e) const {
    std::vector<Entry> v = list(dir);
    for (size_t i = 0; i < v.size(); i++) if (sameName(v[i].name, name)) { e = v[i]; return true; }
    return false;
}
// Collect a file's extension and data blocks. False if the chain is broken.
bool Adf::chain(int h, std::vector<int> &ext, std::vector<int> &data) const {
    u32 size = g(b(h) + 324); long long need = ((long long)size + dataPer() - 1) / dataPer();
    std::vector<char> seen(nb); seen[h] = 1; int n = h;
    while ((long long)data.size() < need) {
        for (int i = 0; i < 72 && (long long)data.size() < need; i++) {
            u32 d = g(b(n) + 308 - i * 4); if (!ok(d) || seen[d]) return false; seen[d] = 1; data.push_back(d);
        }
        if ((long long)data.size() == need) break;
        u32 x = g(b(n) + 504); if (!ok(x) || seen[x] || g(b(x)) != 16) return false;
        seen[x] = 1; ext.push_back(x); n = x;
    }
    // tolerate (and own) surplus empty extension blocks
    for (u32 x = g(b(n) + 504); ok(x) && !seen[x] && g(b(x)) == 16; x = g(b(x) + 504)) { seen[x] = 1; ext.push_back(x); }
    return true;
}
bool Adf::read(const Entry &e0, Bytes &out) {
    auto b = [this](int n) { return ((const Adf *)this)->b(n); };       // reading must not make the image copy a block
    out.clear(); Entry e = e0;
    if (archive) { const Node *k = nd(e.block); if (!k || !k->e.isFile()) { err = "Not a file."; return false; } out = k->data; if (!k->good) err = "\"" + e.name + "\" is damaged in this archive."; return k->good; }
    if (e.sec == -4) { if (!entry(g(b(e.block) + 468), e) || !e.isFile()) { err = "The link points to a file that is missing."; return false; } }
    if (!e.isFile()) { err = "Not a file."; return false; }
    std::vector<int> x, d; bool good = chain(e.block, x, d); u32 left = e.size;
    for (size_t i = 0; i < d.size(); i++) {
        const u8 *p = b(d[i]); u32 n = std::min(left, (u32)dataPer());
        if (!ffs()) { if (g(p) != 8 || g(p + 8) != i + 1 || g(p + 12) != n || total(p)) good = false; p += 24; }
        out.insert(out.end(), p, p + n); left -= n;
    }
    if (!good) err = "\"" + e.name + "\" is damaged on this disk (bad block chain or checksum).";
    return good;
}
std::vector<std::string> Adf::filesUsing(const std::vector<int> &bad) const {
    std::vector<std::string> o; if (!dos || archive) return o; std::vector<char> is(nb), seen(nb); for (size_t i = 0; i < bad.size(); i++) if (bad[i] >= 0 && bad[i] < nb) is[bad[i]] = 1;
    std::vector<std::pair<int, std::string> > todo(1, std::make_pair(root, std::string()));
    while (!todo.empty()) {
        int d = todo.back().first; std::string at = todo.back().second; todo.pop_back(); std::vector<Entry> v = list(d);
        for (size_t i = 0; i < v.size(); i++) {
            if (seen[v[i].block]) continue; seen[v[i].block] = 1; bool hit = is[v[i].block]; std::string n = at + v[i].name;
            if (v[i].isDir()) todo.push_back(std::make_pair(v[i].block, n + "/"));
            if (v[i].isFile()) { std::vector<int> x, b; if (!chain(v[i].block, x, b)) hit = true; for (size_t k = 0; k < x.size(); k++) hit |= is[x[k]]; for (size_t k = 0; k < b.size(); k++) hit |= is[b[k]]; }
            if (hit) o.push_back(n);
        }
    }
    return o;
}
bool Adf::canWrite() {
    if (!dos) { err = "This disk has no AmigaDOS file system."; return false; }
    if (readOnlyWhy()) { err = readOnlyWhy(); return false; }
    if (!bmOk) { err = "The disk's free-block map is not valid."; return false; }
    return true;
}
void Adf::touch(int dir, AmiDate now) {
    setdate(b(dir) + 420, now); setdate(b(root) + 472, now); sum(dir); sum(root);
}
void Adf::link(int dir, int n) {                 // keep each chain in ascending block order, as FFS does
    int at = dir, off = 24 + hash(bstr(b(n) + 432, 30)) * 4; u32 nx;
    for (int k = 0; k < nb && ok(nx = g(b(at) + off)) && nx < (u32)n; k++) { at = nx; off = 496; }
    s(b(n) + 496, g(b(at) + off)); s(b(n) + 500, dir); s(b(at) + off, n); sum(n); sum(at);
}
bool Adf::unlink(int n) {
    int dir = g(b(n) + 500);
    if (ok(dir)) for (int i = 0; i < 72; i++) {
        int at = dir, off = 24 + i * 4;
        for (int k = 0; k < nb; k++) {
            u32 x = g(b(at) + off); if (!ok(x)) break;
            if (x == (u32)n) { s(b(at) + off, g(b(n) + 496)); sum(at); s(b(n) + 496, 0); return true; }
            at = x; off = 496;
        }
    }
    err = "The disk's directory structure is damaged; the item could not be unlinked."; return false;
}
bool Adf::mkdir(int dir, const std::string &name, AmiDate now, int *blk) {
    Entry e; if (!canWrite() || !goodName(name, err)) return false;
    if (find(dir, name, e)) { err = "\"" + name + "\" already exists."; return false; }
    int n = alloc(root + 2); if (!n) return false; u8 *p = b(n);
    s(p, 2); s(p + 4, n); s(p + 508, 2); setdate(p + 420, now); setb(p + 432, name, 30);
    link(dir, n); touch(dir, now); if (blk) *blk = n; return true;
}
bool Adf::write(int dir, const std::string &name, const Bytes &d, AmiDate date, u32 prot, const std::string &com, AmiDate now) {
    Entry e; if (!canWrite() || !goodName(name, err)) return false;
    if (find(dir, name, e)) {
        if (!e.isFile()) { err = "\"" + name + "\" already exists and is not a file."; return false; }
        if (!remove(e.block, now)) return false;
    }
    if (blocksFor(d.size()) > freeBlocks()) { err = "There is not enough free space on the disk."; return false; }
    int h = alloc(root + 2), cur = h, slot = 0, prev = 0, hint = h + 1; u32 seq = 0; if (!h) return false;
    u8 *p = b(h); s(p, 2); s(p + 4, h); s(p + 508, (u32)-3); s(p + 320, prot); s(p + 324, d.size());
    setb(p + 328, com, 79); setdate(p + 420, date); setb(p + 432, name, 30);
    for (size_t o = 0; o < d.size(); o += dataPer()) {
        if (slot == 72) {
            int x = alloc(hint); if (!x) return false; hint = x + 1; u8 *q = b(x);
            s(q, 16); s(q + 4, x); s(q + 500, h); s(q + 508, (u32)-3); s(b(cur) + 504, x); sum(cur); cur = x; slot = 0;
        }
        int n = alloc(hint); if (!n) return false; hint = n + 1; seq++;
        u32 len = std::min(d.size() - o, (size_t)dataPer());
        if (ffs()) memcpy(b(n), &d[o], len);
        else {
            u8 *q = b(n); s(q, 8); s(q + 4, h); s(q + 8, seq); s(q + 12, len); memcpy(q + 24, &d[o], len); sum(n);
            if (prev) { s(b(prev) + 16, n); sum(prev); }
        }
        prev = n; if (seq == 1) s(b(h) + 16, n);
        s(b(cur) + 308 - slot * 4, n); s(b(cur) + 8, ++slot);
    }
    sum(cur); sum(h); link(dir, h); touch(dir, now); return true;
}
bool Adf::remove(int n, AmiDate now) {
    Entry e; if (!canWrite()) return false;
    if (!entry(n, e)) { err = "Bad directory entry."; return false; }
    if (e.isLink() || g(b(n) + 472)) { err = "\"" + e.name + "\" is part of an Amiga file link, which this program does not change."; return false; }
    if (e.isDir()) {
        std::vector<Entry> v = list(n);
        for (size_t i = 0; i < v.size(); i++) if (!remove(v[i].block, now)) return false;
    }
    int dir = g(b(n) + 500); std::vector<int> x, d; if (e.isFile()) chain(n, x, d);
    if (!unlink(n)) return false;
    for (size_t i = 0; i < x.size(); i++) release(x[i]);
    for (size_t i = 0; i < d.size(); i++) release(d[i]);
    release(n); touch(dir, now); return true;
}
bool Adf::rename(int n, const std::string &name, AmiDate now) {
    Entry e, o; if (!canWrite() || !goodName(name, err) || !entry(n, e)) return false;
    int dir = g(b(n) + 500); if (!ok(dir)) { err = "The disk's directory structure is damaged."; return false; }
    if (find(dir, name, o) && o.block != n) { err = "\"" + name + "\" already exists."; return false; }
    if (!unlink(n)) return false;
    setb(b(n) + 432, name, 30); link(dir, n); touch(dir, now); return true;
}
bool Adf::move(int n, int to, AmiDate now) {
    Entry e, o; if (!canWrite() || !entry(n, e)) return false; int from = g(b(n) + 500);
    if (from == to) return true;
    int k = 0; for (u32 d = to; ok(d) && k < nb; d = g(b(d) + 500), k++) if (d == (u32)n) { err = "A drawer cannot be moved into itself."; return false; }
    if (find(to, e.name, o)) { err = "\"" + e.name + "\" already exists there."; return false; }
    if (!unlink(n)) return false;
    link(to, n); touch(from, now); touch(to, now); return true;
}
bool Adf::setInfo(int n, u32 prot, const std::string &com, const AmiDate *dt) {
    Entry e; if (!canWrite() || !entry(n, e)) return false;
    if (e.isLink()) { err = "Links cannot be changed."; return false; }
    if (com.size() > 79) { err = "Comments can be at most 79 characters long."; return false; }
    s(b(n) + 320, prot); setb(b(n) + 328, com, 79); if (dt) setdate(b(n) + 420, *dt); sum(n); return true;
}
bool Adf::setLabel(const std::string &n, AmiDate now) {
    if (!dos || archive) { err = dos ? readOnlyWhy() : "This disk has no AmigaDOS file system."; return false; }
    if (!goodName(n, err)) return false;
    setb(b(root) + 432, n, 30); setdate(b(root) + 472, now); sum(root); return true;
}
bool Adf::rebuildMap() {
    if (!dos || readOnlyWhy()) { err = dos ? readOnlyWhy() : "This disk has no AmigaDOS file system."; return false; }
    walk(0); int m = bmBlock();
    if (!m || (ref[m] > 1) || g(b(m)) == 2) {     // pointer missing, or it points into a file
        if (m && ref[m]) ref[m]--;
        m = 0; for (int i = root + 1; i < nb && !m; i++) if (!ref[i]) m = i;
        if (!m) { err = "There is no free block to hold the map."; return false; }
        ref[m] = 1; s(b(root) + 316, m);
    }
    for (int i = 1; i < 25; i++) s(b(root) + 316 + i * 4, 0);
    s(b(root) + 312, 0xffffffff); sum(root); memset(b(m), 0, 512);
    for (int i = 2; i < nb; i++) if (!ref[i]) setMap(i, true);
    sum(m, 0); rescan(); return true;
}
void Adf::note(std::vector<std::string> *rep, const std::string &t) { errors++; if (rep) rep->push_back(t); }
// Visit everything reachable from the root, counting block use and collecting problems.
void Adf::walk(std::vector<std::string> *rep) {
    auto b = [this](int n) { return ((const Adf *)this)->b(n); };       // reading must not make the image copy a block
    ref.assign(nb, 0); errors = 0; ref[root] = 1; if (bmBlock()) ref[bmBlock()]++;
    std::vector<int> todo(1, root); std::vector<std::string> path(1, "");
    std::vector<char> seen(nb); seen[root] = 1;
    while (!todo.empty()) {
        int dir = todo.back(); std::string at = path.back(); todo.pop_back(); path.pop_back();
        if (fs >= 4) for (u32 c = g(b(dir) + 504), k = 0; ok(c) && k < 200 && !seen[c]; c = g(b(c) + 16), k++) { seen[c] = 1; ref[c]++; }
        for (int i = 0; i < 72; i++) for (u32 n = g(b(dir) + 24 + i * 4); n; n = g(b(n) + 496)) {
            Entry e;
            if (!ok(n) || !entry(n, e)) { note(rep, fmt("%s/: a directory entry points to block %u, which is not a file or drawer", at.c_str(), n)); break; }
            std::string nm = at + "/" + e.name;
            if (seen[n]) { note(rep, nm + ": is listed more than once"); break; }
            seen[n] = 1; ref[n]++;
            if (total(b(n))) note(rep, nm + ": header checksum is wrong");
            if (g(b(n) + 4) != n) note(rep, nm + ": header has the wrong block number in it");
            if (g(b(n) + 500) != (u32)dir) note(rep, nm + ": parent pointer is wrong");
            if (hash(e.name) != i) note(rep, nm + ": is filed in the wrong hash slot (AmigaDOS will not find it by name)");
            if (e.isDir()) { todo.push_back(n); path.push_back(nm); }
            if (e.isFile()) {
                std::vector<int> x, d; if (!chain(n, x, d)) note(rep, nm + ": the block list is broken; part of the file is lost");
                for (size_t k = 0; k < x.size(); k++) { ref[x[k]]++; if (total(b(x[k]))) note(rep, nm + fmt(": extension block %d has a bad checksum", x[k])); }
                int bad = 0; for (size_t k = 0; k < d.size(); k++) { ref[d[k]]++; if (!ffs() && (total(b(d[k])) || g(b(d[k])) != 8)) bad++; }
                if (bad) note(rep, nm + fmt(": %d data block(s) with a bad checksum", bad));
            }
        }
    }
    int cross = 0; for (int i = 2; i < nb; i++) cross += ref[i] > 1;
    if (cross) note(rep, fmt("%d block(s) are used by more than one file", cross));
}
void Adf::check(std::vector<std::string> &rep) {
    rep.clear(); if (archive) return; if (!dos) { rep.push_back("No AmigaDOS file system was found."); return; }
    walk(&rep); int m = bmBlock(), lost = 0, clash = 0;
    if (!m) note(&rep, "The free-block map is missing");
    else {
        if (total(b(m))) note(&rep, "The free-block map has a bad checksum");
        if (g(b(root) + 312) != 0xffffffff) note(&rep, "The disk is marked as not validated");
        for (int i = 2; i < nb; i++) { bool f = mapFree(i); if (f && ref[i]) clash++; if (!f && !ref[i]) lost++; }
        if (clash) note(&rep, fmt("%d block(s) belong to files but are marked free", clash));
        if (lost) rep.push_back(fmt("Note: %d block(s) are marked used but belong to no file (lost space, or hidden data a game loads directly)", lost));
    }
}
bool Adf::bootable() const { return !archive && !memcmp(&img[0], "DOS", 3) && g(&img[4]) == bootsum(&img[0]); }
void Adf::installBoot() {
    int t = fs < 0 ? 0 : fs; memset(&img[0], 0, 1024); memcpy(&img[0], "DOS", 3); img[3] = t;
    s(&img[8], 880); memcpy(&img[12], bootcode, sizeof bootcode); s(&img[4], bootsum(&img[0]));
}
void Adf::clearBoot() { int t = img[3]; memset(&img[0], 0, 1024); memcpy(&img[0], "DOS", 3); img[3] = t; }
bool Adf::setBoot(const Bytes &x) {
    if (x.size() < 12 || x.size() > 1024 || memcmp(&x[0], "DOS", 3)) { err = "That is not an Amiga boot block. It should start with DOS and be at most 1024 bytes."; return false; }
    int t = dos ? img[3] : x[3]; memset(&img[0], 0, 1024); memcpy(&img[0], &x[0], x.size()); img[3] = t; s(&img[4], bootsum(&img[0])); return true;
}
void Adf::fixChecksum(int n) {
    if (n < 2) s(&img[4], bootsum(&img[0]));
    else if (n < nb && n == bmBlock()) sum(n, 0);
    else if (n < nb) sum(n);
}
DiskImg Adf::format(const std::string &label, int fs, bool hd, bool boot, AmiDate now) {
    Adf a; a.nb = hd ? 3520 : 1760; a.root = a.nb / 2; a.img.assign(a.nb * 512, 0); a.ref.assign(a.nb, 0); a.fs = fs;
    memcpy(&a.img[0], "DOS", 3); a.img[3] = fs; if (boot) a.installBoot();
    u8 *r = a.b(a.root); s(r, 2); s(r + 12, 72); s(r + 312, 0xffffffff); s(r + 316, a.root + 1);
    setdate(r + 420, now); setb(r + 432, label, 30); setdate(r + 472, now); setdate(r + 484, now); s(r + 508, 1); a.sum(a.root);
    for (int i = 2; i < a.nb; i++) if (i != a.root && i != a.root + 1) a.setMap(i, true);
    return a.img;
}
int Adf::parent(int n) const { if (archive) { const Node *k = nd(n); return k ? k->up : 0; } u32 p = ok(n) && n != root ? g(b(n) + 500) : 0; return ok(p) ? (int)p : 0; }
Bytes Adf::head(const Entry &e, size_t max) const {
    Bytes o; if (!e.isFile()) return o; size_t left = std::min((size_t)e.size, max);
    if (archive) { const Node *k = nd(e.block); if (k) o.assign(k->data.begin(), k->data.begin() + std::min(left, k->data.size())); return o; }
    for (int i = 0; i < 72 && left; i++) { u32 d = g(b(e.block) + 308 - i * 4); if (!ok(d)) break; const u8 *p = b(d) + (ffs() ? 0 : 24); size_t n = std::min(left, (size_t)dataPer()); o.insert(o.end(), p, p + n); left -= n; }
    return o;
}
void Adf::beginArchive(const std::string &l) { archive = dos = bmOk = true; arcLabel = l; root = 1; fs = 0; nb = 0; img.clear(); node.clear(); errors = 0; }
int Adf::archiveDir(int dir, const std::string &name, AmiDate d) {
    for (size_t i = 0; i < node.size(); i++) if (node[i].up == dir && node[i].e.isDir() && sameName(node[i].e.name, name)) return i + 2;
    Node n; n.up = dir; n.good = true; n.e.name = name; n.e.block = node.size() + 2; n.e.sec = 2; n.e.size = n.e.prot = 0; n.e.date = d; node.push_back(n); return n.e.block;
}
void Adf::archiveFile(int dir, const std::string &name, const Bytes &data, AmiDate d, u32 prot, const std::string &com, bool good) {
    for (size_t i = 0; i < node.size(); i++) if (node[i].up == dir && node[i].e.isFile() && sameName(node[i].e.name, name)) { node.erase(node.begin() + i); for (size_t k = i; k < node.size(); k++) { node[k].e.block--; } for (size_t k = 0; k < node.size(); k++) if (node[k].up > (int)i + 2) node[k].up--; if (dir > (int)i + 2) dir--; break; }
    Node n; n.up = dir; n.good = good; n.data = data; n.e.name = name; n.e.comment = com; n.e.block = node.size() + 2; n.e.sec = -3; n.e.size = data.size(); n.e.prot = prot; n.e.date = d; node.push_back(n);
}
