// The ground every part of ADF Manager for the Amiga stands on. By TjLaZer 2026.
#pragma once
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <exec/io.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <intuition/gadgetclass.h>
#include <intuition/pointerclass.h>
#include <graphics/gfxbase.h>
#include <graphics/gfxmacros.h>
#include <graphics/displayinfo.h>
#include <graphics/modeid.h>
#include <graphics/scale.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <workbench/workbench.h>
#include <workbench/startup.h>
#undef CreateGadget
#undef SetAPen
#undef SetBPen
#undef SetDrMd
#include "sdk/ami.h"
#include <string>
#include <vector>
typedef unsigned char u8; typedef std::string S; typedef std::vector<u8> Bytes;
struct Call { ULONG magic; int op; const u8 *in; ULONG inLen; const char *text; u8 *(*room)(struct Call *, ULONG); void *own; void (*say)(struct Call *, const char *); int result; ULONG a, b, c; };       // from one part of the program to another
extern Call *theCall;                                   // set when this part was started by another one
extern struct WBStartup *wbMsg; extern const char *cliArgs; extern S progDir;
int ami_main();
bool has(int v);                                        // the system is at least this version (37 is 2.04, 39 is 3.0, 44 is 3.5)
template <class... T> struct Tags { ULONG v[sizeof...(T) + 1]; Tags(T... t) : v{ (ULONG)t..., TAG_DONE } {} operator struct TagItem *() { return (struct TagItem *)v; } }; template <class... T> Tags<T...> tags(T... t) { return Tags<T...>(t...); }
u8 *detach(void *p, ULONG &size);                      // takes a big piece of memory out of this part's hands: the start and size to give to FreeMem
int callPart(const char *name, Call &c);                // runs another part; false when it is missing
