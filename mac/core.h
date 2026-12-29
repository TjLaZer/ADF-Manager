// ADF Manager for the Mac: everything about the open disk that needs no windows. By TjLaZer 2026.
#pragma once
#include "formats.h"
#include "picture.h"
#include "crunch.h"
#include <functional>
#include <map>
#ifndef HOST_NAME
#define HOST_NAME "Mac"                                 // what the texts call this computer
#endif
typedef std::string S;                                  // UTF-8, except names that come from the engine (ISO-8859-1)
S utf8(const S &latin); bool latin(const S &utf, S &out);        // latin: false when characters had to be replaced by '_'
S num(long long n); S lower(S s); S baseName(const S &p); S extOf(const S &p); S stem(const S &p);
S macName(const S &amiga); bool amigaName(const S &mac, S &out);  // / and : and control characters become %XX on the Mac
bool slurp(const S &p, Bytes &d, time_t *t = 0, long long limit = 64 << 20); bool dump(const S &p, const Bytes &d, const time_t *t = 0);
bool isDir(const S &p); bool exists(const S &p); void wipe(const S &dir);
AmiDate now(); AmiDate fromTime(time_t t); time_t toTime(AmiDate d); S dateStr(AmiDate d); S protStr(u32 p);
bool textFits(const Bytes &d);
struct Hooks {                                          // filled in by the windows (or by a test)
    std::function<int(const S &text, const std::vector<S> &buttons)> ask;    // number of the button pressed
    std::function<void(const S &)> tell, status; std::function<S(const S &)> compose;       // compose: accents as single characters
    std::function<bool(const Bytes &, Picture &)> decode;                    // PNG and so on
    std::function<int(const S &name, const Picture &, bool many, bool &all, bool &always, IffOptions &, Bytes &iff)> picture;     // 0 make an IFF, 1 add as it is, 2 cancel
    std::function<int(const S &name, bool many, bool &always)> crunch;       // 0 crunch, 1 add as it is, 2 cancel
};
struct Snap { Bytes img; std::vector<S> cwd; };
class Disk {
public:
    Adf A; bool open = false, dirty = false, gz = false, backup = true; S file, suggest; std::vector<S> cwd; std::vector<Snap> undo, redo; Hooks h; int crunchMode = 0, picMode = 0; IffOptions picOpt = { 1, 4, 0, true }; S temp; int tempNo = 0;
    std::map<int, std::pair<Kind, S> > kinds;           // by header block
    S title() const; int here(); int dirOf(const std::vector<S> &p); std::vector<S> pathOf(int block); Kind kind(const Entry &e, S *type = 0);
    bool ready(); bool frozen() const { return !A.dos || A.readOnlyWhy() || !A.bmOk; } void oops() { h.tell(utf8(A.err)); }
    bool openFile(const S &p); bool openData(Bytes &d, const S &name, const S &path); bool saveTo(const S &p); void newDisk(const S &label, int fs, bool hd, bool boot);
    bool step(bool back);
    bool extract(const std::vector<Entry> &v, const S &dir); bool toTemp(const std::vector<Entry> &v, std::vector<S> &paths);
    bool add(const std::vector<S> &paths, int dir, std::vector<S> &made); bool unpackArchive(const Bytes &d, int dir, std::vector<S> &made);
    bool mkdir(int dir, const S &name); bool rename(const Entry &e, const S &name); bool remove(const std::vector<Entry> &v); bool move(const std::vector<int> &blocks, int dir); bool replace(const Entry &e, const Bytes &d, bool keepDate = false); bool writeNew(int dir, const S &name, const Bytes &d); bool putIcon(int dir, const S &name, const Bytes &d); bool info(const Entry &e, const S &name, u32 prot, const S &comment);
    bool setLabel(const S &n); bool boot(int what, const Bytes *b = 0); bool repair(); bool sectors(const Bytes &d); S check(); bool crunch(const std::vector<Entry> &v);
    bool content(const Entry &e, Bytes &d, bool &unpacked, S &packer);
private:
    struct Meta { S rel, com; u32 prot; AmiDate d; }; struct Import { std::map<S, Meta> meta; S prob; int replace = -1; std::vector<S> made; int crunch = 0, crunched = 0, pic = 0; long long was = 0, is = 0; bool many = false; };
    struct Change { Disk &k; Snap s; bool kept = false; Change(Disk &d) : k(d) { s.img = d.A.img; s.cwd = d.cwd; } void keep(); ~Change(); };
    bool extractOne(const Entry &e, const S &dir, const S &rel, std::vector<Meta> *mt, S &prob, int depth); bool tally(const S &p, long long &blocks, int depth); bool importOne(const S &p, int dir, const S &root, Import &im, bool top); void loadMeta(const S &p, Import &im, S &root); S fit(const S &mac, S &prob); bool inSystem(int dir); bool good(const S &utf, S &out);
};
