#include "core.h"
#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>
#include <zlib.h>
// ---------------------------------------------------------------- text and names
S utf8(const S &l) { S o; for (size_t i = 0; i < l.size(); i++) { u8 c = l[i]; if (c < 128) o += (char)c; else { o += (char)(0xc0 | c >> 6); o += (char)(0x80 | (c & 63)); } } return o; }
bool latin(const S &u, S &o) {
    o.clear(); bool ok = true; for (size_t i = 0; i < u.size();) { u8 c = u[i]; int n = c < 128 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 1; u32 v = n == 1 ? c : c & (0xff >> (n + 1)); for (int k = 1; k < n && i + k < u.size(); k++) v = v << 6 | (u[i + k] & 63); i += n; if (v > 255) { ok = false; o += '_'; } else o += (char)v; } return ok;
}
S num(long long n) { S s = std::to_string(n); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ","); return s; }
S lower(S s) { for (size_t i = 0; i < s.size(); i++) if ((u8)s[i] < 128) s[i] = tolower((u8)s[i]); return s; }
S baseName(const S &p) { size_t i = p.rfind('/'); return i == S::npos ? p : p.substr(i + 1); }
S extOf(const S &p) { S b = baseName(p); size_t i = b.rfind('.'); return i == S::npos ? "" : lower(b.substr(i)); }
S stem(const S &p) { S b = baseName(p); size_t i = b.rfind('.'); return i == S::npos || !i ? b : b.substr(0, i); }
static bool hex2(const S &s, size_t i) { return i + 2 < s.size() && isxdigit((u8)s[i + 1]) && isxdigit((u8)s[i + 2]); }
S macName(const S &a) { S o; for (size_t i = 0; i < a.size(); i++) { u8 c = a[i]; if (c < 32 || (c >= 127 && c < 160) || c == '/' || c == ':' || c == '\\' || (!i && c == '.') || (c == '%' && hex2(a, i))) { char t[8]; snprintf(t, 8, "%%%02X", c); o += t; } else o += utf8(S(1, (char)c)); } return o.empty() ? "_" : o; }
bool amigaName(const S &m, S &o) { S d; for (size_t i = 0; i < m.size(); i++) if (m[i] == '%' && hex2(m, i)) { int v = strtol(m.substr(i + 1, 2).c_str(), 0, 16); d += utf8(S(1, (char)v)); i += 2; } else d += m[i]; S t; if (latin(d, t) && macName(t) == m) { o = t; return true; } return latin(m, o); }
// ---------------------------------------------------------------- Mac files
bool slurp(const S &p, Bytes &d, time_t *t, long long lim) { struct stat s; if (stat(p.c_str(), &s) || S_ISDIR(s.st_mode) || s.st_size > lim) return false; FILE *f = fopen(p.c_str(), "rb"); if (!f) return false; d.resize(s.st_size); bool k = d.empty() || fread(&d[0], 1, d.size(), f) == d.size(); fclose(f); if (t) *t = s.st_mtime; return k; }
bool dump(const S &p, const Bytes &d, const time_t *t) { FILE *f = fopen(p.c_str(), "wb"); if (!f) return false; bool k = d.empty() || fwrite(&d[0], 1, d.size(), f) == d.size(); if (fclose(f)) k = false; if (t && k) { struct utimbuf u; u.actime = u.modtime = *t; utime(p.c_str(), &u); } return k; }
bool isDir(const S &p) { struct stat s; return !stat(p.c_str(), &s) && S_ISDIR(s.st_mode); }
bool exists(const S &p) { struct stat s; return !lstat(p.c_str(), &s); }
static std::vector<S> names(const S &dir) { std::vector<S> v; DIR *d = opendir(dir.c_str()); if (!d) return v; while (struct dirent *e = readdir(d)) { S n = e->d_name; if (n != "." && n != "..") v.push_back(n); } closedir(d); std::sort(v.begin(), v.end()); return v; }
static bool isLink(const S &p) { struct stat s; return !lstat(p.c_str(), &s) && S_ISLNK(s.st_mode); }
void wipe(const S &d) { if (d.find("/ADFManager_") == S::npos) return; for (const S &n : names(d)) { S p = d + "/" + n; if (isDir(p) && !isLink(p)) wipe(p); else unlink(p.c_str()); } rmdir(d.c_str()); }       // only ever our own temporary folder
static bool junk(const S &n) { S l = lower(n); return l == ".ds_store" || l.compare(0, 2, "._") == 0 || l == "icon\r" || l == ".localized" || l == "thumbs.db" || l == "desktop.ini" || l == "_uaefsdb.___"; }
// ---------------------------------------------------------------- dates
static bool goodDate(AmiDate d) { return d.days >= 0 && d.days < 50000 && d.mins >= 0 && d.mins < 1440 && d.ticks >= 0 && d.ticks < 3000; }
static long long daysFrom(int y, int m, int d) { y -= m <= 2; long long era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; return era * 146097 + (long long)doe - 719468; }
AmiDate fromTime(time_t t) { AmiDate d = { 0, 0, 0 }; struct tm m; if (!localtime_r(&t, &m)) return d; long long n = daysFrom(m.tm_year + 1900, m.tm_mon + 1, m.tm_mday) - 2922; if (n < 0) return d; d.days = n; d.mins = m.tm_hour * 60 + m.tm_min; d.ticks = std::min(m.tm_sec, 59) * 50; return d; }
AmiDate now() { return fromTime(time(0)); }
static struct tm split(AmiDate d) { time_t t = (d.days + 2922LL) * 86400 + d.mins * 60 + d.ticks / 50; struct tm m; gmtime_r(&t, &m); return m; }
time_t toTime(AmiDate d) { struct tm m = split(d); m.tm_isdst = -1; return mktime(&m); }
S dateStr(AmiDate d) { if (!goodDate(d) || (!d.days && !d.mins && !d.ticks)) return ""; struct tm m = split(d); char t[40]; strftime(t, 40, "%Y-%m-%d %H:%M:%S", &m); return t; }
S protStr(u32 p) { static const char *n = "hsparwed"; S s; for (int i = 7; i >= 0; i--) { bool on = p >> i & 1; if (i < 4) on = !on; s += on ? n[7 - i] : '-'; } return s; }
bool textFits(const Bytes &d) {                         // text that survives the editor unchanged?
    if (d.size() > 400000) return false; size_t odd = 0, lf = 0, cr = 0; for (size_t i = 0; i < d.size(); i++) { if (d[i] == 10) lf++; if (d[i] == 13) { if (i + 1 == d.size() || d[i + 1] != 10) return false; cr++; } } if (cr && cr != lf) return false;
    for (size_t i = 0; i < d.size(); i++) { u8 c = d[i]; if (!c) return false; odd += (c < 32 && c != 10 && c != 13 && c != 9 && c != 27 && c != 12) || c == 127; } return odd * 50 <= d.size();
}
// ---------------------------------------------------------------- where we are
S Disk::title() const { return !open ? "ADF Manager" : !file.empty() ? baseName(file) : suggest.empty() ? "New disk" : suggest; }
int Disk::dirOf(const std::vector<S> &p) { int d = A.root; Entry e; for (const S &n : p) { if (!A.find(d, n, e) || !e.isDir()) return 0; d = e.block; } return d; }
int Disk::here() { int d = dirOf(cwd); while (!d && !cwd.empty()) { cwd.pop_back(); d = dirOf(cwd); } return d ? d : A.root; }
std::vector<S> Disk::pathOf(int b) { std::vector<S> p; Entry e; for (int k = 0; b && b != A.root && k < 100; k++) { if (!A.entry(b, e)) break; p.insert(p.begin(), e.name); b = A.parent(b); } return p; }
Kind Disk::kind(const Entry &e, S *type) {
    std::map<int, std::pair<Kind, S> >::iterator i = kinds.find(e.block); if (i == kinds.end()) { std::pair<Kind, S> k(K_OTHER, e.isDir() ? "Drawer" : e.isLink() ? "Link" : ""); if (e.isFile()) { if (e.size == 901120 || e.size == 1802240) k = std::make_pair(K_DISK, S("ADF disk")); else { Bytes d; if (e.size > 2 << 20) d = A.head(e, 1 << 16); else A.read(e, d); k.first = identify(d, e.name, k.second); } } i = kinds.insert(std::make_pair(e.block, k)).first; }
    if (type) *type = i->second.second; return i->second.first;
}
bool Disk::content(const Entry &e, Bytes &d, bool &un, S &packer) { bool good = A.read(e, d); un = false; if (good && isPacked(d)) { Bytes u; S x; if (unpack(d, u, packer, x)) { d.swap(u); un = true; } } return good; }
// ---------------------------------------------------------------- changes, with undo
void Disk::Change::keep() { kept = true; k.kinds.clear(); if (k.A.img == s.img) return; k.undo.push_back(s); if (k.undo.size() > 40) k.undo.erase(k.undo.begin()); k.redo.clear(); k.dirty = true; k.A.rescan(); }
Disk::Change::~Change() { if (!kept) { k.A.img = s.img; k.A.rescan(); k.kinds.clear(); } }
bool Disk::step(bool back) { std::vector<Snap> &f = back ? undo : redo, &t = back ? redo : undo; if (f.empty()) return false; Snap s = { A.img, cwd }; t.push_back(s); A.img = f.back().img; cwd = f.back().cwd; f.pop_back(); dirty = true; A.rescan(); kinds.clear(); return true; }
bool Disk::ready() {
    if (!open) return false; if (A.isArchive()) { h.tell("This is an archive, not a disk, so it cannot be changed.\n\nMake a new disk or open one, then add the files to it."); return false; }
    if (!A.dos) { h.tell("This disk has no AmigaDOS file system, so there are no files to work with.\n\nDisk > Edit Sectors lets you change its raw contents."); return false; } if (A.readOnlyWhy()) { h.tell(utf8(A.readOnlyWhy())); return false; } if (A.bmOk) return true;
    if (h.ask("This disk's free-block map is damaged or not validated. It has to be rebuilt before files can be changed.\n\nIf this is a game disk that keeps hidden data outside its files, that data would then count as free space and could be overwritten.\n\nRebuild the map now?", { "Rebuild", "Cancel" })) return false;
    Change c(*this); if (!A.rebuildMap()) { oops(); return false; } c.keep(); return true;
}
// ---------------------------------------------------------------- open and save
static bool gunzip(const Bytes &d, Bytes &o) { z_stream z; memset(&z, 0, sizeof z); if (inflateInit2(&z, 31) != Z_OK) return false; o.resize(4 << 20); z.next_in = (Bytef *)&d[0]; z.avail_in = d.size(); z.next_out = &o[0]; z.avail_out = o.size(); int r = inflate(&z, Z_FINISH); o.resize(z.total_out); inflateEnd(&z); return r == Z_STREAM_END; }
bool Disk::openFile(const S &p) { Bytes d; if (!slurp(p, d, 0, 256 << 20)) { h.tell("Could not read:\n" + p); return false; } return openData(d, p, p); }
bool Disk::openData(Bytes &d, const S &name, const S &path) {      // path is empty for a disk or archive that came out of another one
    Bytes u; Adf n; S e; bool z = d.size() > 2 && d[0] == 0x1f && d[1] == 0x8b, dms = false; if (z) { if (!gunzip(d, u)) { h.tell("This compressed file is damaged, or is not a disk image."); return false; } d.swap(u); }
    if (isLha(d)) { S l; latin(stem(name), l); if (!lhaToVolume(d, l, n, e)) { h.tell(baseName(name) + "\n\n" + utf8(e)); return false; } if (!e.empty()) h.tell(utf8(e)); }
    else { if (isDms(d)) { if (!dmsToAdf(d, u, e)) { h.tell(baseName(name) + "\n\n" + utf8(e)); return false; } d.swap(u); dms = true; } if (!n.load(d)) { h.tell(baseName(name) + "\n\n" + utf8(n.err)); return false; } }
    A = n; file = dms ? "" : path; suggest = file.empty() ? stem(name) + (A.isArchive() ? ".lha" : ".adf") : ""; gz = z; open = true; dirty = false; cwd.clear(); undo.clear(); redo.clear(); kinds.clear(); return true;
}
void Disk::newDisk(const S &l, int fs, bool hd, bool bt) { A = Adf(); A.load(Adf::format(l, fs, hd, bt, now())); file = suggest = ""; gz = false; open = dirty = true; cwd.clear(); undo.clear(); redo.clear(); kinds.clear(); }
bool Disk::saveTo(const S &p) {
    Bytes o = A.img; bool z = extOf(p) == ".adz" || extOf(p) == ".gz"; if (z) { z_stream s; memset(&s, 0, sizeof s); deflateInit2(&s, 9, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY); o.resize(deflateBound(&s, A.img.size()) + 64); s.next_in = &A.img[0]; s.avail_in = A.img.size(); s.next_out = &o[0]; s.avail_out = o.size(); deflate(&s, Z_FINISH); o.resize(s.total_out); deflateEnd(&s); }
    if (backup && exists(p) && !exists(p + ".bak")) { Bytes b; if ((!slurp(p, b) || !dump(p + ".bak", b)) && h.ask("The backup copy (.bak) could not be written.\n\nSave without a backup?", { "Save", "Cancel" })) return false; }
    S t = p + ".tmp~"; struct stat s; bool was = !stat(p.c_str(), &s);          // write beside it, then swap, so a failure never leaves half a disk
    if ((was && access(p.c_str(), W_OK)) || !dump(t, o) || ::rename(t.c_str(), p.c_str())) { unlink(t.c_str()); h.tell("Could not save:\n" + p + "\n\nThe file or its folder may be read-only. Try Save As."); return false; } if (was) chmod(p.c_str(), s.st_mode & 0777);
    file = p; gz = z; dirty = false; return true;
}
// ---------------------------------------------------------------- disk -> Mac
bool Disk::extractOne(const Entry &e, const S &dir, const S &rel, std::vector<Meta> *mt, S &prob, int depth) {
    S n = macName(e.name), p = dir + "/" + n, r = rel.empty() ? n : rel + "/" + n; time_t f = 0; bool fd = goodDate(e.date); if (fd) f = toTime(e.date); if (mt) { Meta m; m.rel = r; m.com = utf8(e.comment); m.prot = e.prot; m.d = e.date; mt->push_back(m); }
    if (e.isDir()) { if (::mkdir(p.c_str(), 0777) && !isDir(p)) { h.tell("Could not create the folder:\n" + p); return false; } if (depth < 60) for (const Entry &x : A.list(e.block)) if (!extractOne(x, p, r, mt, prob, depth + 1)) return false; if (fd) { struct utimbuf u; u.actime = u.modtime = f; utime(p.c_str(), &u); } return true; }
    if (e.sec == 3 || e.sec == 4) { prob += "\n" + r + ": link, skipped"; return true; } Bytes d; if (!A.read(e, d)) prob += "\n" + r + ": damaged on the disk, only " + num(d.size()) + " bytes copied"; if (!dump(p, d, fd ? &f : 0)) { h.tell("Could not write:\n" + p); return false; } return true;
}
static S cut(const S &p) { return p.size() > 1200 ? p.substr(0, 1200) + "\n..." : p; }
bool Disk::extract(const std::vector<Entry> &v, const S &dir) {
    int c = 0; for (const Entry &e : v) c += exists(dir + "/" + macName(e.name)); if (c && h.ask(num(c) + (c == 1 ? " of these already exists" : " of these already exist") + " in that folder.\n\nReplace?", { "Replace", "Cancel" })) return false;
    S prob; bool k = true; for (const Entry &e : v) if (!(k = extractOne(e, dir, "", 0, prob, 0))) break; if (!prob.empty()) h.tell("Copied, with these exceptions:\n" + cut(prob)); return k;
}
bool Disk::toTemp(const std::vector<Entry> &v, std::vector<S> &paths) {        // for dragging and copying: real files, plus a list of Amiga attributes to bring back
    if (v.empty() || temp.empty()) return false; ::mkdir(temp.c_str(), 0700); S d = temp + "/" + std::to_string(++tempNo), f = d + "/f"; ::mkdir(d.c_str(), 0700); if (::mkdir(f.c_str(), 0700)) { h.tell("The temporary folder could not be used."); return false; } std::vector<Meta> m; S prob, x;
    for (const Entry &e : v) { if (!extractOne(e, f, "", &m, prob, 0)) return false; S p = f + "/" + macName(e.name); if (exists(p)) paths.push_back(p); } for (const Meta &q : m) x += q.rel + "\t" + std::to_string(q.prot) + "\t" + std::to_string(q.d.days) + "\t" + std::to_string(q.d.mins) + "\t" + std::to_string(q.d.ticks) + "\t" + q.com + "\n"; dump(d + "/meta", Bytes(x.begin(), x.end())); if (!prob.empty()) h.tell("Some items could not be copied completely:\n" + cut(prob)); return !paths.empty();
}
// ---------------------------------------------------------------- Mac -> disk
void Disk::loadMeta(const S &p, Import &im, S &root) {
    root = ""; size_t i = p.find("/ADFManager_"); if (i == S::npos || (i = p.find("/f/", i)) == S::npos) return; root = p.substr(0, i + 3); Bytes d; if (!im.meta.empty() || !slurp(p.substr(0, i) + "/meta", d)) return; S x(d.begin(), d.end());
    for (size_t a = 0, e; (e = x.find('\n', a)) != S::npos; a = e + 1) { S l = x.substr(a, e - a), f[6]; size_t q = 0; for (int k = 0; k < 6; k++) { size_t z = k < 5 ? l.find('\t', q) : S::npos; f[k] = l.substr(q, z == S::npos ? z : z - q); if (z == S::npos) break; q = z + 1; } Meta m; m.rel = f[0]; m.prot = strtoul(f[1].c_str(), 0, 10); m.d.days = atoi(f[2].c_str()); m.d.mins = atoi(f[3].c_str()); m.d.ticks = atoi(f[4].c_str()); m.com = f[5]; im.meta[f[0]] = m; }
}
S Disk::fit(const S &mac, S &prob) { S w = h.compose ? h.compose(mac) : mac, n; bool same = amigaName(w, n); S o = n; for (size_t i = 0; i < n.size(); i++) if (n[i] == '/' || n[i] == ':') n[i] = '_'; if (n.size() > 30) { size_t dot = n.rfind('.'); S x = dot != S::npos && n.size() - dot <= 8 ? n.substr(dot) : ""; n = n.substr(0, 30 - x.size()) + x; } if (!same || n != o) prob += "\n" + w + "  ->  " + utf8(n); return n; }
static bool picExt(const S &p) { S x = extOf(p); return x == ".png" || x == ".jpg" || x == ".jpeg" || x == ".gif" || x == ".bmp"; }
bool Disk::tally(const S &p, long long &b, int depth) { if (b > A.nb || depth > 60) return false; if (!isDir(p)) { struct stat s; if (!stat(p.c_str(), &s)) { long long z = A.blocksFor(s.st_size); b += picMode != 2 && h.decode && picExt(p) ? std::min(z, 60LL) : z; } return b <= A.nb; } b++; for (const S &n : names(p)) if (!junk(n) && !isLink(p + "/" + n) && !tally(p + "/" + n, b, depth + 1)) return false; return true; }
bool Disk::inSystem(int dir) { static const char *x[] = { "devs", "libs", "l", "fonts", "classes", "monitors", "datatypes", "dosdrivers", "printers", "keymaps", "networks" }; for (const S &n : pathOf(dir)) for (const char *q : x) if (lower(n) == q) return true; return false; }
bool Disk::importOne(const S &p, int dir, const S &root, Import &im, bool top) {
    S w = baseName(p); if (!top && junk(w)) return true; Bytes pre; time_t pt = 0; bool ready2 = false;
    if (im.pic != 2 && root.empty() && h.decode && picExt(w) && !isDir(p) && slurp(p, pre, &pt)) {      // a Mac picture: offer an IFF instead
        ready2 = true; Picture src; if (windowsPicture(pre) && h.decode(pre, src)) { Bytes o; int r = 0; S x; if (im.pic == 1) { if (h.status) h.status("Converting " + w + "..."); if (!makeIff(src, picOpt, o, x)) r = 1; } else { bool all = false, always = false; r = h.picture ? h.picture(w, src, im.many, all, always, picOpt, o) : 1; if (r == 2) { A.err = ""; return false; } if (always) picMode = r ? 2 : 1; if (all || always) im.pic = r ? 2 : 1; } if (!r && !o.empty()) { pre.swap(o); w = stem(w) + ".iff"; } } }
    S n = fit(w, im.prob); Entry e; bool has = A.find(dir, n, e), isd = isDir(p); const Meta *m = 0; if (!root.empty() && p.size() > root.size()) { std::map<S, Meta>::iterator i = im.meta.find(p.substr(root.size())); if (i != im.meta.end()) m = &i->second; } S key = "\1" + std::to_string(dir), com;
    if (has && std::find(im.made.begin(), im.made.end(), n + key) != im.made.end()) for (int k = 1; has && k < 100; k++) { S s = "~" + std::to_string(k), t = n; size_t dot = t.rfind('.'); if (dot == S::npos || !dot) dot = t.size(); S x = t.substr(dot); t = t.substr(0, std::min(dot, 30 - x.size() - s.size())) + s + x; has = A.find(dir, t, e); if (!has) { im.prob += " (as " + utf8(t) + ")"; n = t; } }     // two long names that shorten to the same one
    if (m) latin(m->com, com);
    if (isd) { int b = e.block; if (has && !e.isDir()) { A.err = "\"" + n + "\" already exists as a file, so a drawer with that name cannot be made."; return false; } if (!has && !A.mkdir(dir, n, now(), &b)) return false; im.made.push_back(n + key); for (const S &c : names(p)) if (!isLink(p + "/" + c) && !importOne(p + "/" + c, b, root, im, false)) return false; return !m || A.setInfo(b, m->prot, com, &m->d); }
    if (has && !e.isFile()) { A.err = "\"" + n + "\" already exists as a drawer or link, so a file with that name cannot be made."; return false; } if (has) { if (im.replace < 0) { int r = h.ask("\"" + utf8(n) + "\" is already on the disk.\n\nReplace files that already exist?", { "Replace", "Keep Existing", "Cancel" }); if (r == 2) { A.err = ""; return false; } im.replace = r == 0; } if (!im.replace) return true; }
    Bytes d; time_t t = pt; if (ready2) d.swap(pre); else if (!slurp(p, d, &t)) { S s; latin(p, s); A.err = "Could not read:\n" + s; return false; } u32 pr = m ? m->prot : has ? e.prot & ~16u : 0; S why;
    if (!m && im.crunch != 2 && !(pr & 32) && crunchable(d, n, why) && !inSystem(dir)) { Bytes o; if (h.status) h.status("Crunching " + utf8(n) + "..."); bool did = crunchProgram(d, o, why) && A.blocksFor(o.size()) < A.blocksFor(d.size()); if (did && !im.crunch) { bool always = false; int r = h.crunch ? h.crunch(utf8(n), im.many, always) : 1; if (r == 2) { A.err = ""; return false; } im.crunch = r ? 2 : 1; if (always) crunchMode = im.crunch; did = !r; } if (did) { im.crunched++; im.was += d.size(); im.is += o.size(); d.swap(o); } }
    if (!m && has) com = e.comment; if (!A.write(dir, n, d, m ? m->d : fromTime(t), pr, com, now())) return false; im.made.push_back(n + key); return true;
}
bool Disk::add(const std::vector<S> &v, int dir, std::vector<S> &sel) {
    if (v.empty() || !ready()) return false; long long b = 0; bool fits = true; for (const S &p : v) fits = fits && tally(p, b, 0); if (!fits) { h.tell("That is more than a whole disk can hold (" + num((long long)A.nb * A.dataPer() / 1024) + " KB). Nothing was added."); return false; }
    Change c(*this); Import im; im.crunch = crunchMode; im.pic = picMode; im.many = v.size() > 1 || isDir(v[0]); int fr = A.freeBlocks(); S key = "\1" + std::to_string(dir);
    for (const S &p : v) { S root; loadMeta(p, im, root); size_t k = im.made.size(); if (!importOne(p, dir, root, im, true)) { if (!A.err.empty()) h.tell(utf8(A.err) + (A.err.find("enough free") != S::npos ? "\n\nNeeded: about " + num(b * A.dataPer() / 1024) + " KB. Free: " + num((long long)fr * A.dataPer() / 1024) + " KB." : "") + "\n\nNothing was added."); return false; } for (; k < im.made.size(); k++) { size_t z = im.made[k].find('\1'); if (im.made[k].substr(z) == key) sel.push_back(im.made[k].substr(0, z)); } }
    c.keep(); if (im.crunched) h.tell("Crunched " + num(im.crunched) + (im.crunched == 1 ? " program: " : " programs: ") + num(im.was) + " bytes became " + num(im.is) + ".\n\nThe files on your " HOST_NAME " were not changed. Keep them: a crunched program cannot be turned back."); if (!im.prob.empty()) h.tell("Some names do not fit AmigaDOS rules and were changed:\n" + cut(im.prob)); return true;
}
bool Disk::unpackArchive(const Bytes &d, int dir, std::vector<S> &made) { if (!ready()) return false; Adf v; S e; if (!lhaToVolume(d, "x", v, e)) { h.tell(utf8(e)); return false; } if (!e.empty()) h.tell(utf8(e)); std::vector<S> p; std::swap(A, v); bool k = toTemp(A.list(A.root), p); std::swap(A, v); return k && add(p, dir, made); }
// ---------------------------------------------------------------- single changes
bool Disk::good(const S &u, S &o) { S why; if (!latin(h.compose ? h.compose(u) : u, o)) { h.tell("That name has characters the Amiga does not have."); return false; } if (!Adf::goodName(o, why)) { h.tell(utf8(why)); return false; } return true; }
bool Disk::mkdir(int dir, const S &name) { S n; Entry e; if (!good(name, n)) return false; if (A.find(dir, n, e)) { h.tell("\"" + utf8(n) + "\" already exists."); return false; } Change c(*this); if (!A.mkdir(dir, n, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::putIcon(int dir, const S &name, const Bytes &d) {
    S n; Entry e; if (!good(name, n)) return false; bool has = A.find(dir, n, e); if (has && !e.isFile()) { h.tell("There is already a drawer named \"" + utf8(n) + "\"."); return false; } if (has && h.ask("\"" + utf8(n) + "\" is already on the disk.\n\nReplace it?", { "Replace", "Cancel" })) return false;
    Change c(*this); if (!A.write(dir, n, d, now(), has ? e.prot & ~16u : 0, has ? e.comment : "", now())) { oops(); return false; } c.keep(); return true;
}
bool Disk::writeNew(int dir, const S &name, const Bytes &d) { S n; Entry e; if (!good(name, n)) return false; if (A.find(dir, n, e)) { h.tell("\"" + utf8(n) + "\" already exists."); return false; } Change c(*this); if (!A.write(dir, n, d, now(), 0, "", now())) { oops(); return false; } c.keep(); return true; }
bool Disk::rename(const Entry &e, const S &name) { S n; if (!good(name, n) || n == e.name) return false; Change c(*this); if (!A.rename(e.block, n, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::info(const Entry &e, const S &name, u32 prot, const S &com) { S n, k; if (!good(name, n)) return false; latin(com, k); Change c(*this); if ((n != e.name && !A.rename(e.block, n, now())) || ((prot != e.prot || k != e.comment) && !A.setInfo(e.block, prot, k, 0))) { oops(); return false; } c.keep(); return true; }
bool Disk::remove(const std::vector<Entry> &v) { Change c(*this); for (const Entry &e : v) if (!A.remove(e.block, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::move(const std::vector<int> &b, int dir) { if (!ready()) return false; Change c(*this); for (int x : b) if (A.parent(x) != dir && !A.move(x, dir, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::replace(const Entry &e, const Bytes &d, bool keep) { Change c(*this); if (!A.write(A.parent(e.block), e.name, d, keep ? e.date : now(), e.prot & ~16u, e.comment, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::setLabel(const S &u) { S n; if (!good(u, n)) return false; Change c(*this); if (!A.setLabel(n, now())) { oops(); return false; } c.keep(); return true; }
bool Disk::boot(int what, const Bytes *b) {              // 1 install, 0 clear, 2 from a file
    if (what < 2 && !memcmp(&A.img[0], "DOS", 3)) { Adf s = A; s.installBoot(); bool std = !memcmp(&s.img[0], &A.img[0], 1024); s = A; s.clearBoot(); if (!std && memcmp(&s.img[0], &A.img[0], 1024) && h.ask("This disk has its own boot block, perhaps a game loader or an intro. Replacing it may stop the disk from working.\n\nReplace it?", { "Replace", "Cancel" })) return false; }
    Change c(*this); if (what == 1) A.installBoot(); else if (!what) A.clearBoot(); else if (!A.setBoot(*b)) { oops(); return false; } c.keep(); return true;
}
bool Disk::repair() { if (h.ask("This rebuilds the list of free blocks from the files on the disk. Space that belongs to no file becomes free.\n\nOn game disks that load hidden data directly from the disk, that data could then be overwritten when you add files.", { "Rebuild", "Cancel" })) return false; Change c(*this); if (!A.rebuildMap()) { oops(); return false; } c.keep(); return true; }
bool Disk::sectors(const Bytes &d) { Change c(*this); A.img = d; A.rescan(); c.keep(); return true; }
static void countAll(const Adf &A, int d, int &f, int &dr, int k) { for (const Entry &e : A.list(d)) if (e.isDir()) { dr++; if (k < 60) countAll(A, e.block, f, dr, k + 1); } else f++; }
S Disk::check() { std::vector<S> r; A.check(r); S s; bool bad = false; for (const S &x : r) if (x.compare(0, 5, "Note:")) bad = true; int f = 0, d = 0; if (A.dos) { countAll(A, A.root, f, d, 0); s = "Disk: " + utf8(A.label()) + "\n" + num(f) + " files, " + num(d) + " drawers, " + num(A.freeBlocks()) + " of " + num(A.nb) + " blocks free\n\n"; } if (!bad) s += "No errors found.\n"; for (const S &x : r) s += utf8(x) + "\n"; A.rescan(); return s; }
bool Disk::crunch(const std::vector<Entry> &v) {
    if (!ready()) return false; Change c(*this); int n = 0; long long a = 0, b = 0; S skip; for (const Entry &e : v) { if (!e.isFile()) continue; Bytes d, o; S why; int dir = A.parent(e.block); if (!A.read(e, d)) { oops(); return false; } bool ok = crunchable(d, e.name, why); if (ok && inSystem(dir)) { ok = false; why = "it is in a system drawer (Devs, Libs, L, Fonts...)"; } if (ok && e.prot & 32) { ok = false; why = "it is marked pure, so it may be kept resident in memory"; }
        if (ok) { if (h.status) h.status("Crunching " + utf8(e.name) + "..."); if (!crunchProgram(d, o, why)) ok = false; else if (A.blocksFor(o.size()) >= A.blocksFor(d.size())) { ok = false; why = "crunching would not save any room"; } } if (!ok) { skip += "\n" + utf8(e.name) + ": " + utf8(why); continue; } if (!A.write(dir, e.name, o, e.date, e.prot & ~16u, e.comment, now())) { oops(); return false; } n++; a += d.size(); b += o.size(); }
    if (n) c.keep(); h.tell((n ? "Crunched " + num(n) + (n == 1 ? " program: " : " programs: ") + num(a) + " bytes became " + num(b) + ".\n\nTry it before you rely on it. Undo brings the original back." : S("Nothing was crunched.")) + (skip.empty() ? "" : "\n\nLeft alone:" + cut(skip))); return n > 0;
}
