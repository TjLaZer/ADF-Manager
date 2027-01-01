// The part that disassembles 68000 code. Loaded by the main program only while it is needed. By TjLaZer 2026.
#include "rt.h"
#include "../src/formats.h"
#include <string.h>
#include <capstone/capstone.h>
#include <stdlib.h>
#include <stdio.h>
extern const char verTag[] __attribute__((used)) = "$VER: ADFManager-Code 1.0.5 (29.12.2026)";
int ami_main() {
    Call *c = theCall; if (!c) return 20; char *msg = (char *)c->a; S t; c->result = 1; try { Bytes d(c->in, c->in + c->inLen); S s = c->op == 11 ? bootReport(d, c->b) : disasmFile(d); Bytes().swap(d); u8 *p = c->room(c, s.size()); if (p) { memcpy(p, s.data(), s.size()); c->result = 0; } else t = "There is not enough free memory for the listing."; } catch (const std::exception &) { t = "There is not enough free memory to disassemble this."; } strncpy(msg, t.c_str(), 299); msg[299] = 0; return 0;
}
