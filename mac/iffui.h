// Pictures from the Mac (PNG, JPEG, GIF, BMP) and the window that makes Amiga IFF pictures. By TjLaZer 2026.
#pragma once
#include "ui.h"
bool macPicture(const Bytes &d, Picture &p, int most);          // most: larger pictures are made smaller to fit in this many pixels
struct IffAsk { bool adding, many, all, always; };
int iffDialog(const S &name, const Picture &src, IffAsk &ask, IffOptions &o, Bytes &iff);       // 0 make the IFF, 1 leave it as it is, 2 cancel
