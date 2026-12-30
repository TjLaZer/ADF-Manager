#include "floppy.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>
#include <algorithm>
// The protocol follows Keir Fraser's public domain Greaseweazle host tools.
enum { C_INFO = 0, C_SEEK = 2, C_HEAD = 3, C_MOTOR = 6, C_READ = 7, C_WRITE = 8, C_STATUS = 9, C_SELECT = 12, C_DESELECT = 13, C_BUS = 14, C_ERASE = 17 };
enum { A_OK = 0, A_NOINDEX = 2, A_NOTRK0 = 3, A_OVER = 4, A_UNDER = 5, A_WPROT = 6, A_NOUNIT = 7, A_NOBUS = 8, A_BADUNIT = 9 };
const GwDrive gwDrives[] = {
    { "A:  PC drive, on the end of the cable (after the twist)", 1, 0 }, { "B:  PC drive, on the middle connector", 1, 1 },
    { "DS0:  Amiga or Shugart drive, unit 0", 2, 0 }, { "DS1:  Amiga or Shugart drive, unit 1", 2, 1 },
    { "DS2:  Amiga or Shugart drive, unit 2", 2, 2 }, { "DS3:  Amiga or Shugart drive, unit 3", 2, 3 } };
const int gwDriveCount = sizeof gwDrives / sizeof *gwDrives;
static u32 le(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void le(u8 *p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

// ---------------------------------------------------------------- device
bool Greaseweazle::get(u8 *p, int n, int ms) {
    while (n) { int k = io->read(p, n, ms); if (k <= 0) { lastCode = -1; err = k < 0 ? "The connection to the Greaseweazle was lost. Is the USB cable still in?" : "The Greaseweazle stopped answering. Unplug it, plug it in again and retry."; return false; } p += k; n -= k; }
    return true;
}
bool Greaseweazle::cmd(const u8 *c, int n, const char *what) {
    u8 r[2]; lastCode = -1;
    if (!io->write(c, n)) { err = "Could not send to the Greaseweazle. Is the USB cable still in?"; return false; }
    if (!get(r, 2)) return false;
    if (r[0] != c[0]) { err = "The Greaseweazle gave an answer that makes no sense. Unplug it, plug it in again and retry."; return false; }
    lastCode = r[1]; if (!r[1]) return true;
    char t[80];
    switch (r[1]) {
    case A_NOINDEX: err = "There is no disk in the drive, or the drive is not turning.\n\nIf there is a disk in it, check the drive's power and choose the other drive in Floppy > Drive setup."; break;
    case A_NOTRK0: err = "The drive does not respond: its heads never reached track 0.\n\nCheck its power and cable, and choose the right drive in Floppy > Drive setup."; break;
    case A_WPROT: err = "The disk is write protected. Slide the tab so that the hole is closed, then try again."; break;
    case A_OVER: case A_UNDER: err = "The computer could not keep up with the drive. Plug the Greaseweazle straight into the computer, without a hub, and close other busy programs."; break;
    case A_NOUNIT: case A_NOBUS: case A_BADUNIT: err = "This Greaseweazle cannot use that drive. Choose another in Floppy > Drive setup."; break;
    default: snprintf(t, sizeof t, "The Greaseweazle reported error %d (%s).", r[1], what); err = t; }
    return false;
}
bool Greaseweazle::open(GwPort *p) {
    io = p; io->reset(); u8 c[] = { C_INFO, 3, 0 }, r[32]; if (!cmd(c, 3, "info") || !get(r, 32)) { err = "The device on that port does not answer like a Greaseweazle.\n\nCheck the port in Floppy > Drive setup, or unplug the Greaseweazle and plug it in again."; return false; }
    major = r[0]; minor = r[1]; model = r[8] ? r[8] : 1; sub = r[9]; freq = le(r + 4);
    if (!r[2]) { err = "The Greaseweazle is in firmware update mode. Take out its update jumper, or run \"gw update\"."; return false; }
    if (major == 0 && minor < 31) { err = "The Greaseweazle's firmware is too old. Update it with \"gw update\" from the Greaseweazle tools, then try again."; return false; }
    if (freq < 1e6 || freq > 1e9) { err = "The Greaseweazle gave an answer that makes no sense."; return false; }
    return true;
}
bool Greaseweazle::start(int drive) {
    if (drive < 0 || drive >= gwDriveCount) drive = 0; bus = gwDrives[drive].bus; unit = gwDrives[drive].unit;
    u8 b[] = { C_BUS, 3, (u8)bus }, s[] = { C_SELECT, 3, (u8)unit }, m[] = { C_MOTOR, 4, (u8)unit, 1 };
    if (!cmd(b, 3, "bus")) return false; on = true;
    if (!cmd(s, 3, "select") || !cmd(m, 4, "motor") || !seek(0)) return false;
    std::vector<u32> f; std::vector<double> ix; if (!capture(f, &ix, 0, 3)) return false;      // two whole turns
    if (ix.size() < 3) { err = "The drive's speed could not be measured."; return false; }
    tpr = (ix[2] - ix[0]) / 2; double r = rpm(); if (r < 250 || r > 400) { char t[120]; snprintf(t, sizeof t, "The drive turns at %.0f rpm. Amiga disks need a 3.5 inch drive, which turns at 300.", r); err = t; return false; }
    return true;
}
void Greaseweazle::finish() {
    if (!on) return; on = false; std::string e = err; int k = lastCode;
    if (k < 0) io->reset();
    u8 m[] = { C_MOTOR, 4, (u8)unit, 0 }, d[] = { C_DESELECT, 2 }; cmd(m, 4, "motor"); cmd(d, 2, "deselect"); err = e; lastCode = k;
}
bool Greaseweazle::seek(int t) { u8 s[] = { C_SEEK, 3, (u8)(t / 2) }, h[] = { C_HEAD, 3, (u8)(t & 1) }; return cmd(s, 3, "seek") && cmd(h, 3, "head"); }

// Flux timings of the current track. Index times are measured from the start of the capture.
bool Greaseweazle::capture(std::vector<u32> &flux, std::vector<double> *index, u32 ticks, int pulses) {
    for (int again = 0;; again++) {
        flux.clear(); if (index) index->clear();
        u8 c[8] = { C_READ, 8 }; le(c + 2, ticks); c[6] = pulses; c[7] = 0; if (!cmd(c, 8, "read")) return false;
        Bytes d; u8 t[4096]; do { int k = io->read(t, sizeof t, 5000); if (k <= 0) { get(t, 1, 0); return false; } d.insert(d.end(), t, t + k); if (d.size() > 32 << 20) { err = "The Greaseweazle keeps sending data without an end."; lastCode = -1; return false; } } while (d.back());
        u8 s[] = { C_STATUS, 2 }; if (!cmd(s, 2, "read")) { if (lastCode == A_OVER && again < 5) continue; return false; }
        double now = 0; u32 run = 0; size_t n = d.size() - 1;
        auto v28 = [&](size_t i) { return (u32)(d[i] >> 1 | (d[i + 1] & 254) << 6 | (d[i + 2] & 254) << 13 | (d[i + 3] & 254) << 20); };
        for (size_t i = 0; i < n;) {
            u8 x = d[i++];
            if (x == 255) { if (i + 5 > n) break; u8 op = d[i++]; u32 v = v28(i); i += 4; if (op == 1) { if (index) index->push_back(now + run + v); } else if (op == 2) run += v; else { err = "The Greaseweazle's data could not be understood."; return false; } }
            else { u32 v = x; if (x >= 250) { if (i >= n) break; v = 250 + (x - 250) * 255 + d[i++] - 1; } run += v; now += run; flux.push_back(run); run = 0; }
        }
        return true;
    }
}
// ---------------------------------------------------------------- AmigaDOS tracks
static const u32 M5 = 0x55555555;
static const int CELLS = 101344;                    // bit cells in a double density track

// Flux to sectors. speed corrects for a drive that does not turn at exactly 300 rpm. Only fills in sectors not yet good.
int Greaseweazle::decode(const std::vector<u32> &flux, double freq, double speed, int track, int per, u8 *data, u8 *good, int mode, Doubts &q) {
    const double cell = 14.0 / 7093790 / (per / 11), adj = mode ? 0.01 : 0.05, phase = mode ? 0.10 : 0.60; double clock = cell, t = 0; int found = 0;
    Bytes bits; bits.reserve(flux.size() * 3); 
    for (size_t i = 0; i < flux.size(); i++) {      // phase locked loop: the clock follows the disk
        t += flux[i] / freq * speed; if (t < clock / 2) continue; int z = 0;
        for (;;) { t -= clock; if (t < clock / 2) break; if (++z < 64) bits.push_back(0); }
        { double e = fabs(t) / clock; q.sum += e * e; q.n++; if (e > q.worst) q.worst = e; } bits.push_back(fabs(t) > clock * 0.33 ? 3 : 1);     // 3: close enough to the next cell to be a mistake
        if (z <= 3) clock += t * adj; else clock += (cell - clock) * adj;
        clock = std::min(std::max(clock, cell * 0.9), cell * 1.1); t *= 1 - phase;
    }
    u32 w = 0; const size_t need = 1080 * 8;
    for (size_t i = 0; i + need < bits.size(); i++) {
        w = w << 1 | (bits[i] & 1); if (w != 0x44894489) continue;
        u8 raw[1080], any = 0; for (int k = 0; k < 1080; k++) { u8 v = 0; for (int j = 0; j < 8; j++) { u8 x = bits[i + 1 + k * 8 + j]; v = v << 1 | (x & 1); any |= x; } raw[k] = v; }
        auto g = [&](int o) { return ((u32)raw[o] << 24 | raw[o + 1] << 16 | raw[o + 2] << 8 | raw[o + 3]) & M5; };
        auto pair = [&](int o) { return g(o) << 1 | g(o + 4); };
        u32 sum = 0; for (int o = 0; o < 40; o += 4) sum ^= g(o); if (pair(40) != sum) continue;
        u32 id = pair(0); int sec = id >> 8 & 255; if (id >> 24 != 255 || (int)(id >> 16 & 255) != track || sec >= per || good[sec]) continue;
        sum = 0; for (int o = 56; o < 1080; o += 4) sum ^= g(o); if (pair(48) != sum) continue;
        u8 out[512]; for (int o = 0; o < 512; o += 4) { u32 v = g(56 + o) << 1 | g(568 + o); u8 *p = out + o; p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
        // The checksum is a plain XOR, which two errors can fool. Impossible clock bits and
        // pulses near the edge of their cell give those away: such a sector must read the same twice.
        bool clean = any < 2; u32 last = 1; for (int o = 0; o < 1080 && clean; o += 4) { u32 r = (u32)raw[o] << 24 | raw[o + 1] << 16 | raw[o + 2] << 8 | raw[o + 3], d = r & M5; clean = (r & ~M5) == (~(d << 1 | d >> 1 | last << 31) & ~M5); last = d & 1; }
        if (!clean) { bool twice = false; std::vector<std::pair<int, Bytes> > &v = q.seen[sec]; for (size_t k = 0; k < v.size(); k++) if (v[k].first != q.capture && !memcmp(&v[k].second[0], out, 512)) twice = true;
            if (!twice) { q.any = true; v.push_back(std::make_pair(q.capture, Bytes(out, out + 512))); continue; } }
        memcpy(data + sec * 512, out, 512);
        good[sec] = 1; found++;
    }
    return found;
}
// Sectors to flux, starting at the index hole, with 10% of filler at the end in case the drive runs slow
std::vector<u32> Greaseweazle::encode(const u8 *data, int track, int per, double ticksPerRev) {
    const int cells = CELLS * (per / 11); std::vector<u32> raw(per / 11 * 64, 0); std::vector<char> sync(raw.size(), 0);
    auto put = [&](u32 v, bool sy = false) { raw.push_back(v); sync.push_back(sy); };
    auto pair = [&](u32 v) { put(v >> 1 & M5); put(v & M5); };
    for (int s = 0; s < per; s++) {
        put(0); put(0x44894489, true); u32 id = 0xff000000u | track << 16 | s << 8 | (per - s), sum = (id >> 1 ^ id) & M5; pair(id); for (int i = 0; i < 8; i++) put(0); pair(sum);
        const u8 *p = data + s * 512; auto g = [&](int o) { return (u32)p[o] << 24 | p[o + 1] << 16 | p[o + 2] << 8 | p[o + 3]; };
        sum = 0; for (int o = 0; o < 512; o += 4) sum ^= (g(o) >> 1 ^ g(o)) & M5; pair(sum);
        for (int o = 0; o < 512; o += 4) put(g(o) >> 1 & M5); for (int o = 0; o < 512; o += 4) put(g(o) & M5); put(0);
    }
    while ((int)raw.size() * 32 < cells) put(0);
    Bytes b; b.reserve(raw.size() * 32 + cells / 10); u8 last = 0;
    for (size_t i = 0; i < raw.size(); i++) {       // clock bits go between two zeros
        u32 v = raw[i]; if (!sync[i]) { u32 around = v << 1 | v >> 1 | (last ? 0x80000000u : 0); v |= ~around & ~M5; }
        for (int k = 31; k >= 0; k--) b.push_back(v >> k & 1); last = v & 1;
    }
    b.resize(b.size() - 4); size_t at = b.size(); for (int k = 0; k < cells / 10; k++) b.push_back(b[at - 32 + k % 32]);
    std::vector<u32> f; f.reserve(b.size() / 2); double tick = ticksPerRev / cells, rem = 0; int n = 0;
    for (size_t i = 0; i < b.size(); i++) { n++; if (b[i]) { double y = n * tick + rem; u32 v = (u32)floor(y + 0.5); rem = y - v; f.push_back(v); n = 0; } }
    return f;
}
void Greaseweazle::note(const char *f, ...) { char t[300]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); log += t; log += "\n"; }
int Greaseweazle::checkTrack(int t, int per, const u8 *data) {
    double speed = 0.2 * freq / tpr; bool wrong = false; double worst = 0;
    for (int k = 0; k < 2; k++) {                   // a drive that is less exact than this one has to manage too, so once through has to be enough
        std::vector<u32> f; Doubts q; Bytes b(per * 512); u8 g[22] = { 0 }; if (!capture(f, 0, (u32)(tpr * 1.2), 3)) return -1; decode(f, freq, speed, t, per, &b[0], g, 0, q); worst = q.worst;
        if (std::count(g, g + per, 1) == per) { wrong = memcmp(&b[0], data, b.size()) != 0; if (!wrong) { note("Track %2d side %d  written, reads clean      average error %2.0f%%, worst %2.0f%%", t / 2, t & 1, 100 * sqrt(q.sum / std::max(q.n, 1L)), 100 * q.worst); return 2; } }
    }
    bool was = stop; stop = false; Bytes b(per * 512); u8 g[22] = { 0 }; bool ok = readTrack(t, per, &b[0], g, 3); if (was) stop = true; if (!ok) return -1;       // never leave a track unchecked
    int n = std::count(g, g + per, 1); ok = n == per && !memcmp(&b[0], data, b.size()); note("Track %2d side %d  written, %s  worst %2.0f%%, %d of %d sectors", t / 2, t & 1, ok ? "WEAK: hard to read" : "WRONG             ", 100 * worst, n, per); return ok;
}
bool Greaseweazle::erase() { u8 c[6] = { C_ERASE, 6 }, s[] = { C_STATUS, 2 }, r; le(c + 2, (u32)(tpr * 1.1)); return cmd(c, 6, "erase") && get(&r, 1) && cmd(s, 2, "erase"); }
bool Greaseweazle::readTrack(int t, int per, u8 *data, u8 *good, int tries) {
    if (!seek(t)) return false; std::vector<u32> f; Doubts q; double speed = 0.2 * freq / tpr; auto left = [&] { return (int)std::count(good, good + per, 0); };
    for (int k = 0; k < tries && left(); k++) {
        triesUsed = k + 1;
        if (halted()) return false;
        if (k && k % 3 == 0) { if (!seek(t < 80 ? t + 8 : t - 8) || !seek(t)) return false; }           // step away and back: re-centres the heads
        if (!capture(f, 0, (u32)(tpr * (k ? 3.2 : 1.2)), k ? 5 : 3)) return false;
        q.capture = k; decode(f, freq, speed, t, per, data, good, 0, q); if (left()) decode(f, freq, speed, t, per, data, good, 1, q);
        if (k >= 1 && left() == per && !q.any) break;          // nothing at all here: more tries will not help
        if (!left()) { if (k) note("Track %2d side %d  read on try %d              worst %2.0f%%", t / 2, t & 1, k + 1, 100 * q.worst); return true; }
    }
    if (left()) note("Track %2d side %d  %d of %d sectors read", t / 2, t & 1, per - left(), per);
    return true;
}
bool Greaseweazle::readDisk(FloppyDisk &d) {
    // which density? the first tracks and the ones with the root block tell
    static const int probe[] = { 0, 80, 1, 81, 2, 3 }; int per = 0;
    for (int i = 0; i < 6 && !per; i++) { Bytes b(22 * 512); u8 g[22]; for (int n = 11; n <= 22 && !per; n += 11) { memset(g, 0, 22); if (!readTrack(probe[i], n, &b[0], g, 4)) return false; if (std::count(g, g + n, 1)) per = n; } }
    if (!per) { err = "No Amiga sectors were found on this disk.\n\nIt may be blank, a PC or Atari ST disk, or a game with its own copy-protected format."; return false; }
    d.per = per; d.hard.clear(); d.img.assign(TRACKS * per * 512, 0); d.good.assign(TRACKS * per, 0);
    for (int t = 0; t < TRACKS; t++) {
        tell(t, T_BUSY); u8 *g = &d.good[t * per]; if (!readTrack(t, per, &d.img[t * per * 512], g, 9)) return false;
        int n = std::count(g, g + per, 1); if (n == per && triesUsed > 1) d.hard.push_back(t); tell(t, n == per ? T_GOOD : n ? T_PARTLY : T_BAD);
    }
    return true;
}
bool Greaseweazle::writeTrack(int t, int per, const u8 *data) {
    std::vector<u32> f = encode(data, t, per, tpr); Bytes o; o.reserve(f.size() + 1000); u32 nfa = (u32)(150e-6 * freq);
    f.push_back((u32)(100e-6 * freq));              // never reaches the disk; makes sure the one before it does
    auto v28 = [&](u32 v) { o.push_back(1 | (v << 1 & 255)); o.push_back(1 | (v >> 6 & 255)); o.push_back(1 | (v >> 13 & 255)); o.push_back(1 | (v >> 20 & 255)); };
    for (size_t i = 0; i < f.size(); i++) { u32 v = f[i]; if (!v) continue; if (v < 250) { o.push_back(v); continue; }
        u32 h = (v - 250) / 255; if (v <= nfa && h < 5) { o.push_back(250 + h); o.push_back(1 + (v - 250) % 255); } else { o.push_back(255); o.push_back(2); v28(v - 249); o.push_back(249); } }
    o.push_back(0); int slow = 0;
    for (int k = 0; k < 4; k++) {
        if (halted()) return false; if (!seek(t)) return false; if (k) { touched = true; if (!erase()) return false; } u8 c[] = { C_WRITE, 4, 1, 1 }, s[] = { C_STATUS, 2 }, r;
        if (!cmd(c, 4, "write")) return false; touched = true;
        if (!io->write(&o[0], o.size())) { err = "Could not send to the Greaseweazle. Is the USB cable still in?"; lastCode = -1; return false; }
        if (!get(&r, 1)) return false; if (!cmd(s, 2, "write")) { if (lastCode == A_UNDER && slow++ < 5) { k--; continue; } return false; }
        int q = checkTrack(t, per, data); if (q < 0) return false; if (q == 2) return true; if (q == 1 && k == 3) { weak.push_back(t); return true; }
    }
    char m[260]; snprintf(m, sizeof m, "Track %d, side %d could not be written: it read back wrong four times.\n\nThe disk is probably worn out%s Try another disk.", t / 2, t & 1, per == 22 ? ", or it is not a high density disk." : ", or it is a high density disk (two holes), which does not hold 880 KB reliably."); err = m; return false;
}
std::vector<int> Greaseweazle::changed(const Bytes &a, const Bytes &b) {
    std::vector<int> v; size_t z = a.size() / TRACKS; if (a.size() != b.size()) { for (int t = 0; t < TRACKS; t++) v.push_back(t); return v; }
    for (int t = 0; t < TRACKS; t++) if (memcmp(&a[t * z], &b[t * z], z)) v.push_back(t); return v;
}
bool Greaseweazle::writeDisk(const Bytes &img) {
    int per = img.size() / 512 / TRACKS; for (int t = 0; t < TRACKS; t++) { tell(t, T_BUSY); if (!writeTrack(t, per, &img[t * per * 512])) { if (!cancelled) tell(t, T_BAD); return false; } tell(t, weak.empty() || weak.back() != t ? T_GOOD : T_PARTLY); } return true;
}
bool Greaseweazle::writeChanges(const FloppyDisk &was, const Bytes &img, const std::vector<int> &also) {
    int per = was.per, z = per * 512; std::vector<int> v = changed(was.img, img); v.insert(v.end(), also.begin(), also.end()); std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); std::vector<int> look = v; if (v.empty()) return true;
    for (int t = 0; t < TRACKS; t++) if (std::find(v.begin(), v.end(), t) == v.end()) tell(t, T_SKIP);
    if (std::find(look.begin(), look.end(), 80) == look.end()) look.push_back(80); if (look[0]) look.insert(look.begin(), 0);
    for (size_t i = 0; i < look.size(); i++) {      // is it still the same disk? Looked at before anything is written
        int t = look[i]; tell(t, T_BUSY); Bytes b(z); std::vector<u8> g(per, 0); if (!readTrack(t, per, &b[0], &g[0], 4)) return false; int seen = 0, had = 0;
        for (int s = 0; s < per; s++) { bool h = was.good[t * per + s]; had += h; if (!g[s] || !h) continue; seen++; if (memcmp(&b[s * 512], &was.img[t * z + s * 512], 512)) { otherDisk = true; break; } }
        if (had && !seen) otherDisk = true; tell(t, std::find(v.begin(), v.end(), t) == v.end() ? T_SKIP : T_NONE);
        if (otherDisk) { err = "The disk in the drive is not the one that was read, or it was changed since. Nothing was written."; return false; }
    }
    for (size_t i = 0; i < v.size(); i++) { tell(v[i], T_BUSY); if (!writeTrack(v[i], per, &img[v[i] * z])) { if (!cancelled) tell(v[i], T_BAD); return false; } tell(v[i], weak.empty() || weak.back() != v[i] ? T_GOOD : T_PARTLY); } return true;
}
