// Atari ST pictures, and making Amiga IFF ILBM pictures
#pragma once
#include "formats.h"
bool stPicture(const Bytes &d, const std::string &name, std::string &type);                  // quick check for the Type column
bool loadSt(const Bytes &d, const std::string &name, Picture &p, std::string &err);
const char *windowsPicture(const Bytes &d);                                                  // "PNG" and so on, or 0
struct IffOptions { int size, colors, fit; bool dither; };                                   // indexes into the lists below
struct IffSize { const char *name; int w, h; }; struct IffColors { const char *name; int planes; bool ham, aga; };
extern const IffSize iffSizes[]; extern const int iffSizeCount; extern const IffColors iffColors[]; extern const int iffColorCount;
bool makeIff(const Picture &src, const IffOptions &o, Bytes &out, std::string &err);
