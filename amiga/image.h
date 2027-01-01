// A disk image in 1 KB pieces. Copies share the pieces until one of them is changed, so a step to undo takes only the room of what it changed.
#pragma once
class DiskImg {
    enum { P = 1024 }; struct Page { u32 uses; u8 d[P]; }; std::vector<Page *> v; size_t n = 0;
    static void drop(Page *p) { if (!--p->uses) delete p; } void take(const DiskImg &o) { for (Page *p : o.v) p->uses++; }
public:
    DiskImg() {} DiskImg(const DiskImg &o) : v(o.v), n(o.n) { take(*this); } ~DiskImg() { clear(); } DiskImg &operator=(const DiskImg &o) { if (this != &o) { std::vector<Page *> t(o.v); take(o); clear(); v.swap(t); n = o.n; } return *this; }
    void clear() { for (Page *p : v) drop(p); v.clear(); n = 0; } size_t size() const { return n; } bool empty() const { return !n; }
    void assign(size_t z, u8 c) { clear(); v.reserve((z + P - 1) / P); if (!z) return; Page *p = new Page; p->uses = 0; memset(p->d, c, P); for (size_t i = 0; i < z; i += P) { p->uses++; v.push_back(p); } n = z; }      // one piece stands for all of them until they differ
    void put(size_t at, const u8 *s, size_t len) {      // fills whole pieces (at is a multiple of their size); empty ones stay shared
        for (size_t o = 0; o < len; o += P) { size_t k = len - o < P ? len - o : P; Page *p = v[(at + o) / P]; if (memcmp(p->d, s + o, k)) memcpy(&(*this)[at + o], s + o, k); }
    }
    const u8 &operator[](size_t i) const { return v[i / P]->d[i % P]; }
    u8 &operator[](size_t i) { Page *&p = v[i / P]; if (p->uses > 1) { Page *q = new Page; q->uses = 1; memcpy(q->d, p->d, P); p->uses--; p = q; } return p->d[i % P]; }
    bool operator==(const DiskImg &o) const { if (n != o.n) return false; for (size_t i = 0; i < v.size(); i++) if (v[i] != o.v[i] && memcmp(v[i]->d, o.v[i]->d, P)) return false; return true; }
    void share(const DiskImg &o) { if (n == o.n) for (size_t i = 0; i < v.size(); i++) if (v[i] != o.v[i] && !memcmp(v[i]->d, o.v[i]->d, P)) { drop(v[i]); v[i] = o.v[i]; v[i]->uses++; } }      // pieces that came out the same after all
    static size_t piece() { return P; }
};
