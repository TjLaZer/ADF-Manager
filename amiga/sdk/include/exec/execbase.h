#ifndef EXEC_EXECBASE_H
#define EXEC_EXECBASE_H
#include <exec/lists.h>
#include <exec/libraries.h>
#include <exec/tasks.h>
struct ExecBase { struct Library LibNode; UBYTE skip1[242]; struct Task *ThisTask; UBYTE skip2[16]; UWORD AttnFlags; };      /* only the parts used here */
#endif
