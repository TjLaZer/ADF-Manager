// The parts that unpack, loaded by the main program only while they are needed. ANCIENT_SET 1: the usual crunched files, 2: DMS disks and LHA archives, 3: XPK, gzip and rarer ones. By TjLaZer 2026.
#include "rt.h"
#include "../src/formats.h"
#include <string.h>
#include <new>
#include <ancient/ancient.hpp>
#if ANCIENT_SET == 2
extern const char verTag[] __attribute__((used)) = "$VER: ADFManager-Archives 1.0.5 (29.12.2026)"; extern "C" {
#include <lhasa.h>
}
void lhaAttributes(const LHAFileHeader *h, u32 &prot, std::string &com); AmiDate fromUnix(unsigned t);
struct Mem { const u8 *p; size_t n; }; static int memRead(void *h, void *b, size_t n) { Mem *m = (Mem *)h; if (n > m->n) n = m->n; memcpy(b, m->p, n); m->p += n; m->n -= n; return n; } static int memSkip(void *h, size_t n) { Mem *m = (Mem *)h; if (n > m->n) return 0; m->p += n; m->n -= n; return 1; }
static int lha(Call *c, S &err) {                       // hands over one file after the other, so that only one is in memory twice
    static const LHAInputStreamType io = { memRead, memSkip, 0 }; Mem m = { c->in, c->inLen }; LHAInputStream *in = lha_input_stream_new(&io, &m); LHAReader *r = lha_reader_new(in); lha_reader_set_dir_policy(r, LHA_READER_DIR_PLAIN); int bad = 0, n = 0;
    for (LHAFileHeader *h; (h = lha_reader_next_file(r)) != 0;) { if (h->symlink_target) continue; bool dir = !strcmp(h->compress_method, LHA_COMPRESS_TYPE_DIR); u32 prot; S com; lhaAttributes(h, prot, com); AmiDate dt = fromUnix(h->timestamp); if (!dir && !h->filename) continue; Bytes o(dir ? 0 : h->length); size_t z = 0, k; while (z < o.size() && (k = lha_reader_read(r, &o[z], o.size() - z)) > 0) z += k; bool ok = z == o.size(); if (ok && !dir) { unsigned q = 0; for (size_t i = 0; i < z; i++) { q ^= o[i]; for (int b = 0; b < 8; b++) q = q & 1 ? q >> 1 ^ 0xa001 : q >> 1; } ok = q == h->crc; } if (!ok) bad++; n++;
        struct { ULONG prot; const char *comment, *name; LONG days, mins, ticks, good, dir; } x = { prot, com.c_str(), h->filename ? h->filename : "", dt.days, dt.mins, dt.ticks, ok, dir }; c->a = o.empty() ? 0 : (ULONG)&o[0]; c->b = z; c->c = (ULONG)&x; c->say(c, h->path ? h->path : ""); }
    if (!n) { err = "No files could be read from this archive. It may be damaged."; return 1; } if (bad) err = "Some files in this archive are damaged."; return 0;
}
#else
extern const char verTag[] __attribute__((used)) = "$VER: ADFManager-Unpack 1.0.5 (29.12.2026)";
#endif
int ami_main() {
    Call *c = theCall; if (!c) return 20; char *msg = (char *)c->a; S t; c->result = 1; try { 
#if ANCIENT_SET == 2
        if (c->op == 3) c->result = lha(c, t); else
#endif
        { S name, err; Bytes o; bool k = false; try { ancient::Decompressor x(c->in, c->inLen, true, true); name = x.getName(); size_t q = name.find(": "); if (q != S::npos) name = name.substr(name.compare(0, 3, "XPK") ? q + 2 : 0);
#if ANCIENT_SET == 2
                o = x.decompress(true); size_t size = x.getImageSize().value_or(o.size()), off = x.getImageOffset().value_or(0); if (size > 1900000 || off + o.size() > size) err = "This DMS does not hold a standard floppy disk."; else { k = true; if (size < 901120) size = 901120; if (off || o.size() != size) { Bytes z(size, 0); memcpy(&z[off], &o[0], o.size()); o.swap(z); } }
            } catch (const std::bad_alloc &) { throw; } catch (const std::exception &) { err = c->inLen > 12 && c->in[11] & 2 ? "This DMS is protected with a password, which is not supported." : "This DMS is damaged and cannot be unpacked."; }
#else
                if (x.getRawSize() && *x.getRawSize() > (32u << 20)) err = "The unpacked file would be too big."; else { o = x.decompress(true); k = true; }
            } catch (const std::bad_alloc &) { throw; } catch (const ancient::VerificationError &) { err = "The file is damaged (its checksum is wrong)."; } catch (const std::exception &) { err = "The file is damaged, or uses a password."; }
#endif
            t = k ? name : err; if (k) { if (o.size() < 300) o.reserve(300); static ULONG keep[8]; Bytes *b = new (keep) Bytes(std::move(o)); c->c = (ULONG)&(*b)[0]; c->inLen = b->size(); c->a = (ULONG)detach(&(*b)[0], c->b); c->result = 0; } }       // the result stays where it is: the main program takes it over
    } catch (const std::exception &) { t = "There is not enough free memory to unpack this."; }
    strncpy(msg, t.c_str(), 299); msg[299] = 0; return 0;
}
