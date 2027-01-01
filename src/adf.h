// AmigaDOS floppy image engine (OFS/FFS, DD and HD). By TjLaZer 2026.
// Works purely on an in-memory image; no Windows dependencies.
#pragma once
#include <string>
#include <vector>
#include <stdint.h>
#include <string.h>
#ifdef AMIGA
typedef unsigned char u8; typedef unsigned int u32;     // the same kinds as elsewhere
#else
typedef uint8_t u8; typedef uint32_t u32;
#endif
typedef std::vector<u8> Bytes;
#ifdef AMIGA
#include "../amiga/image.h"                             // keeps only what changed, for undo in little memory
#else
typedef Bytes DiskImg;
#endif

struct AmiDate { int days, mins, ticks; };
struct Entry {
    std::string name, comment;      // ISO-8859-1
    int block;                      // header block
    int sec;                        // 2 dir, -3 file, 3 softlink, 4 dirlink, -4 filelink
    u32 size, prot; AmiDate date;
    bool isDir() const { return sec == 2; }
    bool isFile() const { return sec == -3; }
    bool isLink() const { return sec == 3 || sec == 4 || sec == -4; }
};

class Adf {
public:
    DiskImg img;
    int nb = 0, root = 0;           // blocks in volume, root block
    int fs = -1;                    // dos type 0..7, or -1
    bool dos = false;               // readable AmigaDOS volume
    bool bmOk = false;              // free-block map usable
    int errors = 0;                 // problems seen by the last scan
    std::string err;                // last failure, for the user

    bool load(const DiskImg &b);      // false: not a floppy image (see err)
    void rescan();
    static DiskImg format(const std::string &label, int fs, bool hd, bool boot, AmiDate now);

    bool ffs() const { return fs & 1; }
    bool intl() const { return fs >= 2; }
    const char *readOnlyWhy() const;
    std::string label() const;
    int freeBlocks() const;
    int dataPer() const { return ffs() ? 512 : 488; }
    long long blocksFor(unsigned long long size) const;

    std::vector<Entry> list(int dir) const;
    bool find(int dir, const std::string &name, Entry &e) const;
    bool entry(int block, Entry &e) const;
    bool read(const Entry &e, Bytes &out);          // false: damaged, out = what could be read

    bool mkdir(int dir, const std::string &name, AmiDate now, int *blk = 0);
    bool write(int dir, const std::string &name, const Bytes &data, AmiDate date,
               u32 prot, const std::string &comment, AmiDate now);
    bool remove(int block, AmiDate now);            // recursive
    bool rename(int block, const std::string &name, AmiDate now);
    bool move(int block, int newdir, AmiDate now);
    bool setInfo(int block, u32 prot, const std::string &comment, const AmiDate *date);
    bool setLabel(const std::string &name, AmiDate now);
    bool rebuildMap();                              // from the files actually on the disk
    void check(std::vector<std::string> &rep);

    bool bootable() const;
    void installBoot(); void clearBoot();
    bool setBoot(const Bytes &b);
    void fixChecksum(int block);                    // whatever kind of block it is
    std::vector<std::string> filesUsing(const std::vector<int> &blocks) const;  // for telling what bad sectors hit
    int parent(int block) const;                    // drawer that holds this block
    Bytes head(const Entry &e, size_t n) const;     // first bytes of a file, for a quick look

    // Archives (LHA) are shown through the same interface, read-only
    bool isArchive() const { return archive; }
    void beginArchive(const std::string &label);
    int archiveDir(int dir, const std::string &name, AmiDate d);
    void archiveFile(int dir, const std::string &name, const Bytes &data, AmiDate d, u32 prot, const std::string &com, bool good);

    static bool goodName(const std::string &n, std::string &why);
    bool sameName(const std::string &a, const std::string &b) const;

private:
    struct Node { Entry e; int up; Bytes data; bool good; };
    std::vector<Node> node; bool archive = false; std::string arcLabel;
    const Node *nd(int block) const { return block >= 2 && block - 2 < (int)node.size() ? &node[block - 2] : 0; }
    std::vector<int> ref;           // how many times each block is claimed by the tree
    u8 *b(int n) { return &img[n * 512]; }
    const u8 *b(int n) const { return &img[n * 512]; }
    bool ok(u32 n) const { return n >= 2 && n < (u32)nb; }
    int bmBlock() const;
    bool mapFree(int n) const; void setMap(int n, bool fr);
    int alloc(int hint); void release(int n);
    void sum(int n, int at = 20);
    int hash(const std::string &) const;
    void link(int dir, int blk); bool unlink(int blk);
    void touch(int dir, AmiDate now);
    bool canWrite();
    bool chain(int hdr, std::vector<int> &ext, std::vector<int> &data) const;
    void walk(std::vector<std::string> *rep);
    void note(std::vector<std::string> *rep, const std::string &s);
};
