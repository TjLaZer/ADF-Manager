// ADF Manager for the Amiga: everything about the open disk that needs no windows. By TjLaZer 2026.
#pragma once
#include "rt.h"
#include "../src/formats.h"
#include "../src/picture.h"
#include "../src/crunch.h"
#include <map>
S num(long long n); S lower(S s); S baseName(const S &p); S dirName(const S &p); S extOf(const S &p); S stem(const S &p); S join(const S &dir, const S &name); S fmt(const char *f, ...);
struct FileInfo { bool there, dir; ULONG size, prot; AmiDate date; S comment, name; }; FileInfo look(const S &path);
bool slurp(const S &p, Bytes &d, ULONG limit = 0x7fffffff); bool dump(const S &p, const Bytes &d); bool loadImage(const S &p, DiskImg &d); bool dumpImage(const S &p, const DiskImg &d); S dosError(); std::vector<S> names(const S &dir);
AmiDate now(); S dateStr(AmiDate d); S protStr(ULONG p); bool textFits(const Bytes &d);
extern int (*askHook)(const S &text, const std::vector<S> &buttons); extern void (*sayHook)(const S &text); extern int crunchHow; extern bool (*crunchHook)(const S &name, const Bytes &d, Bytes &o, S &why); int ask(const S &text, const std::vector<S> &buttons); void tell(const S &text); void say(const S &text);        // say: in the status line
struct Snap { DiskImg img; std::vector<S> cwd; };
class Disk {
public:
    Adf A; bool open = false, dirty = false, backup = true; S file, suggest; std::vector<S> cwd; std::vector<Snap> undo, redo; int crunchMode = 2; std::map<int, std::pair<Kind, S> > kinds;
    S title() const; int here(); int dirOf(const std::vector<S> &p); std::vector<S> pathOf(int block); Kind kind(const Entry &e, S *type = 0); bool ready(); bool frozen() const { return !A.dos || A.readOnlyWhy() || !A.bmOk; } void oops() { tell(A.err); }
    bool openFile(const S &p); bool openData(const Bytes &d, const S &name); void take(Adf &n, const S &path, const S &name); bool saveTo(const S &p); void newDisk(const S &label, int fs, bool hd, bool boot); bool step(bool back);
    bool extract(const std::vector<Entry> &v, const S &dir); bool add(const std::vector<S> &paths, int dir, std::vector<S> &made, bool icons = false); bool unpackArchive(const Bytes &d, int dir, std::vector<S> &made);
    bool mkdir(int dir, const S &name); bool rename(const Entry &e, const S &name); bool remove(const std::vector<Entry> &v); bool move(const std::vector<int> &blocks, int dir); bool replace(const Entry &e, const Bytes &d, bool keepDate = false); bool put(int dir, const S &name, const Bytes &d); bool info(const Entry &e, const S &name, ULONG prot, const S &comment);
    bool setLabel(const S &n); bool boot(int what, const Bytes *b = 0); bool repair(); bool sectors(const DiskImg &d); S check(); bool crunch(const std::vector<Entry> &v, int how = 0); bool content(const Entry &e, Bytes &d, bool &unpacked, S &packer); void freeUndo();
private:
    struct Import { S prob; std::vector<S> icons; int replace = -1, replaceIcon = -1; std::vector<std::pair<int, S> > made; int crunched = 0; long long was = 0, is = 0; }; struct Change { Disk &k; Snap s; bool kept = false; Change(Disk &d) : k(d) { s.img = d.A.img; s.cwd = d.cwd; } void keep(); ~Change(); };
    bool extractOne(const Entry &e, const S &dir, S &prob, int depth); bool importOne(const S &p, int dir, Import &im); bool copyTree(const Adf &from, int fd, int dir, Import &im, int depth); bool good(const S &n);
};
bool unpackFile(const Bytes &d, Bytes &out, S &packer, S &err); S disasmPart(const Bytes &d, bool boot, bool bootable);
