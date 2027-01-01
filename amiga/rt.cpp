// Startup, memory and the few things the C library wants. By TjLaZer 2026.
#include "rt.h"
#include <cstdlib>
#include <cstring>
#include <exec/tasks.h>
#include <new>
#include <errno.h>
#include <sys/stat.h>
#include <reent.h>
struct ExecBase *SysBase; struct DosLibrary *DOSBase; struct IntuitionBase *IntuitionBase; struct GfxBase *GfxBase; struct Library *GadToolsBase, *AslBase, *IconBase, *WorkbenchBase, *CyberGfxBase, *UtilityBase, *LayersBase, *DataTypesBase, *KeymapBase;
Call *theCall; struct WBStartup *wbMsg; const char *cliArgs = ""; S progDir; static int rc; static struct Process *me; extern "C" void rt_onstack(void (*)(void), struct StackSwapStruct *); extern "C" void __register_frame(void *); extern char eh_start[]; typedef void (*Fn)(); extern Fn init_a[], init_b[];
struct Odd { u8 *at; ULONG val; }; extern "C" { __attribute__((section(".data"), used)) struct { Odd *list; ULONG n; } oddRel = { 0, 1 }; }
// ---------------------------------------------------------------- memory: small pieces from 4 KB chunks, everything else straight from the system, all of it returned at the end
struct Big { Big *next, *prev; ULONG size, mark; }; static Big *bigs, *chunks; static void *spare[33]; static u8 *fresh, *freshEnd;
extern "C" void *malloc(size_t n) {
    if (n <= 256) { int c = n ? (n + 7) >> 3 : 1; ULONG *p = (ULONG *)spare[c]; if (p) { spare[c] = *(void **)p; p[-1] = c; return p; } size_t z = c * 8 + 4; if (fresh + z > freshEnd) { Big *b = (Big *)AllocMem(4096, MEMF_ANY); if (!b) return 0; b->size = 4096; b->next = chunks; chunks = b; fresh = (u8 *)(b + 1); freshEnd = (u8 *)b + 4096; } p = (ULONG *)fresh; fresh += z; *p = c; return p + 1; }
    if (n > 0x7ffffff0) return 0; n = (n + sizeof(Big) + 7) & ~7; Big *b = (Big *)AllocMem(n, MEMF_ANY); if (!b) return 0; b->size = n; b->mark = 0xffffffff; b->prev = 0; b->next = bigs; if (bigs) bigs->prev = b; bigs = b; return b + 1;
}
extern "C" void free(void *p) { if (!p) return; ULONG c = ((ULONG *)p)[-1]; if (c <= 32) { *(void **)p = spare[c]; spare[c] = p; return; } Big *b = (Big *)p - 1; if (b->prev) b->prev->next = b->next; else bigs = b->next; if (b->next) b->next->prev = b->prev; FreeMem(b, b->size); }
u8 *detach(void *p, ULONG &size) { Big *b = (Big *)p - 1; if (b->mark != 0xffffffff) return 0; if (b->prev) b->prev->next = b->next; else bigs = b->next; if (b->next) b->next->prev = b->prev; size = b->size; return (u8 *)b; }
extern "C" void *realloc(void *p, size_t n) { if (!p) return malloc(n); ULONG c = ((ULONG *)p)[-1], old = c <= 32 ? c * 8 : ((Big *)p)[-1].size - sizeof(Big); if (n <= old && (c <= 32 || n > old / 2)) return p; void *q = malloc(n); if (!q) return 0; memcpy(q, p, n < old ? n : old); free(p); return q; }
extern "C" void *calloc(size_t a, size_t b) { size_t n = a * b; if (b && n / b != a) return 0; void *p = malloc(n); if (p) memset(p, 0, n); return p; }
extern "C" void *_malloc_r(struct _reent *, size_t n) { return malloc(n); } extern "C" void _free_r(struct _reent *, void *p) { free(p); } extern "C" void *_realloc_r(struct _reent *, void *p, size_t n) { return realloc(p, n); } extern "C" void *_calloc_r(struct _reent *, size_t a, size_t b) { return calloc(a, b); }
// ---------------------------------------------------------------- exceptions: room for one thrown while memory is out
static ULONG lastResort[64]; static bool lastUsed; extern "C" void *__cxa_allocate_exception(size_t n) noexcept { u8 *p = (u8 *)malloc(n + 128); if (!p) { if (lastUsed || n + 128 > sizeof lastResort) Wait(0); lastUsed = true; p = (u8 *)lastResort; } memset(p, 0, 128); return p + 128; } extern "C" void __cxa_free_exception(void *v) noexcept { u8 *p = (u8 *)v - 128; if (p == (u8 *)lastResort) lastUsed = false; else free(p); }
extern "C" void *__cxa_allocate_dependent_exception() noexcept { return __cxa_allocate_exception(128); } extern "C" void __cxa_free_dependent_exception(void *p) noexcept { __cxa_free_exception(p); }
extern "C" int __cxa_atexit(void (*)(void *), void *, void *) { return 0; } extern "C" int atexit(void (*)(void)) { return 0; } extern "C" { void *__dso_handle; }
extern "C" void abort() { if (IntuitionBase) { struct EasyStruct e = { sizeof e, 0, (UBYTE *)"ADF Manager", (UBYTE *)"Something went wrong inside the program.\nIt has stopped. Please report this.", (UBYTE *)"OK" }; EasyRequestArgs(0, &e, 0, 0); } for (;;) Wait(0); }
extern "C" { int _read(int, void *, size_t) { return -1; } int _write(int, const void *, size_t n) { return n; } int _close(int) { return -1; } _off_t _lseek(int, _off_t, int) { return -1; } int _fstat(int, struct stat *) { return -1; } int _isatty(int) { return 0; } void *_sbrk(ptrdiff_t) { return (void *)-1; } int _open(const char *, int, int) { return -1; } int _kill(int, int) { return -1; } int _getpid() { return 1; } void _exit(int) { abort(); } int _unlink(const char *) { return -1; } int _link(const char *, const char *) { return -1; }
int read(int, void *, size_t) { return -1; } int write(int, const void *, size_t n) { return n; } int close(int) { return -1; } _off_t lseek(int, _off_t, int) { return -1; } int fstat(int, struct stat *) { return -1; } int isatty(int) { return 0; } void *sbrk(ptrdiff_t) { return (void *)-1; } int open(const char *, int, ...) { return -1; } int kill(int, int) { return -1; } int getpid() { return 1; } int unlink(const char *) { return -1; } int link(const char *, const char *) { return -1; }
int _gettimeofday(struct timeval *, void *) { return -1; } int gettimeofday(struct timeval *, void *) { return -1; } }
bool has(int v) { return SysBase->LibNode.lib_Version >= v; }
// ---------------------------------------------------------------- start and finish
static void run() {
    __register_frame(eh_start); for (Fn *f = init_a; f < init_b; f++) (*f)();
    { char t[300]; BPTR l = GetProgramDir(); if (l && NameFromLock(l, (STRPTR)t, 300)) progDir = t; if (!progDir.empty() && progDir.back() != ':' && progDir.back() != '/') progDir += '/'; }
    try { rc = ami_main(); } catch (const std::exception &) { rc = 20; }
}
extern "C" int rt_main(const char *args, LONG len) {
    for (ULONG i = 0; i < oddRel.n; i++) { u8 *p = oddRel.list[i].at; ULONG v = oddRel.list[i].val; p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }       // see hunk.py
    SysBase = *(struct ExecBase **)4; me = (struct Process *)SysBase->ThisTask; if (len == 0x4144464d) theCall = (Call *)args; else if (!me->pr_CLI) { WaitPort(&me->pr_MsgPort); wbMsg = (struct WBStartup *)GetMsg(&me->pr_MsgPort); } else cliArgs = args; rc = 20;
    if (!(DOSBase = (struct DosLibrary *)OpenLibrary("dos.library", 37))) { if (wbMsg) { Forbid(); ReplyMsg(&wbMsg->sm_Message); } return 20; }
    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 37); GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 37); GadToolsBase = OpenLibrary("gadtools.library", 37); UtilityBase = OpenLibrary("utility.library", 37); AslBase = OpenLibrary("asl.library", 36); IconBase = OpenLibrary("icon.library", 36); WorkbenchBase = OpenLibrary("workbench.library", 36); LayersBase = OpenLibrary("layers.library", 36); KeymapBase = OpenLibrary("keymap.library", 36); if (has(39)) { DataTypesBase = OpenLibrary("datatypes.library", 39); CyberGfxBase = OpenLibrary("cybergraphics.library", 40); }
    BPTR old = 0; bool moved = false; if (wbMsg && wbMsg->sm_NumArgs && wbMsg->sm_ArgList[0].wa_Lock) { old = CurrentDir(wbMsg->sm_ArgList[0].wa_Lock); moved = true; } const ULONG Z = 65536; bool here = theCall && (ULONG)&old - (ULONG)me->pr_Task.tc_SPLower > 45000; u8 *st = here ? 0 : (u8 *)AllocMem(Z, MEMF_ANY);     // a part uses what is left of the main program's stack
    if (IntuitionBase && GfxBase && GadToolsBase && UtilityBase && here) run(); else if (IntuitionBase && GfxBase && GadToolsBase && UtilityBase && st) { struct StackSwapStruct s; s.stk_Lower = st; s.stk_Upper = st + Z; s.stk_Pointer = st + Z - 16; rt_onstack(run, &s); } if (st) FreeMem(st, Z);
    while (bigs) { Big *b = bigs; bigs = b->next; FreeMem(b, b->size); } while (chunks) { Big *b = chunks; chunks = b->next; FreeMem(b, 4096); } if (moved) CurrentDir(old);
    for (struct Library *l : { CyberGfxBase, DataTypesBase, KeymapBase, LayersBase, WorkbenchBase, IconBase, AslBase, UtilityBase, GadToolsBase, (struct Library *)GfxBase, (struct Library *)IntuitionBase, (struct Library *)DOSBase }) if (l) CloseLibrary(l); if (wbMsg) { Forbid(); ReplyMsg(&wbMsg->sm_Message); } return rc;
}
int callPart(const char *name, Call &c) {
    S p = progDir + name; BPTR s = LoadSeg((STRPTR)p.c_str()); if (!s) return false; CacheClearU(); c.magic = 0x4144464d; register const void *a0 asm("a0") = &c; register long d0 asm("d0") = 0x4144464d; void *f = (u8 *)BADDR(s) + 4; asm volatile("jsr (%2)" : "+r"(a0), "+r"(d0) : "a"(f) : "d1", "a1", "cc", "memory"); UnLoadSeg(s); return true;
}
